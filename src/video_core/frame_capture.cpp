// SPDX-FileCopyrightText: Copyright 2026 ArnaSX
// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <ranges>
#include <miniz.h>
#include <stb_image_write.h>

#include "common/elf_info.h"
#include "common/io_file.h"
#include "common/logging/log.h"
#include "common/path_util.h"
#include "common/scm_rev.h"
#include "video_core/frame_capture.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"

#include <vulkan/vulkan_format_traits.hpp>

namespace VideoCore {

namespace {

std::mutex notes_mutex;
std::vector<std::string> notes;
std::vector<u64> forgotten;

std::mutex message_mutex;
std::string message;
std::chrono::steady_clock::time_point message_end;

void ShowMessage(std::string text) {
    std::scoped_lock lock{message_mutex};
    message = std::move(text);
    message_end = std::chrono::steady_clock::now() + std::chrono::seconds{6};
}

bool IsDepth(vk::Format format) {
    switch (format) {
    case vk::Format::eD16Unorm:
    case vk::Format::eX8D24UnormPack32:
    case vk::Format::eD32Sfloat:
    case vk::Format::eD16UnormS8Uint:
    case vk::Format::eD24UnormS8Uint:
    case vk::Format::eD32SfloatS8Uint:
        return true;
    default:
        return false;
    }
}

bool HasStencil(vk::Format format) {
    return format == vk::Format::eD16UnormS8Uint || format == vk::Format::eD24UnormS8Uint ||
           format == vk::Format::eD32SfloatS8Uint;
}

/// The format a picture is read back in. A blit converts to it, except for depth.
vk::Format PictureFormat(vk::Format format) {
    if (IsDepth(format)) {
        return format;
    }
    const std::string_view numeric = vk::componentNumericFormat(format, 0);
    if (numeric == "UINT") {
        return vk::Format::eR32G32B32A32Uint;
    }
    if (numeric == "SINT") {
        return vk::Format::eR32G32B32A32Sint;
    }
    return vk::Format::eR16G16B16A16Sfloat;
}

float HalfToFloat(u16 half) {
    const u32 sign = (half & 0x8000u) << 16;
    const u32 exponent = (half >> 10) & 0x1fu;
    const u32 mantissa = half & 0x3ffu;
    if (exponent == 0) {
        const float value = std::ldexp(static_cast<float>(mantissa), -24);
        return sign != 0 ? -value : value;
    }
    return std::bit_cast<float>(sign | (exponent == 31 ? 0x7f800000u : (exponent + 112u) << 23) |
                                (mantissa << 13));
}

template <typename T>
T Load(const u8* data, size_t index) {
    T value;
    std::memcpy(&value, data + index * sizeof(T), sizeof(T));
    return value;
}

using Texel = std::array<float, 4>;

Texel LoadTexel(vk::Format format, const u8* data, size_t index) {
    Texel texel{};
    switch (format) {
    case vk::Format::eR16G16B16A16Sfloat:
        for (size_t c = 0; c < 4; c++) {
            texel[c] = HalfToFloat(Load<u16>(data, index * 4 + c));
        }
        break;
    case vk::Format::eR32G32B32A32Uint:
        for (size_t c = 0; c < 4; c++) {
            texel[c] = static_cast<float>(Load<u32>(data, index * 4 + c));
        }
        break;
    case vk::Format::eR32G32B32A32Sint:
        for (size_t c = 0; c < 4; c++) {
            texel[c] = static_cast<float>(Load<s32>(data, index * 4 + c));
        }
        break;
    case vk::Format::eD16Unorm:
    case vk::Format::eD16UnormS8Uint:
        texel.fill(static_cast<float>(Load<u16>(data, index)) / 65535.0f);
        break;
    case vk::Format::eX8D24UnormPack32:
    case vk::Format::eD24UnormS8Uint:
        texel.fill(static_cast<float>(Load<u32>(data, index) & 0xffffffu) / 16777215.0f);
        break;
    default:
        texel.fill(Load<float>(data, index));
        break;
    }
    for (float& component : texel) {
        if (!std::isfinite(component)) {
            component = 0.0f;
        }
    }
    return texel;
}

/// Compares the two colors of a checkerboard of tiles.
struct TileSummary {
    std::array<u32, 2> tiles{};
    std::array<u32, 2> empty{};
    std::array<double, 2> sum{};

