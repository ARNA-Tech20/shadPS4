// SPDX-FileCopyrightText: Copyright 2026 ArnaSX
// SPDX-License-Identifier: GPL-2.0-or-later

#include <boost/container/static_vector.hpp>

#include "shader_recompiler/runtime_info.h"
#include "video_core/amdgpu/liverpool.h"
#include "video_core/renderer_vulkan/vk_rasterizer.h"
#include "video_core/renderer_vulkan/vk_runtime.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"

// What the rasterizer tells a frame capture. The capture itself is in video_core/frame_capture.

namespace Vulkan {

using VideoCore::FrameCapture;

std::optional<FrameCapture::Source> Rasterizer::PreparePicture(
    const FrameCapture::Written& written) {
    auto& image = texture_cache.GetImage(written.id);
    if (image.image_uid != written.uid || !image.backing || !image.GetImage()) {
        return std::nullopt;
    }
    const auto& info = image.info;
    const FrameCapture::Source source = {
        .image = image.GetImage(),
        .format = image.backing->image.image_ci.format,
        .type = image.backing->image.image_ci.imageType,
        .width = std::max(info.size.width >> written.level, 1u),
        .height = std::max(info.size.height >> written.level, 1u),
        .num_samples = image.backing->num_samples,
        .num_bits = info.num_bits,
        .is_block = info.props.is_block != 0,
    };
    if (written.level >= info.resources.levels || written.layer >= info.resources.layers) {
        return std::nullopt;
    }
    if (source.num_samples == 1) {
        runtime.Transit(&image, vk::ImageLayout::eTransferSrcOptimal,
                        vk::PipelineStageFlagBits2::eAllTransfer,
                        vk::AccessFlagBits2::eTransferRead);
    }
    runtime.FlushBarriers();
    scheduler.EndRendering();
    return source;
}

void Rasterizer::BeginCapturedOperation(bool is_compute) {
    frame_capture.BeginOperation();
    if (!FrameCapture::IsRecording()) {
        return;
    }
    // A pass of many draws gets one picture, when something else follows it.
    boost::container::static_vector<VAddr, AmdGpu::NUM_COLOR_BUFFERS + 1> targets;
    if (!is_compute) {
        const auto& regs = liverpool->regs;
        for (u32 cb = 0; cb < AmdGpu::NUM_COLOR_BUFFERS; cb++) {
            if (regs.color_buffers[cb] && regs.color_target_mask.GetMask(cb) != 0) {
                targets.push_back(regs.color_buffers[cb].Address());
            }
        }
        if (regs.depth_control.depth_enable && regs.depth_buffer.DepthValid()) {
            targets.push_back(regs.depth_buffer.DepthAddress());
        }
    }
    frame_capture.TakePictures(targets);
}

void Rasterizer::RecordOperation(const Pipeline* pipeline, std::string line) {
    u32 stage_index = 0;
    for (const auto* stage : pipeline->GetStages()) {
        if (!stage) {
            continue;
        }
        line += fmt::format("\n      {} {:#x}", stage->hw_stage, stage->pgm_hash);
        const u32 first = stage_index < stage_image_writes.size()
                              ? stage_image_writes[stage_index].first_image_binding
                              : num_bound_images;
        const u32 last = stage_index + 1 < stage_image_writes.size()
                             ? stage_image_writes[stage_index + 1].first_image_binding
                             : num_bound_images;
        stage_index++;
        for (u32 i = first; i < last; i++) {
            const auto& [image_id, desc] = image_bindings[i];
            if (!image_id) {
                line += fmt::format("\n        tex{} none", i - first);
                continue;
            }
            const auto& image = texture_cache.GetImage(image_id);
            const auto& view = desc.view_info;
            line += fmt::format("\n        tex{} {} {} view {} level {}+{} layer {}+{}", i - first,
                                view.is_storage ? "RW" : "R", FrameCapture::Describe(image),
                                vk::to_string(view.format), view.range.base.level,
                                view.range.extent.levels, view.range.base.layer,
                                view.range.extent.layers);
            if (view.is_storage) {
                frame_capture.Wrote(image_id, image, view.range.base.level, view.range.base.layer);
            }
        }
        for (u32 i = 0; i < stage->buffers.size(); i++) {
            const auto& buffer = stage->buffers[i];
            if (buffer.IsSpecial()) {
                continue;
            }
            const auto sharp = buffer.GetSharp(*stage);
            if (sharp.base_address != 0 && sharp.GetSize() != 0) {
                line +=
                    fmt::format("\n        buf{} {} {:#x}+{:#x}", i, buffer.is_written ? "RW" : "R",
                                u64{sharp.base_address}, sharp.GetSize());
            }
        }
        if (stage->uses_dma) {
            line += "\n        reads memory by address";
        }
    }
    frame_capture.EndOperation(std::move(line));
}

void Rasterizer::RecordDraw(const GraphicsPipeline* pipeline, std::string_view kind) {
    const auto& regs = liverpool->regs;
    const auto& viewport = regs.viewports[0];
    const auto scissor = regs.GetCombinedScissor();
    std::string line =
        fmt::format("draw {} count {} instances {} primitive {}, viewport center {:g},{:g} half "
                    "size {:g},{:g}, "
                    "scissor {},{} to {},{}",
                    kind, regs.num_indices, regs.num_instances.NumInstances(),
                    static_cast<u32>(regs.primitive_type), viewport.xoffset, viewport.yoffset,
                    viewport.xscale, viewport.yscale, scissor.top_left_x, scissor.top_left_y,
                    scissor.bottom_right_x, scissor.bottom_right_y);
    const u32 num_color_attachments = std::bit_width(pipeline->GetGraphicsKey().mrt_mask);
    for (u32 cb = 0; cb < num_color_attachments; cb++) {
        const auto& [image_id, desc] = cb_descs[cb];
        if (!image_id) {
            continue;
        }
        const auto& image = texture_cache.GetImage(image_id);
        const auto& base = desc.view_info.range.base;
        line += fmt::format("\n      RT{} {} view {} level {} layer {} mask {:#x}{}", cb,
                            FrameCapture::Describe(image), vk::to_string(desc.view_info.format),
                            base.level, base.layer, regs.color_target_mask.GetMask(cb),
                            regs.blend_control[cb].enable ? " blended" : "");
        frame_capture.Wrote(image_id, image, base.level, base.layer);
    }
    if (const auto& [image_id, desc] = db_desc; image_id) {
        const auto& image = texture_cache.GetImage(image_id);
        const auto& control = regs.depth_control;
        const bool is_clear = regs.depth_render_control.depth_clear_enable != 0;
        line += fmt::format("\n      depth {} test {} write {} compare {}{}",
                            FrameCapture::Describe(image), u32{control.depth_enable},
                            u32{control.depth_write_enable}, static_cast<u32>(control.depth_func),
                            is_clear ? " clear" : "");
        if (control.depth_enable && control.depth_write_enable) {
            const auto& base = desc.view_info.range.base;
            frame_capture.Wrote(image_id, image, base.level, base.layer);
        }
    }
    RecordOperation(pipeline, std::move(line));
}

} // namespace Vulkan
