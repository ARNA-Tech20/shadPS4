// SPDX-FileCopyrightText: Copyright 2026 ArnaSX2
// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include <fmt/format.h>

#include "common/logging/log.h"
#include "common/thread.h"
#include "core/stall_report.h"

#ifdef _WIN64
#include <windows.h>
#endif

namespace Core::Stall {

namespace {

constexpr size_t MaxThreads = 512;
constexpr size_t MaxModules = 256;
constexpr size_t NameLen = 32;
constexpr u32 MaxFrames = 16;
constexpr u32 MaxPositions = 4;
constexpr int MaxReports = 8;

struct Slot {
    bool used{};
    const void* owner{};
    char thread_name[NameLen]{};
    // The fields below are written by the owning thread only and read by the watchdog.
    std::atomic<const char*> what{nullptr};
    std::atomic<u64> object{0};
    std::atomic<u64> extra{0};
    std::atomic<s64> since_ms{0};
    std::atomic<DescribeFn> describe{nullptr};
    char object_name[NameLen]{};
    const CallRing* ring{};
#ifdef _WIN64
    HANDLE handle{};
#endif
};

using SymbolList = std::vector<std::pair<u64, std::string>>;

struct ModuleRange {
    char name[40]{};
    u64 base{};
    u64 size{};
    const SymbolList* symbols{}; // sorted by address; never freed
};

struct Sample {
    bool have{};
    bool moved{};
    u64 rip{};
    u64 rsp{};
    u32 num_positions{};
    u64 positions[MaxPositions]{}; // other places a running thread was seen at
    u32 num_guest{};
    u32 num_host{};
    u64 guest[MaxFrames]{};
    u64 host[MaxFrames]{};
};

struct Snapshot {
    bool used{};
    const void* owner{};
    char thread_name[NameLen]{};
    const char* what{};
    u64 object{};
    u64 extra{};
    s64 since_ms{};
    DescribeFn describe{};
    char object_name[NameLen]{};
    Sample sample{};
    bool have_ring{};
    u32 calls_before{};
    u32 calls_after{};
    u64 calls[CallRing::Size]{};
};

std::mutex g_slots_mutex;
std::array<Slot, MaxThreads> g_slots;
// Only the watchdog thread touches the snapshots.
std::array<Snapshot, MaxThreads> g_snapshots;

std::mutex g_modules_mutex; // writers only; readers go by g_num_modules
std::array<ModuleRange, MaxModules> g_modules;
std::atomic<u32> g_num_modules{0};

thread_local Slot* t_slot = nullptr;

std::atomic<u64> g_flips{0};
std::atomic<u64> g_submits{0};
std::atomic<u64> g_submit_dones{0};
std::atomic<bool> g_watchdog_started{false};

// GPU interrupts by Platform::InterruptId: 0..6 release memory, 8 flip, 9 idle, 0x40 end of pipe.
constexpr u32 NumIrqs = 0x41;
std::array<std::atomic<u64>, NumIrqs> g_irqs;

struct IrqCounts {
    u64 release_mem{};
    u64 flip{};
    u64 idle{};
    u64 end_of_pipe{};
};

IrqCounts ReadIrqs() {
    IrqCounts counts;
    for (u32 i = 0; i <= 6; ++i) {
        counts.release_mem += g_irqs[i].load(std::memory_order_relaxed);
    }
    counts.flip = g_irqs[0x08].load(std::memory_order_relaxed);
    counts.idle = g_irqs[0x09].load(std::memory_order_relaxed);
    counts.end_of_pipe = g_irqs[0x40].load(std::memory_order_relaxed);
    return counts;
}

u64 g_exe_base = 0;
u64 g_exe_size = 0;

s64 NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

template <size_t N>
void CopyName(char (&dst)[N], std::string_view src) {
    const size_t len = (std::min)(src.size(), N - 1);
    for (size_t i = 0; i < len; ++i) {
        const unsigned char c = static_cast<unsigned char>(src[i]);
        dst[i] = (c >= 0x20 && c < 0x7f) ? static_cast<char>(c) : '?';
    }
    dst[len] = '\0';
}

/// Copies a name another thread may be changing; the result is always terminated.
template <size_t N>
void SnapshotName(char (&dst)[N], const char (&src)[N]) {
    std::memcpy(dst, src, N);
    dst[N - 1] = '\0';
}

const ModuleRange* FindModule(u64 addr) {
    const u32 count = g_num_modules.load(std::memory_order_acquire);
    for (u32 i = 0; i < count; ++i) {
        const auto& mod = g_modules[i];
        if (addr >= mod.base && addr - mod.base < mod.size) {
            return &mod;
        }
    }
    return nullptr;
}

bool InEmulator(u64 addr) {
    return g_exe_size != 0 && addr >= g_exe_base && addr - g_exe_base < g_exe_size;
}

std::string Describe(u64 addr) {
    if (const auto* mod = FindModule(addr)) {
        std::string text = fmt::format("{}+{:#x}", mod->name, addr - mod->base);
        // The nearest exported function at or below the address. A function that is not exported
        // shows up as a large offset from its neighbour, so the plain offset stays in front.
        if (mod->symbols != nullptr && !mod->symbols->empty()) {
            auto it = std::upper_bound(
                mod->symbols->begin(), mod->symbols->end(), addr,
                [](u64 value, const std::pair<u64, std::string>& sym) { return value < sym.first; });
            if (it != mod->symbols->begin()) {
                --it;
                text += fmt::format(" [{}+{:#x}]", it->second, addr - it->first);
            }
        }
        return text;
    }
    if (InEmulator(addr)) {
        return fmt::format("emulator+{:#x}", addr - g_exe_base);
    }
    return fmt::format("system code ({:#x})", addr);
}

#ifdef _WIN64

// Everything from here to SampleThread runs while another thread is suspended. That thread may be
// holding the heap lock or the log lock, so nothing here may allocate, log or take a lock.

bool Readable(u64 addr, u64 len) {
    // Remember the last region that was checked: nearly every query repeats it.
    static u64 known_begin = 0;
    static u64 known_end = 0;
    if (addr >= known_begin && addr + len <= known_end) {
        return true;
    }
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi)) == 0) {
        return false;
    }
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
        return false;
    }
    const u64 begin = reinterpret_cast<u64>(mbi.BaseAddress);
    const u64 end = begin + mbi.RegionSize;
    if (addr + len > end) {
        return false;
    }
    known_begin = begin;
    known_end = end;
    return true;
}

