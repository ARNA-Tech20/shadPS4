// SPDX-FileCopyrightText: Copyright 2026 ArnaSX2
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <cstddef>
#include <string_view>
#include "common/types.h"

// ArnaSX2: freeze report.
//
// When a game has been drawing and then stops showing new frames, the log normally says nothing
// about why: every thread is simply waiting. This module keeps a one-line note of what each guest
// thread is blocked in, and a watchdog writes those notes to the log when frames stop. On Windows
// it also records where each thread is executing and which game modules called it.

namespace Core::Stall {

/// Writes a short note about the object a thread waits on into `out`, for the report. It runs on
/// the watchdog thread while the game may be changing things, so it has to find the object again
/// from `object` (a handle, not a pointer it could outlive) and must never wait for a lock.
using DescribeFn = void (*)(u64 object, char* out, size_t size);

/// Marks the calling thread as blocked in `what` until the scope ends. `what` must be a string
/// literal. Scopes nest: a guest signal handler that waits while its thread is already waiting
/// puts the outer description back when it returns.
class WaitScope {
public:
    explicit WaitScope(const char* what, u64 object = 0, u64 extra = 0,
                       std::string_view name = {}, DescribeFn describe = nullptr) noexcept;
    ~WaitScope();

    WaitScope(const WaitScope&) = delete;
    WaitScope& operator=(const WaitScope&) = delete;

private:
    void* slot{};
    const char* prev_what{};
    u64 prev_object{};
    u64 prev_extra{};
    s64 prev_since_ms{};
    DescribeFn prev_describe{};
    char prev_name[32]{};
};

/// Adds the calling thread to the report. `owner` identifies the thread to SetThreadName and to
/// waits that name the thread holding a lock (the guest pthread pointer).
void RegisterCurrentThread(const void* owner, std::string_view name);
void UnregisterCurrentThread();
void SetThreadName(const void* owner, std::string_view name);

/// Remembers where a game module is loaded so addresses can be printed as "module+offset".
void NoteModule(std::string_view name, u64 base, u64 size);

/// Progress counters. The first flip starts the watchdog.
void NoteFlip();
void NoteSubmit();
void NoteSubmitDone();
/// A GPU interrupt was raised (the number is Platform::InterruptId).
void NoteInterrupt(u32 irq);

} // namespace Core::Stall
