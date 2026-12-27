// SPDX-FileCopyrightText: Copyright 2021 yuzu Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include <exception>
#include <string_view>
#include <utility>

#include "common/arch.h"
#include "common/assert.h"
#include "core/signals.h"
#include "emulator.h"

#if defined(ARCH_X86_64)
#define Crash() __asm__ __volatile__("int $3")
#elif defined(ARCH_ARM64)
#define Crash() __asm__ __volatile__("brk 0")
#else
#error "Missing Crash() implementation for target CPU architecture."
#endif

namespace Common {

static thread_local int recoverable_scopes = 0;

RecoverableScope::RecoverableScope() {
    ++recoverable_scopes;
}

RecoverableScope::~RecoverableScope() {
    --recoverable_scopes;
}

bool RecoverableScope::IsActive() {
    // A second failure while the first one unwinds comes from a destructor and cannot be thrown.
    return recoverable_scopes > 0 && std::uncaught_exceptions() == 0;
}

FatalScope::FatalScope() : outer{std::exchange(recoverable_scopes, 0)} {}

FatalScope::~FatalScope() {
    recoverable_scopes = outer;
}

namespace Detail {

void ThrowRecoverable(const char* file, int line, std::string text) {
    // The report names the file inside the source tree, on one line.
    std::string_view path{file};
    if (const auto src = path.rfind("src"); src != path.npos) {
        path.remove_prefix(src);
    }
    for (char& c : text) {
        if (c == '\n') {
            c = ' ';
        }
    }
    throw RecoverableError(fmt::format("{} ({}:{})", text, path, line));
}

} // namespace Detail

} // namespace Common

void assert_fail_impl() {
    Core::Signals::Instance()->RemoveHandlers();
    Common::Singleton<Core::Emulator>::Instance()->Shutdown();
    Crash();
}

[[noreturn]] void unreachable_impl() {
    assert_fail_impl();
    throw std::runtime_error("Unreachable code");
}

void assert_fail_debug_msg(const char* msg) {
    LOG_CRITICAL(Debug, "Assertion Failed!\n{}", msg);
    assert_fail_impl();
}