/// True if the bytes before `addr` are a call instruction, so `addr` can be a return address.
bool AfterCall(u64 addr) {
    if (addr < 0x10000 || !Readable(addr - 7, 7)) {
        return false;
    }
    const u8* p = reinterpret_cast<const u8*>(addr);
    if (p[-5] == 0xE8) {
        return true; // call rel32
    }
    if (p[-2] == 0xFF && ((p[-1] & 0xF8) == 0xD0 || (p[-1] & 0xF8) == 0x10)) {
        return true; // call reg, call [reg]
    }
    if (p[-3] == 0x41 && p[-2] == 0xFF && (p[-1] & 0xF8) == 0xD0) {
        return true; // call r8..r15
    }
    if (p[-6] == 0xFF && (p[-5] == 0x15 || (p[-5] & 0xF8) == 0x90)) {
        return true; // call [rip+disp32], call [reg+disp32]
    }
    if (p[-3] == 0xFF && (p[-2] & 0xF8) == 0x50) {
        return true; // call [reg+disp8]
    }
    return false;
}

bool Seen(const u64* list, u32 count, u64 value) {
    for (u32 i = 0; i < count; ++i) {
        if (list[i] == value) {
            return true;
        }
    }
    return false;
}

void ScanStack(u64 rsp, Sample& out) {
    constexpr u64 MaxScan = 0x6000;
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(reinterpret_cast<LPCVOID>(rsp), &mbi, sizeof(mbi)) == 0) {
        return;
    }
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
        return;
    }
    const u64 region_end = reinterpret_cast<u64>(mbi.BaseAddress) + mbi.RegionSize;
    const u64 end = (std::min)(region_end, rsp + MaxScan);
    for (u64 p = (rsp + 7) & ~7ULL; p + 8 <= end; p += 8) {
        u64 value;
        std::memcpy(&value, reinterpret_cast<const void*>(p), sizeof(value));
        if (FindModule(value) != nullptr) {
            if (out.num_guest < MaxFrames && !Seen(out.guest, out.num_guest, value) &&
                AfterCall(value)) {
                out.guest[out.num_guest++] = value;
            }
        } else if (InEmulator(value)) {
            if (out.num_host < MaxFrames && !Seen(out.host, out.num_host, value) &&
                AfterCall(value)) {
                out.host[out.num_host++] = value;
            }
        }
        if (out.num_guest == MaxFrames && out.num_host == MaxFrames) {
            break;
        }
    }
}

