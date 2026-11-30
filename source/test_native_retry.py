#!/usr/bin/env python3
"""Exercise the compiled NRO's native retry-event path and 2-8 fighter matches.

The mocked sequencer runs the real 13.0.3 event-compare instructions, so the
plugin's compiled event object must report the game's own retry event ID.
Game behavior after the event is not simulated; this does not run Eden or Smash.
SPDX-License-Identifier: AGPL-3.0-or-later
"""
import sys

from test_arm import Runtime


def wait(r):
    for _ in range(181):
        r.frame()


def main():
    nro = sys.argv[1]
    r = Runtime(nro, native=True)
    r.start()
    r.press()
    assert r.native_calls == 1 and r.legacy_calls == 0, 'native retry event was not dispatched'
    assert r.pending_at_retry[-1] == (0, 0)
    log = ''.join(r.logs)
    assert 'Restart requested: native retry event.' in log, log
    print('PASS: regular-battle sequencer receives the native retry event, not vtable[5]')

    wait(r)
    r.write64(r.state + 0x120, 2)   # pending commands, e.g. during GAME!
    r.write64(r.state + 0xe8, 4)    # queued ending states
    r.press()
    assert r.native_calls == 2
    assert r.pending_at_retry[-1] == (0, 0), 'pending sequencer work survived the retry'
    log = ''.join(r.logs)
    assert 'Discarded pending sequencer commands=0x0000000000000002' in log
    assert 'Discarded queued sequencer states=0x0000000000000004' in log
    print('PASS: pending commands and queued ending states are cleared before the event')

    for count in [3, 4, 8]:
        wait(r)
        before = r.native_calls
        r.count = count
        r.cpus = set(range(1, count))   # one human, the rest CPUs
        r.press()
        assert r.native_calls == before + 1, f'{count}-fighter match was rejected'
    wait(r)
    before = r.native_calls
    r.count = 4
    r.cpus = set()
    r.press()
    assert r.native_calls == before + 1, 'four-human match was rejected'
    print('PASS: 3, 4 and 8 fighter matches with at least one human restart')

    before = r.retry_calls
    for count, cpus in [(4, {0, 1, 2, 3}), (8, set(range(8))), (1, set()), (9, set())]:
        wait(r)
        r.count = count
        r.cpus = cpus
        r.press()
        assert r.retry_calls == before, f'count={count} cpus={sorted(cpus)} allowed a restart'
    print('PASS: CPU-only larger matches and out-of-range fighter counts are rejected')

    # A changed retry-event branch must not be called; previous behavior remains.
    r = Runtime(nro, native=True)
    r.write32(r.GAME + r.SEQ_EVENT + 0x10 + 5 * 4, 0xd28d46a9)
    r.start()
    r.press()
    assert r.native_calls == 0 and r.legacy_calls == 1, 'tampered handler was not rejected'
    assert 'legacy result-screen retry' in ''.join(r.logs)
    r = Runtime(nro, native=True)
    r.write64(r.vtable + 18 * 8, r.GAME + 0x100)
    r.start()
    r.press()
    assert r.native_calls == 0 and r.legacy_calls == 1, 'unexpected handler was called'
    print('PASS: unrecognized sequencer layouts fall back to the previous retry call')


if __name__ == '__main__':
    main()
