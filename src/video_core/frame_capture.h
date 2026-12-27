// SPDX-FileCopyrightText: Copyright 2026 ArnaSX
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include <fmt/format.h>

#include "common/types.h"
#include "video_core/buffer_cache/buffer.h"
#include "video_core/texture_cache/image.h"

namespace Vulkan {
class Instance;
class Scheduler;
} // namespace Vulkan

namespace VideoCore {

/// One key press (Ctrl+F9) writes what the GPU did during a few guest frames into one zip file: a
/// line per draw, dispatch and texture cache event, and a small picture of every image a draw or
/// dispatch wrote, taken before the next one that does not write it. A broken picture can then be
/// followed back to the first image that is wrong. No game file or shader code is stored.
///
/// Everything but the static functions runs on the GPU command processor thread.
class FrameCapture {
public:
    /// A level and layer of an image that an operation wrote.
    struct Written {
        ImageId id;
        u64 uid;
        VAddr address;
        u32 level;
        u32 layer;
        u64 operation;
    };
    /// What a picture is taken from. The image must be ready to be read by a transfer.
    struct Source {
        vk::Image image;
        vk::Format format;
        vk::ImageType type;
        u32 width;
        u32 height;
        u32 num_samples;
        u32 num_bits;
        bool is_block;
    };
    /// Finds the image and makes it ready, outside of a render pass.
    using Prepare = std::function<std::optional<Source>(const Written&)>;

    explicit FrameCapture(const Vulkan::Instance& instance, Vulkan::Scheduler& scheduler,
                          Prepare&& prepare);
    ~FrameCapture();

    FrameCapture(const FrameCapture&) = delete;
    FrameCapture& operator=(const FrameCapture&) = delete;

    /// Any thread. The recording starts at the first operation after the next guest flip.
    static void Request();
    static void OnGuestFlip(s32 buffer_index, VAddr address);

    /// Any thread: what to show over the game right now, if anything.
    [[nodiscard]] static std::string Message();

    [[nodiscard]] static bool IsActive() noexcept {
        return state.load(std::memory_order_relaxed) != State::Idle;
    }
    [[nodiscard]] static bool IsRecording() noexcept {
        return state.load(std::memory_order_relaxed) == State::Recording;
    }

    /// Any thread: a line about something that is not a draw or dispatch.
    template <typename... Args>
    static void Note(fmt::format_string<Args...> format, Args&&... args) {
        if (IsRecording()) {
            AddNote(fmt::format(format, std::forward<Args>(args)...));
        }
    }
    /// Any thread: the image is about to be deleted.
    static void Forget(u64 uid);
    [[nodiscard]] static std::string Describe(const Image& image);

    /// Starts or ends a recording. Call before an operation prepares anything: ending one waits
    /// for the GPU and restarts the command buffer.
    void BeginOperation();
    /// Takes the pending pictures. Images at the given addresses are left for later: the next
    /// operation goes on writing them.
    void TakePictures(std::span<const VAddr> targets = {});
    void Wrote(ImageId id, const Image& image, u32 level, u32 layer);
    /// Appends the recorded operation; its written images become pending.
    void EndOperation(std::string line);

    /// Where the last finished capture is.
    [[nodiscard]] const std::filesystem::path& LastFile() const noexcept {
        return last_file;
    }

private:
    enum class State : u32 { Idle, Requested, Recording };

    static constexpr u32 Flips = 3;
    static constexpr u32 PictureSide = 480;
    static constexpr u32 SlotCount = 32;
    static constexpr u64 SlotBytes = u64{PictureSide} * PictureSide * 8;
    static constexpr u32 MaxPictures = 900;
    static constexpr u32 MaxLines = 200000;

    /// A picture whose texels are on their way to a slot of the readback buffer.
    struct Picture {
        std::string name;
        size_t line;
        vk::Format format;
        u32 width;
        u32 height;
        u32 source_width;
        u32 source_height;
        u32 num_bits;
    };
    struct Scratch {
        vk::Format format;
        UniqueImage image;
    };
    struct File {
        std::string name;
        std::vector<u8> data;
    };

    static void AddNote(std::string line);

    void Start();
    void Finish();
    void TakePicture(const Written& written);
    void DevelopPictures();
    [[nodiscard]] vk::Image FindScratch(vk::Format format);
    void DrainNotes();
    void AddLine(std::string line);

    static inline std::atomic<State> state{State::Idle};
    static inline std::atomic<u32> flips{};

    const Vulkan::Instance& instance;
    Vulkan::Scheduler& scheduler;
    Prepare prepare;
    bool waiting{}; ///< For the flip a requested recording starts at.
    u32 first_flip{};
    u64 operation{};
    u32 picture_count{};
    std::string first_suspect;
    std::vector<std::string> lines;
    std::vector<Written> pending;
    std::vector<Written> written_now; ///< By the operation being recorded.
    std::vector<Picture> pictures;
    std::vector<Scratch> scratches;
    std::unique_ptr<Buffer> readback;
    std::vector<File> files;
    std::filesystem::path last_file;
};

} // namespace VideoCore