void SampleThread(HANDLE handle, Sample& out) {
    if (handle == nullptr || SuspendThread(handle) == static_cast<DWORD>(-1)) {
        return;
    }
    CONTEXT ctx;
    std::memset(&ctx, 0, sizeof(ctx));
    ctx.ContextFlags = CONTEXT_CONTROL;
    if (GetThreadContext(handle, &ctx)) {
        out.have = true;
        out.rip = ctx.Rip;
        out.rsp = ctx.Rsp;
        ScanStack(ctx.Rsp, out);
    }
    ResumeThread(handle);
}

/// Looks again a moment later: a thread whose position has not changed is blocked, not busy.
/// With `collect`, the callers found on its stack this time are added to the ones already seen,
/// so a thread that keeps running shows which emulator functions it goes through.
void ResampleThread(HANDLE handle, Sample& out, bool collect) {
    if (!out.have || handle == nullptr || SuspendThread(handle) == static_cast<DWORD>(-1)) {
        return;
    }
    CONTEXT ctx;
    std::memset(&ctx, 0, sizeof(ctx));
    ctx.ContextFlags = CONTEXT_CONTROL;
    if (GetThreadContext(handle, &ctx)) {
        if (ctx.Rip != out.rip || ctx.Rsp != out.rsp) {
            out.moved = true;
        }
        if (ctx.Rip != out.rip && out.num_positions < MaxPositions &&
            !Seen(out.positions, out.num_positions, ctx.Rip)) {
            out.positions[out.num_positions++] = ctx.Rip;
        }
        if (collect) {
            ScanStack(ctx.Rsp, out);
        }
    }
    ResumeThread(handle);
}

void FindEmulatorImage() {
    const auto* base = reinterpret_cast<const u8*>(GetModuleHandleW(nullptr));
    if (base == nullptr) {
        return;
    }
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    g_exe_base = reinterpret_cast<u64>(base);
    g_exe_size = nt->OptionalHeader.SizeOfImage;
}

#endif // _WIN64

const char* OwnerName(const void* owner, u32 count) {
    if (owner == nullptr) {
        return nullptr;
    }
    for (u32 i = 0; i < count; ++i) {
        if (g_snapshots[i].used && g_snapshots[i].owner == owner) {
            return g_snapshots[i].thread_name;
        }
    }
    return nullptr;
}

std::string JoinAddresses(const u64* list, u32 count) {
    std::string text;
    for (u32 i = 0; i < count; ++i) {
        if (i != 0) {
            text += ", ";
        }
        text += Describe(list[i]);
    }
    return text;
}

