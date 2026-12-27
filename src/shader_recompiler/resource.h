// SPDX-FileCopyrightText: Copyright 2025 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "common/types.h"
#include "shader_recompiler/ir/type.h"
#include "video_core/amdgpu/resource.h"

#include <boost/container/static_vector.hpp>

namespace Shader {

static constexpr u32 NUM_USER_DATA_REGS = 16;
static constexpr u32 NUM_IMAGES = 64;
static constexpr u32 NUM_BUFFERS = 56;
static constexpr u32 NUM_SAMPLERS = 16;
static constexpr u32 NUM_FMASKS = 8;

using SharpLocation = u16;

constexpr SharpLocation UNKNOWN_LOCATION = std::numeric_limits<u16>::max();

template <typename T>
struct SharpFetch {
    static constexpr std::size_t N = sizeof(T) / sizeof(u32);
    static_assert(N <= 8);

    enum class Summary : u8 {
        SingleLoad,
        MultiLoad,
        Invalid,
    };

    Summary summary{Summary::MultiLoad};
    std::array<u32, N> immediates;
    std::array<SharpLocation, N> offsets;
    u8 load_mask;

    bool operator==(const SharpFetch&) const = default;

    template <u32 num_dwords = N>
        requires(num_dwords <= N)
    constexpr bool Fetch(const u32* flatbuf, T* out) const {
        if (summary == Summary::SingleLoad) [[likely]] {
            std::memcpy(out, flatbuf + offsets[0], num_dwords * sizeof(u32));
            return true;
        } else if (summary == Summary::Invalid) [[unlikely]] {
            return false;
        }
        u8 mask = load_mask;
        std::array<u32, num_dwords> out_dw;
        for (u32 i = 0; i < num_dwords; i++) {
            out_dw[i] = (mask & 1) ? flatbuf[offsets[i]] : immediates[i];
            mask >>= 1;
        }
        std::memcpy(out, out_dw.data(), sizeof(out_dw));
        return true;
    }
};

enum class SharpFetchPostOp : u8 {
    None,
    // For buffers
    BitwiseOrDw1WithImm,
    OffsetByProgramBase,
    ClearStrideAndBitshiftDw2WithImm,
    // For images,
    ConvertCubeTo2DArray,
    BitwiseAndDw1WithImm,
    // For samplers
    DisableAnisoIfSingleLod,
    ForceRepeatXyzClamp,
    ForceLastTexelXyClamp,
    ClearAnisoRatioAndThreshold,
};

enum class BufferType : u8 {
    Guest,
    Flatbuf,
    BdaPagetable,
    FaultBuffer,
    GdsBuffer,
    SharedMemory,
    ClipPlanes,
    OrderedCountUtility,
};

struct BufferResource {
    SharpFetch<AmdGpu::Buffer> sharp_fetch{};
    IR::Type used_types{};
    BufferType buffer_type{};
    bool is_written{};
    bool is_formatted{};
    SharpFetchPostOp post_op{};
    u32 post_op_dw1_mask{};
    u32 post_op_dw2_shift{};

    bool IsSpecial() const noexcept {
        return buffer_type != BufferType::Guest;
    }

