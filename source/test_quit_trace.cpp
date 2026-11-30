// SPDX-License-Identifier: AGPL-3.0-or-later
#include <cassert>
#include <cstdio>
#include <string>
#include "quit_trace.hpp"

static std::string output;
static void debug_output_raw(const char* data, size_t size) { output.append(data, size); }

int main() {
    QuitTrace trace;
    trace.observe(0, 0x400, true);
    trace.phase("must-not-log-before-restart");
    assert(output.empty());
    trace.restart_enter();
    trace.phase("retry.return");
    assert(output.find("retry.enter") != std::string::npos);
    assert(output.find("retry.return") != std::string::npos);
    for (int i = 0; i < 10; ++i) trace.begin_frame();
    const auto quiet = output.size();
    trace.phase("expired");
    assert(output.size() == quiet);
    trace.observe(1, 0x400, true);
    assert(output.find("input.Plus-after-restart") != std::string::npos);
    trace.observe(1, 0, true);
    trace.observe(1, 1, true);
    assert(output.find("input.A-after-Plus") != std::string::npos);
    const auto once = output.size();
    trace.observe(1, 1, true);
    assert(output.size() == once); // Held input cannot repeatedly rearm output.
    trace.observe(2, 0xc1, false);
    assert(output.size() == once); // Disconnected pads cannot arm the probe.
    trace.observe(2, 0xc1, true);
    assert(output.find("input.L+R+A-after-restart") != std::string::npos);
    for (int i = 0; i < 60; ++i) trace.original_return();
    assert(output.find("post-quit.original-return-heartbeat") != std::string::npos);
    trace.restart_enter();
    assert(output.find("retry.enter-after-quit-input") != std::string::npos);
    assert(!trace.quit_pending && trace.watched_returns == 0);
    for (int i = 0; i < 3000; ++i) trace.phase("bounded");
    assert(trace.lines == 2048);
    const auto capped = output.size();
    trace.observe(1, 0, true);
    trace.observe(1, 0x400, true);
    trace.phase("still-capped");
    assert(output.size() == capped);
    std::puts("PASS: quit-input tracing is bounded, per-controller and inactive before restart");
}