void EmitReport(int number, s64 stalled_seconds, u64 flips, u64 submits, u64 submit_dones,
                const IrqCounts& irqs) {
    // A guest thread can be stopped by the game's own signal handler while it holds this lock, so
    // never wait for it without a limit.
    bool locked = false;
    for (int attempt = 0; attempt < 200 && !locked; ++attempt) {
        locked = g_slots_mutex.try_lock();
        if (!locked) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    if (!locked) {
        LOG_WARNING(Core,
                    "--- Freeze report {}: no new frame for {} s, but the thread list is locked "
                    "by a thread that is not running. ---",
                    number, stalled_seconds);
        return;
    }

    const s64 now_ms = NowMs();
    const auto watch_begin = std::chrono::steady_clock::now();
    u32 count = 0;
    for (auto& slot : g_slots) {
        if (!slot.used) {
            continue;
        }
        auto& snap = g_snapshots[count++];
        snap = Snapshot{};
        snap.used = true;
        snap.owner = slot.owner;
        SnapshotName(snap.thread_name, slot.thread_name);
        snap.what = slot.what.load(std::memory_order_acquire);
        snap.object = slot.object.load(std::memory_order_relaxed);
        snap.extra = slot.extra.load(std::memory_order_relaxed);
        snap.since_ms = slot.since_ms.load(std::memory_order_relaxed);
        snap.describe = slot.describe.load(std::memory_order_relaxed);
        SnapshotName(snap.object_name, slot.object_name);
        if (slot.ring != nullptr) {
            snap.have_ring = true;
            snap.calls_before = slot.ring->next;
        }
#ifdef _WIN64
        SampleThread(slot.handle, snap.sample);
#endif
    }
#ifdef _WIN64
    // A few more looks, a moment apart. Threads with a recorded wait are only checked for
    // movement; the others also have their callers collected.
    for (int round = 0; round < 6; ++round) {
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
        u32 index = 0;
        for (auto& slot : g_slots) {
            if (!slot.used) {
                continue;
            }
            if (index >= count) {
                break;
            }
            auto& snap = g_snapshots[index++];
            ResampleThread(slot.handle, snap.sample, snap.what == nullptr);
        }
    }
#else
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
#endif
    // How many system calls each thread made while it was being watched, and the latest ones.
    {
        u32 index = 0;
        for (auto& slot : g_slots) {
            if (!slot.used) {
                continue;
            }
            if (index >= count) {
                break;
            }
            auto& snap = g_snapshots[index++];
            if (snap.have_ring && slot.ring != nullptr) {
                snap.calls_after = slot.ring->next;
                std::memcpy(snap.calls, slot.ring->calls, sizeof(snap.calls));
            } else {
                snap.have_ring = false;
            }
        }
    }
    const double watched_seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - watch_begin).count();
    g_slots_mutex.unlock();

    LOG_WARNING(Core,
                "--- Freeze report {}: no new frame for {} s (frames shown so far: {}; since the "
                "last frame the game sent {} command buffers and ended {} frames; GPU interrupts "
                "since then: {} end of pipe, {} flip, {} idle, {} release memory) ---",
                number, stalled_seconds, flips, submits, submit_dones, irqs.end_of_pipe,
                irqs.flip, irqs.idle, irqs.release_mem);
    for (u32 i = 0; i < count; ++i) {
        const auto& snap = g_snapshots[i];
        const char* name = snap.thread_name[0] != '\0' ? snap.thread_name : "(no name)";
        std::string line;
        if (snap.what != nullptr) {
            const double seconds = static_cast<double>(now_ms - snap.since_ms) / 1000.0;
            line = fmt::format("'{}': waiting {:.1f} s in {}", name, seconds, snap.what);
            if (snap.object_name[0] != '\0') {
                line += fmt::format(" '{}'", snap.object_name);
            }
            if (snap.object > 0xFFFFFFFFULL) {
                line += fmt::format(" ({:#x})", snap.object);
            } else if (snap.object != 0) {
                line += fmt::format(" ({})", snap.object);
            }
            if (const char* holder = OwnerName(reinterpret_cast<const void*>(snap.extra), count)) {
                line += fmt::format(", see thread '{}'", holder);
            } else if (snap.extra != 0) {
                line += fmt::format(" [{:#x}]", snap.extra);
            }
            if (snap.describe != nullptr) {
                char note[200];
                note[0] = '\0';
                snap.describe(snap.object, note, sizeof(note));
                note[sizeof(note) - 1] = '\0';
                if (note[0] != '\0') {
                    line += "; ";
                    line += note;
                }
            }
        } else if (snap.sample.have) {
            line = fmt::format("'{}': {} at {}", name,
                               snap.sample.moved ? "running" : "not moving, no wait recorded,",
                               Describe(snap.sample.rip));
            if (snap.sample.num_positions != 0) {
                line += "; also seen at ";
                line += JoinAddresses(snap.sample.positions, snap.sample.num_positions);
            }
        } else {
            line = fmt::format("'{}': no wait recorded", name);
        }
        LOG_WARNING(Core, "{}", line);
        if (snap.sample.num_guest != 0) {
            LOG_WARNING(Core, "    called from: {}",
                        JoinAddresses(snap.sample.guest, snap.sample.num_guest));
        }
        if (snap.sample.num_host != 0) {
            LOG_WARNING(Core, "    emulator: {}",
                        JoinAddresses(snap.sample.host, snap.sample.num_host));
        }
        if (snap.have_ring && snap.calls_after != 0) {
            // Newest first; a run of the same call is written once with its length.
            std::string calls;
            u32 listed = 0;
            const u32 available = (std::min)(snap.calls_after, CallRing::Size);
            for (u32 back = 1; back <= available && listed < 16;) {
                const u64 call = snap.calls[(snap.calls_after - back) % CallRing::Size];
                u32 run = 1;
                while (back + run <= available &&
                       snap.calls[(snap.calls_after - back - run) % CallRing::Size] == call) {
                    ++run;
                }
                if (listed++ != 0) {
                    calls += ", ";
                }
                calls += InEmulator(call) ? fmt::format("+{:#x}", call - g_exe_base)
                                          : fmt::format("{:#x}", call);
                if (run > 1) {
                    calls += fmt::format(" x{}", run);
                }
                back += run;
            }
            const double rate = watched_seconds > 0.0
                                    ? (snap.calls_after - snap.calls_before) / watched_seconds
                                    : 0.0;
            LOG_WARNING(Core, "    system calls: {:.0f} per second now, {} in total; latest first: {}",
                        rate, snap.calls_after, calls);
        }
    }
    LOG_WARNING(Core, "--- End of freeze report {} ---", number);
}