    constexpr AmdGpu::Buffer GetSharp(const auto& info) const noexcept {
        AmdGpu::Buffer buffer;
        if (!sharp_fetch.Fetch(info.flattened_ud_buf.data(), &buffer)) {
            return AmdGpu::Buffer::Null();
        }
        if (post_op == SharpFetchPostOp::BitwiseOrDw1WithImm) {
            reinterpret_cast<u32*>(&buffer)[1] |= post_op_dw1_mask;
        } else if (post_op == SharpFetchPostOp::ClearStrideAndBitshiftDw2WithImm) {
            buffer.stride = 0;
            buffer.num_records <<= post_op_dw2_shift;
        } else if (post_op == SharpFetchPostOp::OffsetByProgramBase) {
            buffer.base_address += info.pgm_base;
        }
        if (!buffer.Valid()) {
            return AmdGpu::Buffer::Null();
        }
        return buffer;
    }
};
using BufferResourceList = boost::container::static_vector<BufferResource, NUM_BUFFERS>;

enum class MipStorageFallbackMode : u16 {
    None,
    DynamicIndex,
    ConstantIndex,
};

/// Unsigned format with the texel size of the given one, for access to the raw bits of a texel.
/// Invalid when a texel has no bits of its own.
constexpr AmdGpu::DataFormat PackedTexelFormat(AmdGpu::DataFormat format) {
    using AmdGpu::DataFormat;
    switch (format) {
    case DataFormat::Format8:
        return DataFormat::Format8;
    case DataFormat::Format16:
    case DataFormat::Format8_8:
    case DataFormat::Format5_6_5:
    case DataFormat::Format1_5_5_5:
    case DataFormat::Format5_5_5_1:
    case DataFormat::Format4_4_4_4:
        return DataFormat::Format16;
    case DataFormat::Format32:
    case DataFormat::Format16_16:
    case DataFormat::Format10_11_11:
    case DataFormat::Format11_11_10:
    case DataFormat::Format10_10_10_2:
    case DataFormat::Format2_10_10_10:
    case DataFormat::Format8_8_8_8:
    case DataFormat::Format8_24:
    case DataFormat::Format24_8:
    case DataFormat::Format5_9_9_9:
        return DataFormat::Format32;
    case DataFormat::Format32_32:
    case DataFormat::Format16_16_16_16:
    case DataFormat::FormatX24_8_32:
        return DataFormat::Format32_32;
    case DataFormat::Format32_32_32:
        return DataFormat::Format32_32_32;
    case DataFormat::Format32_32_32_32:
        return DataFormat::Format32_32_32_32;
    default:
        return DataFormat::FormatInvalid;
    }
}

struct ImageResource {
    SharpFetch<AmdGpu::Image> sharp_fetch{};
    bool is_depth{};
    bool is_atomic{};
    bool is_integer_atomic{};
    bool is_array{};
    bool is_written{};
    bool is_r128{};
    IR::PackedTexel packed{};
    u8 constant_mip_index{};
    MipStorageFallbackMode mip_fallback_mode{};
    SharpFetchPostOp post_op{};
    u32 post_op_dw1_mask{};

    constexpr AmdGpu::Image GetSharp(const auto& info) const noexcept {
        AmdGpu::Image image{};
        if (!Fetch(info.flattened_ud_buf.data(), &image)) {
            return AmdGpu::Image::Null(is_depth);
        }
        if (post_op == SharpFetchPostOp::ConvertCubeTo2DArray) {
            image.type = u64(AmdGpu::ImageType::Color2DArray);
            image.depth = (image.depth + 1) * 6 - 1;
        } else if (post_op == SharpFetchPostOp::BitwiseAndDw1WithImm) {
            reinterpret_cast<u32*>(&image)[1] &= post_op_dw1_mask;
        }
        if (!image.Valid()) {
            image = AmdGpu::Image::Null(is_depth);
        } else if (is_depth) {
            const auto data_fmt = image.GetDataFmt();
            if (data_fmt != AmdGpu::DataFormat::Format16 &&
                data_fmt != AmdGpu::DataFormat::Format32) {
                image = AmdGpu::Image::Null(true);
            }
        }
        if (packed != IR::PackedTexel::None) {
            ViewPackedTexels(image);
        }
        if (is_integer_atomic) {
            ViewAtomicTexels(image);
        }
        return image;
    }

    /// The _PCK instructions move the bits of a texel whatever its format and dst_sel say. An
    /// integer view of the same size does that; dwords the texel does not have read as zero.
    constexpr void ViewPackedTexels(AmdGpu::Image& image) const noexcept {
        const auto format = PackedTexelFormat(AmdGpu::DataFormat(image.data_format));
        if (format == AmdGpu::DataFormat::FormatInvalid) {
            return;
        }
        using AmdGpu::CompSwizzle;
        const u32 num_dwords = AmdGpu::NumComponents(format);
        const bool is_signed = packed == IR::PackedTexel::Signed;
        image.data_format = u64(format);
        image.num_format = u64(is_signed ? AmdGpu::NumberFormat::Sint : AmdGpu::NumberFormat::Uint);
        image.dst_sel_x = u64(CompSwizzle::Red);
        image.dst_sel_y = u64(num_dwords > 1 ? CompSwizzle::Green : CompSwizzle::Zero);
        image.dst_sel_z = u64(num_dwords > 2 ? CompSwizzle::Blue : CompSwizzle::Zero);
        image.dst_sel_w = u64(num_dwords > 3 ? CompSwizzle::Alpha : CompSwizzle::Zero);
    }

