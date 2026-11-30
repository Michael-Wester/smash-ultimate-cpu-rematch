// SPDX-License-Identifier: AGPL-3.0-or-later
// CPU Rematch, experimental build, 2026-10-31.
// Match restart and instruction signatures derived from HewDraw Remix.
// See ../CREDITS.md for upstream sources and license information.
#include <stdint.h>
#include <stddef.h>
#include "gate.hpp"

extern "C" void* getRegionAddress(uint8_t);
extern "C" void A64HookFunction(void*, void*, void**);
extern "C" int lookup(uintptr_t*, const char*)
    asm("_ZN2nn2ro12LookupSymbolEPmPKc");

namespace {
using U8 = uint8_t;
using U32 = uint32_t;
using U64 = uint64_t;
using Addr = uintptr_t;
using Frame = void (*)(U64);
using PauseEvent = bool (*)(U64, const void*, U64);
using Mode = void (*)(U32*, U32*);
using Count = int (*)(void*);
using Entry = int (*)(void*, int);
using Info = void* (*)(void*, int);
using Flag = bool (*)(void*);
using Ready = bool (*)();

struct NpadState {
    U64 sample, buttons;
    int32_t lx, ly, rx, ry;
    U32 attributes, padding;
};
static_assert(sizeof(NpadState) == 40, "HID ABI");
using NpadRead = void (*)(NpadState*, const U32*);
using NpadStyle = U32 (*)(const U32*);

static Frame original_frame;
static PauseEvent original_pause_event;
static Addr last_retry_state;
static Mode get_mode;
static Count entry_count;
static Entry entry_id;
static Info fighter_info;
static Flag is_cpu, is_results;
static Ready ready_go;
static NpadRead full_key, joy_dual, handheld;
static NpadStyle controller_style;
static void** manager_slot;
static Addr state_root, text_start, ro_start, data_start, main_image_end;
static RematchGate gate;

template<class T> bool resolve(T& out, const char* name) {
    Addr addr = 0;
    if (lookup(&addr, name) != 0 || !addr) return false;
    out = reinterpret_cast<T>(addr);
    return true;
}

static bool equal(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

#include "quit_trace.hpp"
static QuitTrace quit_trace;
#include "diagnostics.hpp"
#include "memory.hpp"

// Match only aligned instructions, require exactly one occurrence.
template<size_t N> static Addr unique(const U32 (&pattern)[N]) {
    Addr found = 0;
    for (Addr at = text_start; at + sizeof(pattern) <= ro_start; at += 4) {
        bool same = true;
        for (size_t i = 0; i < N; ++i)
            if (reinterpret_cast<const U32*>(at)[i] != pattern[i]) { same = false; break; }
        if (same) { if (found) return 0; found = at; }
    }
    return found;
}

static const U32 FRAME_PATTERN[] = {
    0xd101c3ff, 0xf9000bfb, 0xa90267fa, 0xa9035ff8, 0xa90457f6,
    0xa9054ff4, 0xa9067bfd, 0x910183fd, 0xf940900b
};
static const U32 STATE_PATTERN[] = {
    0xf81d0ff5, 0xa9014ff4, 0xa9027bfd, 0x910083fd,
    0xb9401408, 0xaa0103f4, 0xaa0003f3, 0x7100051f
};
static const U32 MODE_PATTERN[] = {0xf85103a8, 0xf9400108, 0xb89483a2, 0x8b140100};
// Verified against the owner's 13.0.3 executable. This is the native pause-event
// dispatcher, not an input shortcut or a generic scene transition hook.
static constexpr Addr PAUSE_EVENT_OFFSET = 0x14d7ef0;
static const U32 PAUSE_EVENT_PATTERN[] = {
    0xa9bd57f6, 0xa9014ff4, 0xa9027bfd, 0x910083fd,
    0xf9400028, 0xf9400908, 0xaa0003f3, 0xaa0103e0,
    0xd63f0100, 0xd28d46a8, 0xf2aa0f28, 0xf2c00308
};

// Battle-sequencer layout read from the decompressed 13.0.3 main executable
// (build ID 730C2141EEBF9885E4857E7E50EAE441D46925DF). Offsets are module-relative.
// See docs/COUNTDOWN_DIAGNOSTICS.md for the disassembly these values come from.
constexpr Addr SEQUENCER_VTABLE = 0x506c088;     // regular-battle sequencer class
constexpr Addr SEQUENCER_RESULT_RETRY = 0x14d7770; // vtable[5]: result-screen retry
constexpr Addr SEQUENCER_EVENT = 0x14d7ef0;       // vtable[18]: sequencer event handler
constexpr Addr SEQUENCER_EVENT_COMPARE = 0x14d7f00;
constexpr U64 RETRY_EVENT_ID = 0x1850796a35ull;   // event the game itself uses to retry
constexpr Addr COMMAND_COUNT = 0x120;             // pending sequencer commands
constexpr Addr STATE_QUEUE_COUNT = 0xe8;          // queued next states
constexpr Addr CURRENT_STATE = 0x128;             // hash40 of the active state
constexpr int MAX_FIGHTERS = 8;
// ldr x8,[x1]; ldr x8,[x8,#0x10]; mov x19,x0; mov x0,x1; blr x8;
// mov/movk/movk x8,#RETRY_EVENT_ID; cmp x0,x8; b.eq retry-branch
static const U32 EVENT_COMPARE_PATTERN[] = {
    0xf9400028, 0xf9400908, 0xaa0003f3, 0xaa0103e0, 0xd63f0100,
    0xd28d46a8, 0xf2aa0f28, 0xf2c00308, 0xeb08001f, 0x54000360
};

// Minimal event object for the sequencer's event handler. The handler only
// calls vtable slot 2 to read the event's type hash.
static U64 retry_event_type(const void*) { return RETRY_EVENT_ID; }
static U64 unused_event_slot(const void*) { return 0; }
using EventSlot = U64 (*)(const void*);
static const EventSlot RETRY_EVENT_VTABLE[3] = {unused_event_slot, unused_event_slot, retry_event_type};
static const void* const RETRY_EVENT[1] = {RETRY_EVENT_VTABLE};

static Addr decode_state_root(Addr at) {
    U32 adrp = *reinterpret_cast<const U32*>(at);
    U32 ldr = *reinterpret_cast<const U32*>(at + 4);
    if ((adrp & 0x9f000000u) != 0x90000000u || (ldr & 0xffc00000u) != 0xf9400000u)
        return 0;
    if ((adrp & 31) != ((ldr >> 5) & 31)) return 0;
    int64_t imm = int64_t(((adrp >> 5) & 0x7ffffu) << 2 | ((adrp >> 29) & 3u));
    if (imm & 0x100000) imm -= 0x200000;
    return (at & ~Addr(0xfff)) + imm * 4096 + ((ldr >> 10) & 0xfffu) * 8;
}

static Addr decode_call(Addr at) {
    U32 op = *reinterpret_cast<const U32*>(at);
    if ((op & 0xfc000000u) != 0x94000000u) return 0;
    int64_t imm = op & 0x03ffffffu;
    if (imm & 0x02000000) imm -= 0x04000000;
    Addr target = at + imm * 4;
    return target >= text_start && target < ro_start ? target : 0;
}

static void observe_quit_inputs() {
    if (!quit_trace.watching) return;
    // An extra HID snapshot only: preserve the existing eligibility/chord path.
    // Observe before game helpers so a helper stall on the Quit frame is visible.
    quit_trace.phase("input.poll.enter");
    for (U32 slot = 0; slot < 9; ++slot) {
        const U32 id = slot == 8 ? 0x20 : slot;
        const U32 style = controller_style(&id);
        NpadRead read = style & 1 ? full_key : style & 4 ? joy_dual : style & 2 ? handheld : nullptr;
        if (!read) continue;
        NpadState state = {};
        read(&state, &id);
        quit_trace.observe(slot, state.buttons, state.attributes & 1);
    }
    quit_trace.phase("input.poll.return");
}

static bool chord_down() {
    constexpr U64 chord = (1ull << 6) | (1ull << 7) | (1ull << 3); // L + R + Y
    static U32 last_style = ~0u;
    static U64 last_buttons = ~0ull;
    for (U32 i = 0; i < 9; ++i) {
        const U32 id = i == 8 ? 0x20 : i;
        const U32 style = controller_style(&id);
        if (i == 0 && style != last_style) { log_value("Player 1 controller style", style); last_style = style; }
        NpadRead read = style & 1 ? full_key : style & 4 ? joy_dual : style & 2 ? handheld : nullptr;
        if (!read) continue;
        NpadState state = {};
        read(&state, &id);
        const U64 tracked = state.buttons & (chord | (1ull << 2));
        if (i == 0 && tracked != last_buttons) {
            log_value("Player 1 buttons (L=40,R=80,Y=8,X=4)", tracked);
            log_value("Player 1 connection attributes", state.attributes);
            last_buttons = tracked;
        }
        if ((state.attributes & 1) && (state.buttons & chord) == chord) return true;
    }
    return false;
}

static bool eligible_match() {
    static U64 previous = ~0ull;
    auto status = [](U64 code) {
        if (code != previous) { log_value("Eligibility status", code); previous = code; }
    };
    // Give each output its own aligned 8-byte allocation. Reverse-engineered
    // native callers use an 8-byte submode slot. A 4-byte submode allocation
    // in v03 was directly before main_mode in the AArch64 stack layout.
    alignas(8) U32 main_output[2] = {};
    alignas(8) U32 sub_output[2] = {};
    quit_trace.phase("mode.enter");
    get_mode(main_output, sub_output);
    quit_trace.phase("mode.return");
    const U32 main_mode = main_output[0];
    const U64 sub_mode = U64(sub_output[0]) | U64(sub_output[1]) << 32;
    quit_trace.main_mode = main_mode;
    quit_trace.sub_mode = sub_mode;
    quit_trace.fighter_count = ~0ull;
    quit_trace.results = ~0ull;
    static U32 previous_main = ~0u;
    static U64 previous_sub = ~0ull;
    if (main_mode != previous_main || sub_mode != previous_sub) {
        log_value("Main mode output", main_mode);
        log_value("Submode output (64-bit)", sub_mode);
        previous_main = main_mode; previous_sub = sub_mode;
    }
    // HDR's documented mode ID: 1 = regular local Smash.
    if (main_mode != 1) { status(0x10000ull | main_mode); return false; }
    quit_trace.phase("manager.slot.enter");
    void* manager = *manager_slot;
    quit_trace.phase("manager.slot.return");
    if (!manager) { status(2); return false; }
    quit_trace.phase("fighter.results.enter");
    const bool results = is_results(manager);
    quit_trace.results = results;
    quit_trace.phase("fighter.results.return");
    if (results) { status(3); return false; }
    quit_trace.phase("fighter.count.enter");
    const int count = entry_count(manager);
    quit_trace.fighter_count = U32(count);
    quit_trace.phase("fighter.count.return");
    // Regular local Smash supports 2 to 8 fighters.
    if (count < 2 || count > MAX_FIGHTERS) { status(0x20000ull | U32(count)); return false; }
    unsigned cpus = 0;
    for (int i = 0; i < count; ++i) {
        quit_trace.phase("fighter.entry.enter");
        const int id = entry_id(manager, i);
        quit_trace.phase("fighter.entry.return");
        if (id < 0) { status(4); return false; }
        quit_trace.phase("fighter.info.enter");
        void* info = fighter_info(manager, id);
        quit_trace.phase("fighter.info.return");
        if (!info) { status(5); return false; }
        quit_trace.phase("fighter.cpu.enter");
        cpus += is_cpu(info) ? 1 : 0;
        quit_trace.phase("fighter.cpu.return");
    }
    // Any local match with at least one human is supported. Retain the
    // participant validation above and reject a CPU-only match.
    const bool human = cpus < unsigned(count);
    status(human ? 0 : 0x30000ull | cpus);
    return human;
}

static bool inspect_retry(Addr& out_state, Addr& out_target) {
    // Same three-level pointer walk and vtable slot used by HDR's match reset.
    Addr p = state_root;
    for (int i = 0; i < 3; ++i) {
        if (!p || (p & 7) || !mapped(p, sizeof(Addr))) {
            log_value("Invalid retry-chain read", p);
            return false;
        }
        p = *reinterpret_cast<const Addr*>(p);
    }
    if (!p || (p & 7) || !mapped(p, sizeof(Addr))) return false;
    log_value("Retry state", p);
    const Addr vtable = *reinterpret_cast<const Addr*>(p);
    log_value("Retry vtable", vtable);
    // Relocated C++ vtables can be in module .data as well as .rodata.
    // Bound them to the main image, still require readable memory, and require
    // the retry function itself to be executable code in the main text region.
    if ((vtable & 7) || vtable < ro_start || main_image_end < 6 * sizeof(Addr) ||
        vtable > main_image_end - 6 * sizeof(Addr) ||
        !mapped(vtable, 6 * sizeof(Addr))) return false;
    const Addr retry = reinterpret_cast<const Addr*>(vtable)[5];
    log_value("Retry target", retry);
    if ((retry & 3) || retry < text_start || retry >= ro_start || !mapped(retry, 4, 4)) return false;
    out_state = p;
    out_target = retry;
    return true;
}

// Returns the sequencer's event handler only when the retry state is exactly the
// 13.0.3 regular-battle sequencer and its retry-event branch is unchanged.
static Addr native_retry_handler(Addr state, Addr retry) {
    const Addr vtable = *reinterpret_cast<const Addr*>(state);
    if (vtable != text_start + SEQUENCER_VTABLE || retry != text_start + SEQUENCER_RESULT_RETRY)
        return 0;
    if (main_image_end < 19 * sizeof(Addr) || vtable > main_image_end - 19 * sizeof(Addr) ||
        !mapped(vtable, 19 * sizeof(Addr)))
        return 0;
    const Addr handler = reinterpret_cast<const Addr*>(vtable)[18];
    if (handler != text_start + SEQUENCER_EVENT) return 0;
    const Addr compare = text_start + SEQUENCER_EVENT_COMPARE;
    if (!mapped(compare, sizeof(EVENT_COMPARE_PATTERN), 5)) return 0;
    // Our entry detour may replace the first two words of this compare region.
    // Those words were checked in PAUSE_EVENT_PATTERN before installing it.
    const size_t first_word = original_pause_event ? 2 : 0;
    for (size_t i = first_word; i < sizeof(EVENT_COMPARE_PATTERN) / sizeof(U32); ++i)
        if (reinterpret_cast<const U32*>(compare)[i] != EVENT_COMPARE_PATTERN[i]) return 0;
    // Command and state-queue counters are written below; require read/write.
    if (!mapped(state, CURRENT_STATE + sizeof(U64), 3)) return 0;
    return handler;
}

static U64 sequencer_field(Addr state, Addr offset) {
    return *reinterpret_cast<const volatile U64*>(state + offset);
}

// Quiet, read-only walk for trace snapshots: no log output and no game calls.
// Called only when a bounded Quit-trace snapshot is emitted.
static void refresh_sequencer_trace() {
    quit_trace.sequencer_state = ~0ull;
    quit_trace.commands = ~0ull;
    quit_trace.queued = ~0ull;
    Addr p = state_root;
    for (int i = 0; i < 3; ++i) {
        if (!p || (p & 7) || !mapped(p, sizeof(Addr))) return;
        p = *reinterpret_cast<const Addr*>(p);
    }
    if (!p || (p & 7) || !mapped(p, CURRENT_STATE + sizeof(U64))) return;
    if (*reinterpret_cast<const Addr*>(p) != text_start + SEQUENCER_VTABLE) return;
    quit_trace.sequencer_state = sequencer_field(p, CURRENT_STATE);
    quit_trace.commands = sequencer_field(p, COMMAND_COUNT);
    quit_trace.queued = sequencer_field(p, STATE_QUEUE_COUNT);
}

static bool request_restart() {
    Addr state = 0, retry = 0;
    if (!inspect_retry(state, retry)) return false;
    const Addr handler = native_retry_handler(state, retry);
    quit_trace.restart_enter();
    if (!handler) {
        // Unexpected layout: keep the previous behavior rather than refusing.
        log("Restart requested (legacy result-screen retry; sequencer layout not recognized).");
        reinterpret_cast<void (*)(const void*)>(retry)(reinterpret_cast<const void*>(state));
        last_retry_state = state;
        quit_trace.phase("retry.return");
        return true;
    }
    log("Restart requested: native retry event.");
    log_value("Sequencer state before retry", sequencer_field(state, CURRENT_STATE));
    const U64 commands = sequencer_field(state, COMMAND_COUNT);
    const U64 queued = sequencer_field(state, STATE_QUEUE_COUNT);
    if (commands || queued) {
        // The game's own retry (vtable[5]) begins with the same clear; doing it
        // here lets a rematch requested during GAME! replace the ending sequence.
        // Both containers hold trivially destructible values, so an empty size
        // with the existing blocks is a valid std::deque state.
        log_value("Discarded pending sequencer commands", commands);
        log_value("Discarded queued sequencer states", queued);
        *reinterpret_cast<volatile U64*>(state + COMMAND_COUNT) = 0;
        *reinterpret_cast<volatile U64*>(state + STATE_QUEUE_COUNT) = 0;
    }
    // Queues OperatorHUDDone, RetryPreparations, WaitForSyncWhenBeginning,
    // SetupCamera, AppearanceProduction and Melee, as Smash does for its own retry.
    using Handler = bool (*)(const void*, const void*);
    const bool handled = reinterpret_cast<Handler>(handler)(
        reinterpret_cast<const void*>(state), RETRY_EVENT);
    quit_trace.phase("retry.return");
    if (!handled) log("Native retry event was not handled.");
    if (handled) last_retry_state = state;
    return handled;
}

static bool discard_retry_tail(Addr scene) {
    // The final five native retry states. Pause -> Quit appends its exit
    // states without removing an unconsumed retry tail, so it can re-enter Melee
    // before reaching exit cleanup. Only discard an exact, nonempty suffix.
    static constexpr Addr globals[] = {0x52c3730, 0x52c36d8, 0x52c3378, 0x52c36e8, 0x52c3380};
    if ((scene & 7) || !mapped(scene, 0xf0, 3)) return false;
    const auto fields = reinterpret_cast<const Addr*>(scene);
    const Addr first = fields[0xc0 / 8], begin = fields[0xc8 / 8];
    const Addr end = fields[0xd0 / 8], cap = fields[0xd8 / 8];
    const Addr head = fields[0xe0 / 8], count = fields[0xe8 / 8];
    if (!count || count > 5 || (first & 7) || (begin & 7) || (end & 7) || (cap & 7) ||
        !first || begin < first || end <= begin || cap < end || (end - begin) / 8 > 8 ||
        head >= (end - begin) / 8 * 512 || count > (end - begin) / 8 * 512 - head)
        return false;
    if (cap - first > 4096 || !mapped(first, cap - first, 3)) return false;
    for (Addr i = 0; i < count; ++i) {
        const Addr map_slot = begin + ((head + i) / 512) * 8;
        if (!mapped(map_slot, sizeof(Addr))) return false;
        const Addr block = *reinterpret_cast<const Addr*>(map_slot);
        const Addr offset = ((head + i) % 512) * 8;
        if (!block || (block & 7) || block > ~Addr(0) - offset || !mapped(block + offset, 8, 3)) return false;
        const Addr global = text_start + globals[5 - count + i];
        if (!mapped(global, 8)) return false;
        const U64 expected = *reinterpret_cast<const U64*>(global);
        const U64 actual = *reinterpret_cast<const U64*>(block + offset);
        if (!expected || actual != expected) {
            log_value("Quit unexpected pending state", actual);
            log_value("Quit expected retry-tail state", expected);
            return false;
        }
    }
    // Elements are trivial Hash40 values. Retain the allocated map, blocks and
    // head; the native deque's append path handles any required capacity growth.
    *reinterpret_cast<Addr*>(scene + 0xe8) = 0;
    log_value("Quit discarded pending retry states", count);
    return true;
}

static bool pause_event_hook(U64 scene, const void* event, U64 argument) {
    const Addr at = reinterpret_cast<Addr>(event);
    // Native pause events use this 16-byte object and a getter for its second
    // word. Validate the class as well as the Quit event ID before reading it.
    const bool known_event = at && !(at & 7) && mapped(at, 16) &&
        *reinterpret_cast<const Addr*>(at) == text_start + 0x506a6e8;
    const U64 event_id = known_event ? *reinterpret_cast<const U64*>(at + 8) : 0;
    const bool quit = known_event && event_id == 0x17b9f91978ull;
    if (last_retry_state && known_event) {
        log_value("Native pause event", event_id);
        log_value("Pause event scene", scene);
        log_value("Last mod retry scene", last_retry_state);
        if (!(scene & 7) && mapped(scene, 0x130)) {
            log_value("Pause pending state count", *reinterpret_cast<const U64*>(scene + 0xe8));
            log_value("Pause active state", *reinterpret_cast<const U64*>(scene + 0x128));
        }
    }
    if (quit && last_retry_state == scene && eligible_match()) {
        Addr state = 0, target = 0;
        if (inspect_retry(state, target) && state == scene) discard_retry_tail(state);
    }
    const bool handled = original_pause_event(scene, event, argument);
    if (quit && handled && last_retry_state == scene) last_retry_state = 0;
    return handled;
}

static void frame_hook(U64 scene) {
    quit_trace.begin_frame();
    quit_trace.scene = scene;
    observe_quit_inputs();
    static bool entered = false;
    if (!entered) { log("Frame hook entered."); entered = true; }
    quit_trace.phase("eligibility.enter");
    const bool eligible = eligible_match();
    if (quit_trace.main_mode != 1 || quit_trace.results == 1) last_retry_state = 0;
    quit_trace.phase("eligibility.return");
    quit_trace.phase("chord.enter");
    const bool chord = eligible && chord_down();
    quit_trace.phase("chord.return");
    quit_trace.phase("ready.enter");
    const bool ready = eligible && ready_go();
    quit_trace.ready = ready;
    quit_trace.phase("ready.return");
    static U64 checked_scene = 0;
    if (eligible && ready && checked_scene != scene) {
        Addr state = 0, target = 0;
        log("Read-only retry preflight:");
        log(inspect_retry(state, target) ? "Retry preflight passed; no restart requested." :
            "Retry preflight failed; inspect pointer records above.");
        checked_scene = scene;
    }
    static int previous_ready = -1;
    if (eligible && int(ready) != previous_ready) { log_value("Ready flag", ready); previous_ready = int(ready); }
    static bool previous_chord = false;
    if (chord && !previous_chord) { log("Full L+R+Y chord detected."); log_value("Gate cooldown", gate.cooldown); }
    previous_chord = chord;
    if (gate.step(scene, eligible, ready, chord)) {
        if (!request_restart()) log("Restart skipped: runtime state validation failed.");
    }
    // Keep the normal game update on every hook invocation, including the frame
    // that requests a retry. The reset is serviced by the game's state machine.
    quit_trace.phase("original.enter");
    original_frame(scene);
    quit_trace.phase("original.return");
    quit_trace.original_return();
}

static bool symbols() {
    return
        required(manager_slot, "_ZN3lib9SingletonIN3app14FighterManagerEE9instance_E") &&
        required(entry_count, "_ZN3app8lua_bind32FighterManager__entry_count_implEPNS_14FighterManagerE") &&
        required(entry_id, "_ZN3app8lua_bind33FighterManager__get_entry_id_implEPNS_14FighterManagerEi") &&
        required(fighter_info, "_ZN3app8lua_bind44FighterManager__get_fighter_information_implEPNS_14FighterManagerENS_14FighterEntryIDE") &&
        required(is_cpu, "_ZN3app8lua_bind41FighterInformation__is_operation_cpu_implEPNS_18FighterInformationE") &&
        required(is_results, "_ZN3app8lua_bind35FighterManager__is_result_mode_implEPNS_14FighterManagerE") &&
        required(ready_go, "_ZN3app14sv_information11is_ready_goEv") &&
        required(controller_style, "_ZN2nn3hid15GetNpadStyleSetERKj") &&
        required(full_key, "_ZN2nn3hid12GetNpadStateEPNS0_16NpadFullKeyStateERKj") &&
        required(joy_dual, "_ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyDualStateERKj") &&
        required(handheld, "_ZN2nn3hid12GetNpadStateEPNS0_17NpadHandheldStateERKj");
}
}

extern "C" __attribute__((visibility("default"))) void plugin_main() asm("main");
extern "C" void plugin_main() {
    log("CPU Rematch 0.6.0-preview5 CANDIDATE; game 13.0.3; native retry; Quit queue correction; 2-8 fighters.", true);
    struct Version { char text[16]; } version = {};
    void (*get_version)(Version*) = nullptr;
    if (!resolve(get_version, "_ZN2nn2oe17GetDisplayVersionEPNS0_14DisplayVersionE")) {
        log("Disabled: game version function missing."); return;
    }
    get_version(&version);
    version.text[15] = '\0';
    log("Detected game version:"); log(version.text);
    if (!equal(version.text, "13.0.3")) { log("Disabled: game must be exactly 13.0.3."); return; }
    text_start = reinterpret_cast<Addr>(getRegionAddress(0));
    ro_start = reinterpret_cast<Addr>(getRegionAddress(1));
    data_start = reinterpret_cast<Addr>(getRegionAddress(2));
    log_value("Text base", text_start);
    log_value("Rodata base", ro_start);
    log_value("Data base", data_start);
    if (!text_start || ro_start <= text_start || data_start <= ro_start || ro_start - text_start > 0x8000000) {
        log("Disabled: invalid executable regions."); return;
    }
    Addr frame = unique(FRAME_PATTERN);
    Addr state = unique(STATE_PATTERN);
    Addr mode = unique(MODE_PATTERN);
    log_value("Frame signature", frame);
    log_value("State signature", state);
    log_value("Mode signature", mode);
    if (!frame || !mode || (state && state + 0x30 > ro_start) || mode < text_start + 4) {
        log("Disabled: frame/mode signature missing or ambiguous."); return;
    }
    Addr mode_fn = decode_call(mode - 4);
    if (state) {
        state_root = decode_state_root(state + 0x28);
    } else {
        // Exact-version map from HDR commit 73eceada (October 2024).
        // The uploaded v02 log confirms frame +0x135b810 and caller +0x1740584.
        // Require the complete known layout before selecting the data-slot offset.
        if (frame - text_start != 0x135b810 || mode - text_start != 0x1740584 ||
            mode_fn - text_start != 0x1743870) {
            log("Disabled: 13.0.3 fallback layout does not match."); return;
        }
        state_root = text_start + 0x52c3760;
        log("Using version-specific 13.0.3 battle-state slot: module + 0x52c3760.");
    }
    log_value("Decoded state root", state_root);
    log_value("Decoded mode function", mode_fn);
    if (!mode_fn || state_root < data_start || state_root > data_start + 0x2000000 || (state_root & 7)) {
        log("Disabled: instruction decoding failed."); return;
    }
    if (!mapped(state_root, sizeof(Addr), 3)) {
        log("Disabled: battle-state slot is not mapped read/write."); return;
    }
    Addr region_base = 0, region_size = 0;
    U32 region_permissions = 0;
    if (cpu_rematch_query_memory(state_root, &region_base, &region_size, &region_permissions) ||
        !region_size || region_base > state_root || region_size > ~Addr(0) - region_base) {
        log("Disabled: could not determine main image's data-memory bound."); return;
    }
    main_image_end = region_base + region_size;
    log_value("Main image data-memory bound", main_image_end);
    // Preserve a bounded helper fingerprint for diagnosis if the mode remains
    // unexpected; no game dump is required from the user.
    if (mode_fn + 24 * sizeof(U32) <= ro_start) {
        log("Mode helper instruction words (24):");
        for (unsigned i = 0; i < 24; ++i)
            log_value("Mode instruction", reinterpret_cast<const U32*>(mode_fn)[i]);
    }
    get_mode = reinterpret_cast<Mode>(mode_fn);
    if (!symbols()) { log("Disabled: required game/SDK symbol missing."); return; }
    const Addr pause_dispatch = text_start + PAUSE_EVENT_OFFSET;
    bool pause_layout = true;
    if (pause_dispatch > ro_start || sizeof(PAUSE_EVENT_PATTERN) > ro_start - pause_dispatch ||
        !mapped(pause_dispatch, sizeof(PAUSE_EVENT_PATTERN), 4)) {
        pause_layout = false;
    }
    for (size_t i = 0; pause_layout && i < sizeof(PAUSE_EVENT_PATTERN) / sizeof(U32); ++i) {
        if (reinterpret_cast<const U32*>(pause_dispatch)[i] != PAUSE_EVENT_PATTERN[i]) {
            pause_layout = false;
        }
    }
    original_pause_event = nullptr;
    if (pause_layout) {
        A64HookFunction(reinterpret_cast<void*>(pause_dispatch), reinterpret_cast<void*>(pause_event_hook),
            reinterpret_cast<void**>(&original_pause_event));
    }
    if (!original_pause_event) log("Quit correction unavailable: pause-event dispatcher signature or hook differs.");
    quit_trace.refresh = refresh_sequencer_trace;
    A64HookFunction(reinterpret_cast<void*>(frame), reinterpret_cast<void*>(frame_hook),
        reinterpret_cast<void**>(&original_frame));
    log(original_frame ? "Installed. L + R + Y; local 2-8 fighters with at least one human." : "Hook installation failed.");
}