void WatchdogMain() {
    Common::SetCurrentThreadName("shadPS4:FreezeWatch");
#ifdef _WIN64
    FindEmulatorImage();
#endif
    using namespace std::chrono;
    u64 last_flips = g_flips.load();
    u64 submits_then = g_submits.load();
    u64 dones_then = g_submit_dones.load();
    IrqCounts irqs_then = ReadIrqs();
    auto last_progress = steady_clock::now();
    int stage = 0;
    int total = 0;
    for (;;) {
        std::this_thread::sleep_for(seconds(1));
        const u64 flips = g_flips.load();
        const auto now = steady_clock::now();
        if (flips != last_flips) {
            last_flips = flips;
            last_progress = now;
            submits_then = g_submits.load();
            dones_then = g_submit_dones.load();
            irqs_then = ReadIrqs();
            stage = 0;
            continue;
        }
        // One report soon after frames stop and a second one later, to show what changed.
        const s64 due = stage == 0 ? 8 : stage == 1 ? 30 : -1;
        const s64 stalled = duration_cast<seconds>(now - last_progress).count();
        if (due < 0 || stalled < due || total >= MaxReports) {
            continue;
        }
        ++stage;
        ++total;
        IrqCounts irqs = ReadIrqs();
        irqs.release_mem -= irqs_then.release_mem;
        irqs.flip -= irqs_then.flip;
        irqs.idle -= irqs_then.idle;
        irqs.end_of_pipe -= irqs_then.end_of_pipe;
        EmitReport(total, stalled, flips, g_submits.load() - submits_then,
                   g_submit_dones.load() - dones_then, irqs);
    }
}

} // namespace

WaitScope::WaitScope(const char* what, u64 object, u64 extra, std::string_view name,
                     DescribeFn describe) noexcept {
    Slot* s = t_slot;
    slot = s;
    if (s == nullptr) {
        return;
    }
    prev_what = s->what.load(std::memory_order_relaxed);
    prev_object = s->object.load(std::memory_order_relaxed);
    prev_extra = s->extra.load(std::memory_order_relaxed);
    prev_since_ms = s->since_ms.load(std::memory_order_relaxed);
    prev_describe = s->describe.load(std::memory_order_relaxed);
    std::memcpy(prev_name, s->object_name, sizeof(prev_name));

    s->what.store(nullptr, std::memory_order_release);
    CopyName(s->object_name, name);
    s->object.store(object, std::memory_order_relaxed);
    s->extra.store(extra, std::memory_order_relaxed);
    s->since_ms.store(NowMs(), std::memory_order_relaxed);
    s->describe.store(describe, std::memory_order_relaxed);
    s->what.store(what, std::memory_order_release);
}

