#!/usr/bin/env python3
"""Check the compiled shortcut uses direct native retry without waiting for UI.

The standard runtime models the native methods. The optional private executable
replay additionally executes the real operator UI wait that stalled preview5.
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
    assert r.legacy_calls == 1 and r.native_calls == 0, 'shortcut entered the pause-menu retry path'
    assert 'Restart requested: direct retry;' in ''.join(r.logs)
    print('PASS: running-match shortcut calls validated vtable[5], not the pause-menu retry event')
    for count in [3, 4, 8]:
        wait(r)
        before = r.legacy_calls
        r.count = count
        r.cpus = set(range(1, count))
        r.press()
        assert r.legacy_calls == before + 1 and r.native_calls == 0
    wait(r)
    before = r.legacy_calls
    r.count = 4
    r.cpus = set()
    r.press()
    assert r.legacy_calls == before + 1
    print('PASS: direct retry supports 3, 4 and 8 fighters with at least one human')
    before = r.retry_calls
    for count, cpus in [(4, {0, 1, 2, 3}), (8, set(range(8))), (1, set()), (9, set())]:
        wait(r)
        r.count, r.cpus = count, cpus
        r.press()
        assert r.retry_calls == before
    print('PASS: CPU-only and out-of-range matches remain blocked')
    r = Runtime(nro, native=True)
    r.write64(r.vtable + 18 * 8, r.GAME + 0x100)
    r.start()
    r.press()
    assert r.legacy_calls == 1 and r.native_calls == 0
    r = Runtime(nro, native=True)
    r.write64(r.vtable + 5 * 8, r.HEAP + 0x10000)
    r.start()
    r.press()
    assert r.retry_calls == 0
    print('PASS: unused pause handler cannot block reset; invalid retry targets remain rejected')


if __name__ == '__main__':
    main()
