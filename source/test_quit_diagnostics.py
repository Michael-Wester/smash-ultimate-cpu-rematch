#!/usr/bin/env python3
"""Verify call-location markers using controlled mock stalls in the compiled NRO.

These are instrumentation tests, not reproductions of Smash's real Quit freeze.
SPDX-License-Identifier: AGPL-3.0-or-later
"""
import sys

from test_arm import Runtime


class SimulatedStall(Exception):
    pass


def stalled():
    raise SimulatedStall()


def check(nro, kind, symbol, expected):
    r = Runtime(nro)
    r.start()
    r.press()
    r.frame()  # Release the restart shortcut.
    r.frame(0x400)  # Plus: pause-menu intent, not a claim about game menu state.
    r.frame()
    r.stubs[r.names[symbol]] = stalled
    try:
        r.frame(0xc1)  # L + R + A: quit confirmation.
    except SimulatedStall:
        pass
    else:
        raise AssertionError(f'{kind}: simulated stall did not occur')
    records = [line for line in r.logs if line.startswith('[CPU-REMATCH-QUIT-TRACE-preview5]')]
    assert records, f'{kind}: no call-location markers'
    assert any('input.L+R+A-after-restart' in line for line in records), records
    assert records[-1].rstrip().endswith(expected), records[-1]
    assert b'QUIT-TRACE' not in r.files['log'], 'probe must avoid native filesystem output'
    print(f'PASS: a controlled {kind} stall leaves {expected} as the final marker')


def main():
    nro = sys.argv[1]
    check(nro, 'game-frame', 'mock_original_frame', 'original.enter')
    check(nro, 'fighter-count',
          '_ZN3app8lua_bind32FighterManager__entry_count_implEPNS_14FighterManagerE',
          'fighter.count.enter')
    check(nro, 'log-write',
          '_ZN2nn2fs9WriteFileENS0_10FileHandleElPKvmRKNS0_11WriteOptionE',
          'file.write.enter')
    r = Runtime(nro, native=True)
    r.start()
    r.press()
    r.write64(r.state + 0x128, 0x0a0621827c)  # hash40("StateMelee")
    r.frame()
    r.frame(0x400)
    r.frame()
    r.frame(0xc1)
    for _ in range(181):
        r.frame()
    assert any('post-quit.original-return-heartbeat' in line for line in r.logs)
    assert any('cached.fighter-count=0x0000000000000002' in line for line in r.logs)
    assert any('sequencer.state=0x0000000a0621827c' in line for line in r.logs), \
        'active sequencer state missing from Quit trace'
    assert any('sequencer.queued=0x0000000000000000' in line for line in r.logs)
    r.press()
    assert r.retry_calls == 2, 'quit-input tracing blocked a later rematch'
    assert any('retry.enter-after-quit-input' in line for line in r.logs)
    print('PASS: heartbeats, sequencer state and a later restart are captured after Quit input')


if __name__ == '__main__':
    main()
