// SPDX-FileCopyrightText: Copyright 2024 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include <cstdint>
#include <cstring>

#include "common/assert.h"
#include "common/logging/log.h"
#include "core/libraries/error_codes.h"
#include "core/libraries/libs.h"
#include "libc_internal_str.h"

namespace Libraries::LibcInternal {

// The *_s functions follow C11 Annex K (what the PS4 libc implements), the same on every host.
// Before, Linux/macOS ignored the sizes (strcpy instead of strncpy_s: buffer overflows, and a
// "count" that was never applied), and Windows used the MSVC CRT, whose invalid-parameter handler
// ends the whole emulator where the PS4 returns an error. PS4 errno values match these.
static constexpr s32 PS4_EINVAL = 22;
static constexpr s32 PS4_ERANGE = 34;
static constexpr size_t PS4_RSIZE_MAX = SIZE_MAX >> 1;

static size_t BoundedLength(const char* s, size_t max) {
    size_t n = 0;
    while (n < max && s[n] != '\0') {
        n++;
    }
    return n;
}

s32 PS4_SYSV_ABI internal_strcpy_s(char* dest, size_t dest_size, const char* src) {
    if (dest == nullptr || dest_size == 0 || dest_size > PS4_RSIZE_MAX) {
        return PS4_EINVAL;
    }
    if (src == nullptr) {
        dest[0] = '\0';
        return PS4_EINVAL;
    }
    const size_t len = BoundedLength(src, dest_size);
    if (len >= dest_size) {
        dest[0] = '\0';
        return PS4_ERANGE;
    }
    std::memmove(dest, src, len);
    dest[len] = '\0';
    return 0;
}

s32 PS4_SYSV_ABI internal_strcat_s(char* dest, size_t dest_size, const char* src) {
    if (dest == nullptr || dest_size == 0 || dest_size > PS4_RSIZE_MAX) {
        return PS4_EINVAL;
    }
    if (src == nullptr) {
        dest[0] = '\0';
        return PS4_EINVAL;
    }
    const size_t used = BoundedLength(dest, dest_size);
    if (used == dest_size) { // dest was not terminated within its size
        dest[0] = '\0';
        return PS4_EINVAL;
    }
    const size_t len = BoundedLength(src, dest_size - used);
    if (used + len >= dest_size) {
        dest[0] = '\0';
        return PS4_ERANGE;
    }
    std::memmove(dest + used, src, len);
    dest[used + len] = '\0';
    return 0;
}

s32 PS4_SYSV_ABI internal_strcmp(const char* str1, const char* str2) {
    return std::strcmp(str1, str2);
}

s32 PS4_SYSV_ABI internal_strncmp(const char* str1, const char* str2, size_t num) {
    return std::strncmp(str1, str2, num);
}

size_t PS4_SYSV_ABI internal_strlen(const char* str) {
    return std::strlen(str);
}

char* PS4_SYSV_ABI internal_strncpy(char* dest, const char* src, std::size_t count) {
    return std::strncpy(dest, src, count);
}

s32 PS4_SYSV_ABI internal_strncpy_s(char* dest, size_t destsz, const char* src, size_t count) {
    if (dest == nullptr || destsz == 0 || destsz > PS4_RSIZE_MAX) {
        return PS4_EINVAL;
    }
    if (src == nullptr || count > PS4_RSIZE_MAX) {
        dest[0] = '\0';
        return PS4_EINVAL;
    }
    const size_t len = BoundedLength(src, count < destsz ? count : destsz);
    if (len >= destsz) {
        dest[0] = '\0';
        return PS4_ERANGE;
    }
    std::memmove(dest, src, len);
    dest[len] = '\0';
    return 0;
}

char* PS4_SYSV_ABI internal_strcat(char* dest, const char* src) {
    return std::strcat(dest, src);
}

const char* PS4_SYSV_ABI internal_strchr(const char* str, int c) {
    return std::strchr(str, c);
}

void RegisterlibSceLibcInternalStr(Core::Loader::SymbolsResolver* sym) {
    LIB_FUNCTION("5Xa2ACNECdo", "libSceLibcInternal", 1, "libSceLibcInternal", internal_strcpy_s);
    LIB_FUNCTION("K+gcnFFJKVc", "libSceLibcInternal", 1, "libSceLibcInternal", internal_strcat_s);
    LIB_FUNCTION("Ovb2dSJOAuE", "libSceLibcInternal", 1, "libSceLibcInternal", internal_strcmp);
    LIB_FUNCTION("aesyjrHVWy4", "libSceLibcInternal", 1, "libSceLibcInternal", internal_strncmp);
    LIB_FUNCTION("j4ViWNHEgww", "libSceLibcInternal", 1, "libSceLibcInternal", internal_strlen);
    LIB_FUNCTION("6sJWiWSRuqk", "libSceLibcInternal", 1, "libSceLibcInternal", internal_strncpy);
    LIB_FUNCTION("YNzNkJzYqEg", "libSceLibcInternal", 1, "libSceLibcInternal", internal_strncpy_s);
    LIB_FUNCTION("Ls4tzzhimqQ", "libSceLibcInternal", 1, "libSceLibcInternal", internal_strcat);
    LIB_FUNCTION("ob5xAW4ln-0", "libSceLibcInternal", 1, "libSceLibcInternal", internal_strchr);
}

} // namespace Libraries::LibcInternal