    /// Integer atomics work on the bits of a 32-bit texel whatever its number format says, and
    /// also on the image that stands in for an empty T#.
    constexpr void ViewAtomicTexels(AmdGpu::Image& image) const noexcept {
        const auto format = AmdGpu::DataFormat(image.data_format);
        if (PackedTexelFormat(format) != AmdGpu::DataFormat::Format32) {
            return;
        }
        if (format != AmdGpu::DataFormat::Format32) {
            using AmdGpu::CompSwizzle;
            image.data_format = u64(AmdGpu::DataFormat::Format32);
            image.dst_sel_x = u64(CompSwizzle::Red);
            image.dst_sel_y = u64(CompSwizzle::Zero);
            image.dst_sel_z = u64(CompSwizzle::Zero);
            image.dst_sel_w = u64(CompSwizzle::Zero);
        }
        image.num_format = u64(AmdGpu::NumberFormat::Uint);
    }

    constexpr bool Fetch(const u32* flatbuf, AmdGpu::Image* out) const {
        if (!is_r128) {
            // Fetch full 8 byte T#
            return sharp_fetch.Fetch(flatbuf, out);
        }
        // Fetch r128 T# and fix pitch
        if (!sharp_fetch.Fetch<4>(flatbuf, out)) {
            return false;
        }
        out->pitch = out->width;
        return true;
    }

    u32 NumBindings(const auto& info) const {
        const AmdGpu::Image tsharp = GetSharp(info);
        return (mip_fallback_mode == MipStorageFallbackMode::DynamicIndex)
                   ? (tsharp.last_level - tsharp.base_level + 1)
                   : 1;
    }
};
using ImageResourceList = boost::container::static_vector<ImageResource, NUM_IMAGES>;

struct SamplerResource {
    SharpFetch<AmdGpu::Sampler> sharp_fetch{};
    SharpFetchPostOp post_op{};
    SharpLocation post_op_tsharp_dw3_off{};
    bool is_depth{};

    constexpr AmdGpu::Sampler GetSharp(const auto& info) const noexcept {
        AmdGpu::Sampler sampler{};
        sharp_fetch.Fetch(info.flattened_ud_buf.data(), &sampler);
        if (post_op == SharpFetchPostOp::DisableAnisoIfSingleLod) {
            const u32 tsharp_dw3 = info.flattened_ud_buf[post_op_tsharp_dw3_off];
            if (((tsharp_dw3 >> 12) & 0xff) == 0) {
                sampler.max_aniso.Assign(AmdGpu::AnisoRatio::One);
            }
        } else if (post_op == SharpFetchPostOp::ForceRepeatXyzClamp) {
            sampler.clamp_x.Assign(AmdGpu::ClampMode::Wrap);
            sampler.clamp_y.Assign(AmdGpu::ClampMode::Wrap);
            sampler.clamp_z.Assign(AmdGpu::ClampMode::Wrap);
        } else if (post_op == SharpFetchPostOp::ForceLastTexelXyClamp) {
            sampler.clamp_x.Assign(AmdGpu::ClampMode::ClampLastTexel);
            sampler.clamp_y.Assign(AmdGpu::ClampMode::ClampLastTexel);
            sampler.clamp_z.Assign(AmdGpu::ClampMode::Wrap);
        } else if (post_op == SharpFetchPostOp::ClearAnisoRatioAndThreshold) {
            sampler.max_aniso.Assign(AmdGpu::AnisoRatio::One);
            sampler.aniso_threshold.Assign(0);
        }
        return sampler;
    }
};
using SamplerResourceList = boost::container::static_vector<SamplerResource, NUM_SAMPLERS>;

struct FMaskResource {
    SharpLocation sharp_idx;

    constexpr AmdGpu::Image GetSharp(const auto& info) const noexcept {
        return info.template ReadUdSharp<AmdGpu::Image>(sharp_idx);
    }
};
using FMaskResourceList = boost::container::static_vector<FMaskResource, NUM_FMASKS>;

struct PushData {
    static constexpr u32 XOffsetIndex = 0;
    static constexpr u32 YOffsetIndex = 1;
    static constexpr u32 XScaleIndex = 2;
    static constexpr u32 YScaleIndex = 3;
    static constexpr u32 BufOffsetIndex = 4;

    float xoffset;
    float yoffset;
    float xscale;
    float yscale;
    std::array<u8, NUM_BUFFERS> buf_offsets;

    void AddOffset(u32 binding, u32 offset) {
        ASSERT(offset < 256 && binding < buf_offsets.size());
        buf_offsets[binding] = offset;
    }
};
static_assert(sizeof(PushData) <= 128,
              "PushData size is greater than minimum size guaranteed by Vulkan spec");

} // namespace Shader