WaitScope::~WaitScope() {
    Slot* s = static_cast<Slot*>(slot);
    // The thread may have left the report (it is exiting) while this wait was open.
    if (s == nullptr || s != t_slot) {
        return;
    }
    s->what.store(nullptr, std::memory_order_release);
    std::memcpy(s->object_name, prev_name, sizeof(prev_name));
    s->object.store(prev_object, std::memory_order_relaxed);
    s->extra.store(prev_extra, std::memory_order_relaxed);
    s->since_ms.store(prev_since_ms, std::memory_order_relaxed);
    s->describe.store(prev_describe, std::memory_order_relaxed);
    s->what.store(prev_what, std::memory_order_release);
}

void RegisterCurrentThread(const void* owner, std::string_view name) {
    if (t_slot != nullptr) {
        return;
    }
    std::scoped_lock lock{g_slots_mutex};
    for (auto& slot : g_slots) {
        if (slot.used) {
            continue;
        }
        slot.owner = owner;
        CopyName(slot.thread_name, name);
        slot.object_name[0] = '\0';
        slot.object.store(0, std::memory_order_relaxed);
        slot.extra.store(0, std::memory_order_relaxed);
        slot.since_ms.store(0, std::memory_order_relaxed);
        slot.describe.store(nullptr, std::memory_order_relaxed);
        slot.what.store(nullptr, std::memory_order_release);
        slot.ring = &t_call_ring;
#ifdef _WIN64
        slot.handle = nullptr;
        if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(),
                             &slot.handle,
                             THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT |
                                 THREAD_QUERY_INFORMATION,
                             FALSE, 0)) {
            slot.handle = nullptr;
        }
#endif
        slot.used = true;
        t_slot = &slot;
        return;
    }
}

void UnregisterCurrentThread() {
    Slot* s = t_slot;
    if (s == nullptr) {
        return;
    }
    std::scoped_lock lock{g_slots_mutex};
    t_slot = nullptr;
    s->what.store(nullptr, std::memory_order_release);
#ifdef _WIN64
    if (s->handle != nullptr) {
        CloseHandle(s->handle);
        s->handle = nullptr;
    }
#endif
    s->owner = nullptr;
    s->ring = nullptr;
    s->used = false;
}

void SetThreadName(const void* owner, std::string_view name) {
    if (owner == nullptr) {
        return;
    }
    std::scoped_lock lock{g_slots_mutex};
    for (auto& slot : g_slots) {
        if (slot.used && slot.owner == owner) {
            CopyName(slot.thread_name, name);
            return;
        }
    }
}

void NoteModule(std::string_view name, u64 base, u64 size, SymbolList symbols) {
    if (base == 0 || size == 0) {
        return;
    }
    const SymbolList* sorted = nullptr;
    if (!symbols.empty()) {
        std::sort(symbols.begin(), symbols.end());
        sorted = new SymbolList(std::move(symbols)); // kept for the life of the process
    }
    std::scoped_lock lock{g_modules_mutex};
    const u32 index = g_num_modules.load(std::memory_order_relaxed);
    if (index >= MaxModules) {
        return;
    }
    auto& mod = g_modules[index];
    CopyName(mod.name, name);
    mod.base = base;
    mod.size = size;
    mod.symbols = sorted;
    g_num_modules.store(index + 1, std::memory_order_release);
}

void NoteFlip() {
    g_flips.fetch_add(1, std::memory_order_relaxed);
    if (!g_watchdog_started.load(std::memory_order_relaxed)) {
        bool expected = false;
        if (g_watchdog_started.compare_exchange_strong(expected, true)) {
            std::thread{WatchdogMain}.detach();
        }
    }
}

void NoteSubmit() {
    g_submits.fetch_add(1, std::memory_order_relaxed);
}

void NoteSubmitDone() {
    g_submit_dones.fetch_add(1, std::memory_order_relaxed);
}

void NoteInterrupt(u32 irq) {
    if (irq < NumIrqs) {
        g_irqs[irq].fetch_add(1, std::memory_order_relaxed);
    }
}

} // namespace Core::Stall
