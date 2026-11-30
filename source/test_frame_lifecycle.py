#!/usr/bin/env python3
"""Check that the compiled frame hook services each incoming game update.

This locks down hook lifecycle behavior, not Smash's real countdown Quit path.
SPDX-License-Identifier: AGPL-3.0-or-later
"""
import sys

from test_arm import Runtime


def main():
    for native in (False, True):
        check(Runtime(sys.argv[1], native=native))


def check(r):
    r.start()
    r.frame()
    before = r.original_calls
    r.frame(0xc8)
    assert r.retry_calls == 1, 'restart request was not issued'
    assert r.original_calls == before + 1, 'restart frame skipped the normal game update'
    for _ in range(181):
        before = r.original_calls
        r.frame()
        assert r.original_calls == before + 1
    before = r.original_calls
    r.press()
    assert r.retry_calls == 2
    assert r.original_calls == before + 2, 'later restart skipped a game update'
    r.set_mode(0)
    before = r.original_calls
    r.frame(0xc8)
    assert r.original_calls == before + 1, 'unsupported mode skipped its game update'
    assert r.retry_calls == 2
    r.set_mode(1)
    r.frame()
    r.write64(r.GAME + r.ROOT, 0xdead0000)
    before = r.original_calls
    r.frame(0xc8)
    assert r.original_calls == before + 1, 'failed retry validation skipped a game update'
    assert r.retry_calls == 2
    label = 'native layout' if r.native else 'generic layout'
    print(f'PASS ({label}): normal, restart, unsupported and invalid-pointer frames each call the original update once')


if __name__ == '__main__':
    main()
