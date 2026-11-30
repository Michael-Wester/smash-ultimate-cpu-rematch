// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <stddef.h>
#include <stdint.h>

static void debug_output_raw(const char*, size_t);

// Temporary diagnostic probe. These records use only OutputDebugString, never
// the game's filesystem API. Input events identify intent, not actual menu state.
struct QuitTrace {
    bool watching = false;
    bool saw_plus = false;
    unsigned frames_left = 0;
    unsigned lines = 0;
    uint32_t frame = 0;
    uint64_t last_buttons[9] = {};
    bool quit_pending = false;
    unsigned watched_returns = 0;
    unsigned heartbeat = 0;
    uint64_t scene = 0, main_mode = 0, sub_mode = 0;
    uint64_t fighter_count = 0, results = 0, ready = 0;
    // Battle-sequencer active state (hash40) and pending counts; ~0 if unavailable.
    uint64_t sequencer_state = ~0ull, commands = ~0ull, queued = ~0ull;
    void (*refresh)() = nullptr; // Fills the sequencer fields just before a snapshot.

    void begin_frame() {
        ++frame;
        if (frames_left) --frames_left;
    }

    void emit(const char* message) {
        if (lines >= 2048) return;
        ++lines;
        char out[256];
        const char prefix[] = "[CPU-REMATCH-QUIT-TRACE-preview6] frame=0x";
        const char hex[] = "0123456789abcdef";
        size_t n = 0;
        for (size_t i = 0; prefix[i]; ++i) out[n++] = prefix[i];
        for (int i = 28; i >= 0; i -= 4) out[n++] = hex[(frame >> i) & 15];
        out[n++] = ' ';
        while (*message && n + 1 < sizeof(out)) out[n++] = *message++;
        out[n++] = '\n';
        debug_output_raw(out, n);
    }

    void phase(const char* message) {
        if (frames_left) emit(message);
    }

    void value(const char* name, uint64_t number) {
        char out[128];
        size_t n = 0;
        while (*name && n < sizeof(out) - 20) out[n++] = *name++;
        out[n++] = '='; out[n++] = '0'; out[n++] = 'x';
        const char hex[] = "0123456789abcdef";
        for (int i = 60; i >= 0; i -= 4) out[n++] = hex[(number >> i) & 15];
        out[n] = '\0';
        emit(out);
    }

    void snapshot() {
        // No game helper calls or filesystem writes here. Cached values come from
        // normal eligibility logic; sequencer fields from a validated read-only walk.
        if (refresh) refresh();
        value("cached.scene", scene);
        value("cached.main", main_mode);
        value("cached.sub", sub_mode);
        value("cached.fighter-count", fighter_count);
        value("cached.results", results);
        value("cached.ready", ready);
        value("sequencer.state", sequencer_state);
        value("sequencer.commands", commands);
        value("sequencer.queued", queued);
    }

    void quit_input(const char* label) {
        frames_left = 8;
        quit_pending = true;
        watched_returns = 600;
        heartbeat = 0;
        phase(label);
        snapshot();
    }

    void original_return() {
        if (!watched_returns) return;
        --watched_returns;
        if (++heartbeat % 60 == 0) {
            emit("post-quit.original-return-heartbeat");
            snapshot();
        }
    }

    void restart_enter() {
        watching = true;
        saw_plus = false;
        frames_left = 3;
        phase(quit_pending ? "retry.enter-after-quit-input" : "retry.enter");
        quit_pending = false;
        watched_returns = 0;
    }

    void observe(unsigned slot, uint64_t buttons, bool connected) {
        if (slot >= 9) return;
        const uint64_t previous = last_buttons[slot];
        last_buttons[slot] = connected ? buttons : 0;
        if (!watching || !connected) return;
        constexpr uint64_t plus = 1ull << 10;
        constexpr uint64_t a = 1ull;
        constexpr uint64_t quit_chord = (1ull << 6) | (1ull << 7) | a;
        if ((buttons & plus) && !(previous & plus)) {
            saw_plus = true;
            frames_left = 8;
            phase("input.Plus-after-restart");
        }
        if ((buttons & quit_chord) == quit_chord &&
            (previous & quit_chord) != quit_chord) {
            quit_input("input.L+R+A-after-restart");
        } else if (saw_plus && (buttons & a) && !(previous & a)) {
            quit_input("input.A-after-Plus");
        }
    }
};