    /// One color is much emptier or darker than the other.
    bool Suspect() const {
        if (tiles[0] < 4 || tiles[1] < 4) {
            return false;
        }
        const double empty_even = static_cast<double>(empty[0]) / tiles[0];
        const double empty_odd = static_cast<double>(empty[1]) / tiles[1];
        const double mean_even = sum[0] / tiles[0];
        const double mean_odd = sum[1] / tiles[1];
        return std::abs(empty_even - empty_odd) > 0.3 ||
               std::max(mean_even, mean_odd) > 4.0 * std::min(mean_even, mean_odd) + 1e-6;
    }

    std::string Text() const {
        return fmt::format("empty {}/{} : {}/{}, mean {:.4g} : {:.4g}", empty[0], tiles[0],
                           empty[1], tiles[1], tiles[0] != 0 ? sum[0] / tiles[0] : 0.0,
                           tiles[1] != 0 ? sum[1] / tiles[1] : 0.0);
    }
};

TileSummary SummarizeTiles(std::span<const Texel> texels, u32 width, u32 height, float tile_width,
                           float tile_height) {
    TileSummary result;
    if (tile_width < 3.0f || tile_height < 3.0f) {
        return result;
    }
    const u32 columns = static_cast<u32>(static_cast<float>(width) / tile_width);
    const u32 rows = static_cast<u32>(static_cast<float>(height) / tile_height);
    for (u32 row = 0; row < rows; row++) {
        for (u32 column = 0; column < columns; column++) {
            // The border texels can belong to the neighbor after scaling.
            const u32 x0 = static_cast<u32>(static_cast<float>(column) * tile_width) + 1;
            const u32 x1 = static_cast<u32>(static_cast<float>(column + 1) * tile_width) - 1;
            const u32 y0 = static_cast<u32>(static_cast<float>(row) * tile_height) + 1;
            const u32 y1 = static_cast<u32>(static_cast<float>(row + 1) * tile_height) - 1;
            double sum = 0.0;
            u32 count = 0;
            for (u32 y = y0; y < y1; y++) {
                for (u32 x = x0; x < x1; x++, count++) {
                    const Texel& texel = texels[size_t{y} * width + x];
                    sum += std::abs(texel[0]) + std::abs(texel[1]) + std::abs(texel[2]);
                }
            }
            if (count == 0) {
                continue;
            }
            const u32 parity = (row + column) & 1;
            result.tiles[parity]++;
            result.empty[parity] += sum == 0.0 ? 1 : 0;
            result.sum[parity] += sum / count;
        }
    }
    return result;
}

std::string TitleId() {
    std::string title{Common::ElfInfo::Instance().GameSerial()};
    const bool is_plain = std::ranges::all_of(title, [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
    });
    return title.empty() || !is_plain ? "game" : title;
}

} // Anonymous namespace

FrameCapture::FrameCapture(const Vulkan::Instance& instance_, Vulkan::Scheduler& scheduler_,
                           Prepare&& prepare_)
    : instance{instance_}, scheduler{scheduler_}, prepare{std::move(prepare_)} {}

FrameCapture::~FrameCapture() {
    state.store(State::Idle, std::memory_order_relaxed);
}

void FrameCapture::Request() {
    State expected = State::Idle;
    if (state.compare_exchange_strong(expected, State::Requested)) {
        LOG_INFO(Render, "Frame capture requested");
        ShowMessage("Frame capture: recording, the game pauses for a moment");
    }
}

std::string FrameCapture::Message() {
    std::scoped_lock lock{message_mutex};
    if (!message.empty() && std::chrono::steady_clock::now() >= message_end) {
        message.clear();
    }
    return message;
}

void FrameCapture::OnGuestFlip(s32 buffer_index, VAddr address) {
    flips.fetch_add(1, std::memory_order_relaxed);
    Note("==== guest flip, display buffer {} at {:#x} ====", buffer_index, address);
}

void FrameCapture::AddNote(std::string line) {
    std::scoped_lock lock{notes_mutex};
    if (notes.size() < MaxLines) {
        notes.push_back(std::move(line));
    }
}

void FrameCapture::Forget(u64 uid) {
    if (IsRecording()) {
        std::scoped_lock lock{notes_mutex};
        forgotten.push_back(uid);
    }
}

std::string FrameCapture::Describe(const Image& image) {
    const auto& info = image.info;
    std::string text = fmt::format("img{} {:#x}+{:#x} {}x{}", image.image_uid, info.guest_address,
                                   info.guest_size, info.size.width, info.size.height);
    if (info.size.depth > 1) {
        text += fmt::format("x{}", info.size.depth);
    }
    if (info.resources.levels > 1) {
        text += fmt::format(" mips{}", info.resources.levels);
    }
    if (info.resources.layers > 1) {
        text += fmt::format(" layers{}", info.resources.layers);
    }
    if (info.num_samples > 1) {
        text += fmt::format(" msaa{}", info.num_samples);
    }
    text += fmt::format(" {} tile{} pitch{}", vk::to_string(info.pixel_format),
                        static_cast<u32>(info.tile_mode), info.pitch);
    if (info.meta_info.cmask_addr != 0) {
        text += fmt::format(" cmask@{:#x}", info.meta_info.cmask_addr);
    }
    if (info.meta_info.htile_addr != 0) {
        text += fmt::format(" htile@{:#x}", info.meta_info.htile_addr);
    }
    if (True(image.flags & ImageFlagBits::GpuModified)) {
        text += " gpu-modified";
    }
    if (True(image.flags & ImageFlagBits::Dirty)) {
        text += " dirty";
    }
    return text;
}

void FrameCapture::AddLine(std::string line) {
    if (lines.size() < MaxLines) {
        lines.push_back(std::move(line));
    }
}

void FrameCapture::DrainNotes() {
    std::scoped_lock lock{notes_mutex};
    for (const auto& note : notes) {
        AddLine("    " + note);
    }
    notes.clear();
    for (const u64 uid : forgotten) {
        const auto is_forgotten = [uid](const Written& written) { return written.uid == uid; };
        std::erase_if(pending, is_forgotten);
        std::erase_if(written_now, is_forgotten);
    }
    forgotten.clear();
}

void FrameCapture::BeginOperation() {
    const u32 current_flip = flips.load(std::memory_order_relaxed);
    if (!IsRecording()) {
        if (!waiting) {
            waiting = true;
            first_flip = current_flip;
        } else if (current_flip != first_flip) {
            Start();
        }
        return;
    }
    DrainNotes();
    if (current_flip - first_flip >= Flips) {
        Finish();
    } else if (pictures.size() + pending.size() > SlotCount) {
        DevelopPictures();
    }
}

void FrameCapture::Start() {
    {
        std::scoped_lock lock{notes_mutex};
        notes.clear();
        forgotten.clear();
    }
    lines.clear();
    pending.clear();
    written_now.clear();
    pictures.clear();
    files.clear();
    first_suspect.clear();
    waiting = false;
    operation = 0;
    picture_count = 0;
    first_flip = flips.load(std::memory_order_relaxed);
    if (!readback) {
        readback = std::make_unique<Buffer>(instance, 0, SlotBytes * SlotCount,
                                            MemoryType::HostCached, "Frame capture readback");
    }
    AddLine(fmt::format("ArnaSX PS4 frame capture, shadPS4 {}", Common::g_scm_rev));
    AddLine(fmt::format("Title {}, GPU {} (vendor {:#x}, driver {:#x})", TitleId(),
                        instance.GetModelName(), instance.GetVendorID(),
                        instance.GetDriverVersion()));
    AddLine("img<n> is one host image. R and W mark what a stage reads and writes. Tile figures "
            "compare the two colors of a checkerboard (even : odd).");
    AddLine({}); // The first suspect goes here.
    state.store(State::Recording, std::memory_order_relaxed);
}

void FrameCapture::Wrote(ImageId id, const Image& image, u32 level, u32 layer) {
    written_now.push_back({
        .id = id,
        .uid = image.image_uid,
        .address = image.info.guest_address,
        .level = level,
        .layer = layer,
        .operation = operation + 1,
    });
}

void FrameCapture::EndOperation(std::string line) {
    operation++;
    DrainNotes();
    AddLine(fmt::format("#{} {}", operation, line));
    for (const auto& written : written_now) {
        const auto it = std::ranges::find_if(pending, [&](const Written& other) {
            return other.uid == written.uid && other.level == written.level &&
                   other.layer == written.layer;
        });
        if (it != pending.end()) {
            it->operation = operation;
        } else {
            pending.push_back(written);
        }
    }
    written_now.clear();
}

void FrameCapture::TakePictures(std::span<const VAddr> targets) {
    DrainNotes();
    std::vector<Written> later;
    for (const auto& written : pending) {
        if (std::ranges::contains(targets, written.address)) {
            later.push_back(written);
        } else {
            TakePicture(written);
        }
    }
    pending = std::move(later);
}

vk::Image FrameCapture::FindScratch(vk::Format format) {
    const auto it = std::ranges::find(scratches, format, &Scratch::format);
    if (it != scratches.end()) {
        return it->image;
    }
    auto& scratch =
        scratches.emplace_back(format, UniqueImage{instance.GetDevice(), instance.GetAllocator()});
    if (instance.IsFormatSupported(format, vk::FormatFeatureFlagBits2::eBlitDst |
                                               vk::FormatFeatureFlagBits2::eTransferSrc)) {
        scratch.image.Create({
            .imageType = vk::ImageType::e2D,
            .format = format,
            .extent = {PictureSide, PictureSide, 1},
            .mipLevels = 1,
            .arrayLayers = 1,
            .samples = vk::SampleCountFlagBits::e1,
            .tiling = vk::ImageTiling::eOptimal,
            .usage = vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst,
        });
    }
    return scratch.image;
}

void FrameCapture::TakePicture(const Written& written) {
    if (picture_count >= MaxPictures) {
        return;
    }
    const std::string what =
        fmt::format("  picture of img{} after #{}", written.uid, written.operation);
    if (pictures.size() >= SlotCount) {
        return AddLine(what + ": none, too many images written by one operation");
    }
    const auto source = prepare(written);
    if (!source || source->width < 64 || source->height < 64 || source->is_block) {
        return;
    }
    if (source->num_samples > 1) {
        return AddLine(what + ": none, multisampled");
    }
    if (source->type != vk::ImageType::e2D) {
        return AddLine(what + ": none, not a 2D image");
    }
    const vk::Format format = PictureFormat(source->format);
    const vk::Image scratch =
        instance.IsFormatSupported(source->format, vk::FormatFeatureFlagBits2::eBlitSrc)
            ? FindScratch(format)
            : vk::Image{};
    if (!scratch) {
        return AddLine(what + ": none, the GPU cannot scale the format");
    }

    // 16-byte texels leave room for a quarter of the texels in a slot.
    const bool is_wide =
        format == vk::Format::eR32G32B32A32Uint || format == vk::Format::eR32G32B32A32Sint;
    const float side = static_cast<float>(is_wide ? PictureSide / 2 : PictureSide);
    const float scale =
        std::min(1.0f, side / static_cast<float>(std::max(source->width, source->height)));
    const auto scaled = [scale](u32 size) {
        return std::max(1u, static_cast<u32>(std::lround(static_cast<float>(size) * scale)));
    };
    const u32 width = scaled(source->width);
    const u32 height = scaled(source->height);
    const auto aspect =
        IsDepth(format) ? vk::ImageAspectFlagBits::eDepth : vk::ImageAspectFlagBits::eColor;
    const vk::ImageAspectFlags all_aspects = HasStencil(format)
                                                 ? aspect | vk::ImageAspectFlagBits::eStencil
                                                 : vk::ImageAspectFlags{aspect};

    const auto cmdbuf = scheduler.CommandBuffer();
    const auto transit = [&](vk::ImageLayout old_layout, vk::ImageLayout new_layout,
                             vk::AccessFlags2 src_access, vk::AccessFlags2 dst_access) {
        const vk::ImageMemoryBarrier2 barrier = {
            .srcStageMask = vk::PipelineStageFlagBits2::eAllTransfer,
            .srcAccessMask = src_access,
            .dstStageMask = vk::PipelineStageFlagBits2::eAllTransfer,
            .dstAccessMask = dst_access,
            .oldLayout = old_layout,
            .newLayout = new_layout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = scratch,
            .subresourceRange = {all_aspects, 0, 1, 0, 1},
        };
        cmdbuf.pipelineBarrier2({
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers = &barrier,
        });
    };
    transit(vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal,
            vk::AccessFlagBits2::eTransferRead, vk::AccessFlagBits2::eTransferWrite);
    const vk::ImageBlit blit = {
        .srcSubresource = {aspect, written.level, written.layer, 1},
        .srcOffsets =
            std::array{vk::Offset3D{0, 0, 0}, vk::Offset3D{static_cast<s32>(source->width),
                                                           static_cast<s32>(source->height), 1}},
        .dstSubresource = {aspect, 0, 0, 1},
        .dstOffsets = std::array{vk::Offset3D{0, 0, 0}, vk::Offset3D{static_cast<s32>(width),
                                                                     static_cast<s32>(height), 1}},
    };
    cmdbuf.blitImage(source->image, vk::ImageLayout::eTransferSrcOptimal, scratch,
                     vk::ImageLayout::eTransferDstOptimal, blit, vk::Filter::eNearest);
    transit(vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eTransferSrcOptimal,
            vk::AccessFlagBits2::eTransferWrite, vk::AccessFlagBits2::eTransferRead);
    const vk::BufferImageCopy copy = {
        .bufferOffset = pictures.size() * SlotBytes,
        .imageSubresource = {aspect, 0, 0, 1},
        .imageExtent = {width, height, 1},
    };
    cmdbuf.copyImageToBuffer(scratch, vk::ImageLayout::eTransferSrcOptimal, readback->Handle(),
                             copy);

    std::string name = fmt::format("{:04}_img{}", picture_count++, written.uid);
    if (written.level != 0 || written.layer != 0) {
        name += fmt::format("_level{}_layer{}", written.level, written.layer);
    }
    name += ".jpg";
    const size_t line = std::min<size_t>(lines.size(), MaxLines - 1);
    AddLine(fmt::format("{}: {} ({}x{} {})", what, name, source->width, source->height,
                        vk::to_string(source->format)));
    pictures.push_back({
        .name = std::move(name),
        .line = line,
        .format = format,
        .width = width,
        .height = height,
        .source_width = source->width,
        .source_height = source->height,
        .num_bits = source->num_bits,
    });
}

void FrameCapture::DevelopPictures() {
    if (pictures.empty()) {
        return;
    }
    scheduler.EndRendering();
    const vk::MemoryBarrier2 barrier = {
        .srcStageMask = vk::PipelineStageFlagBits2::eAllTransfer,
        .srcAccessMask = vk::AccessFlagBits2::eTransferWrite,
        .dstStageMask = vk::PipelineStageFlagBits2::eHost,
        .dstAccessMask = vk::AccessFlagBits2::eHostRead,
    };
    scheduler.CommandBuffer().pipelineBarrier2({
        .memoryBarrierCount = 1,
        .pMemoryBarriers = &barrier,
    });
    scheduler.Finish();
    readback->Invalidate(0, readback->SizeBytes());

    std::vector<Texel> texels;
    std::vector<float> levels;
    std::vector<u8> rgb;
    for (size_t slot = 0; slot < pictures.size(); slot++) {
        const auto& picture = pictures[slot];
        const size_t count = size_t{picture.width} * picture.height;
        const u8* data = readback->mapped_data.data() + slot * SlotBytes;
        texels.resize(count);
        levels.clear();
        for (size_t i = 0; i < count; i++) {
            texels[i] = LoadTexel(picture.format, data, i);
            const Texel& texel = texels[i];
            levels.push_back(
                std::max({std::abs(texel[0]), std::abs(texel[1]), std::abs(texel[2])}));
        }
        Texel low = texels[0];
        Texel high = texels[0];
        for (const Texel& texel : texels) {
            for (size_t c = 0; c < 4; c++) {
                low[c] = std::min(low[c], texel[c]);
                high[c] = std::max(high[c], texel[c]);
            }
        }

        // Bright scenes and integers are scaled so that the picture shows something.
        const auto rank = levels.begin() + static_cast<std::ptrdiff_t>((count - 1) * 98 / 100);
        std::ranges::nth_element(levels, rank);
        const float white = *rank > 1.0f || (*rank > 0.0f && *rank < 0.05f) ? *rank : 1.0f;
        rgb.resize(count * 3);
        for (size_t i = 0; i < count; i++) {
            for (size_t c = 0; c < 3; c++) {
                rgb[i * 3 + c] = static_cast<u8>(
                    std::clamp(std::abs(texels[i][c]) / white, 0.0f, 1.0f) * 255.0f + 0.5f);
            }
        }
        auto& file = files.emplace_back(picture.name);
        stbi_write_jpg_to_func(
            [](void* context, void* bytes, int size) {
                auto& out = *static_cast<std::vector<u8>*>(context);
                out.insert(out.end(), static_cast<u8*>(bytes), static_cast<u8*>(bytes) + size);
            },
            &file.data, static_cast<int>(picture.width), static_cast<int>(picture.height), 3,
            rgb.data(), 85);

        auto& line = lines[picture.line];
        line +=
            fmt::format("\n      min {:.4g} {:.4g} {:.4g} {:.4g} max {:.4g} {:.4g} {:.4g} {:.4g}",
                        low[0], low[1], low[2], low[3], high[0], high[1], high[2], high[3]);
        if (white != 1.0f) {
            line += fmt::format(", shown divided by {:.4g}", white);
        }
        const float scale_x =
            static_cast<float>(picture.width) / static_cast<float>(picture.source_width);
        const float scale_y =
            static_cast<float>(picture.height) / static_cast<float>(picture.source_height);
        // Macro tiles are 64 to 256 texels wide, depending on the size of a texel.
        for (const u32 tile : {64u, 128u, 256u}) {
            const auto tiles = SummarizeTiles(texels, picture.width, picture.height,
                                              static_cast<float>(tile) * scale_x,
                                              static_cast<float>(tile) * scale_y);
            if (tiles.tiles[0] + tiles.tiles[1] == 0) {
                continue;
            }
            line += fmt::format("\n      {0}x{0} tiles: {1}", tile, tiles.Text());
            if (tiles.Suspect()) {
                line += "  <<< CHECKERBOARD";
                if (first_suspect.empty()) {
                    first_suspect = picture.name;
                }
            }
        }
    }
    pictures.clear();
}

void FrameCapture::Finish() {
    TakePictures();
    DevelopPictures();
    state.store(State::Idle, std::memory_order_relaxed);
    DrainNotes();
    lines[3] = first_suspect.empty()
                   ? "No picture has a checkerboard of empty or dark tiles."
                   : fmt::format("First picture with a checkerboard: {}", first_suspect);
    std::string text;
    for (const auto& line : lines) {
        text += line;
        text += '\n';
    }

    mz_zip_archive zip{};
    void* data = nullptr;
    size_t size = 0;
    bool saved = mz_zip_writer_init_heap(&zip, 0, 0) != 0;
    for (const auto& file : files) {
        // The pictures are compressed already.
        saved = saved && mz_zip_writer_add_mem(&zip, file.name.c_str(), file.data.data(),
                                               file.data.size(), MZ_NO_COMPRESSION) != 0;
    }
    saved = saved && mz_zip_writer_add_mem(&zip, "capture.txt", text.data(), text.size(),
                                           MZ_DEFAULT_LEVEL) != 0;
    saved = saved && mz_zip_writer_finalize_heap_archive(&zip, &data, &size) != 0;

    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(
                             std::chrono::system_clock::now().time_since_epoch())
                             .count();
    const auto path = Common::FS::GetUserPath(Common::FS::PathType::CapturesDir) /
                      fmt::format("frame_{}_{}.zip", TitleId(), seconds);
    if (saved) {
        Common::FS::IOFile file{path, Common::FS::FileAccessMode::Create};
        saved =
            file.IsOpen() && file.WriteSpan(std::span{static_cast<const u8*>(data), size}) == size;
    }
    mz_free(data);
    mz_zip_writer_end(&zip);

    if (saved) {
        last_file = path;
        LOG_INFO(Render, "Frame capture: {} operations and {} pictures saved to {} ({:.1f} MB)",
                 operation, picture_count, Common::FS::PathToUTF8String(path),
                 static_cast<double>(size) / 1'000'000.0);
        ShowMessage("Frame capture saved: " + Common::FS::PathToUTF8String(path.filename()));
    } else {
        LOG_ERROR(Render, "Frame capture: could not write {}", Common::FS::PathToUTF8String(path));
        ShowMessage("Frame capture could not be saved");
    }
    lines = {};
    files = {};
}

} // namespace VideoCore
