#!/usr/bin/env python3
"""Exercise the compiled Quit correction's scope, deque bounds and call-through.

The original event callback is modeled here. test_native_quit.py optionally
replays the actual pause dispatcher and queue processor from a private game dump.
SPDX-License-Identifier: AGPL-3.0-or-later
"""
import sys

from unicorn.arm64_const import UC_ARM64_REG_X1, UC_ARM64_REG_X2
from test_arm import Runtime


GLOBALS = [0x52c3730, 0x52c36d8, 0x52c3378, 0x52c36e8, 0x52c3380]
QUIT = 0x17b9f91978
RETRY = 0x1850796a35


def main():
    r = Runtime(sys.argv[1])
    r.frame_scene = r.state
    r.start()
    assert r.event_hook, 'pause-event correction hook is absent'
    event = r.HEAP + 0x9000
    map_at = r.HEAP + 0xa000
    blocks = [r.HEAP + 0xb000, r.HEAP + 0xc000]
    for i, offset in enumerate(GLOBALS):
        r.write64(r.GAME + offset, 0x100 + i)

    def arm():
        r.restore_chain()
        r.set_mode(0)
        r.frame()
        r.set_mode(1)
        r.press()

    def queue(count=1, head=0x100):
        for i, pointer in enumerate([map_at, map_at, map_at + 16, map_at + 16, head, count]):
            r.write64(r.state + 0xc0 + i * 8, pointer)
        for i, block in enumerate(blocks):
            r.write64(map_at + i * 8, block)
        for i in range(count):
            index = head + i
            r.write64(blocks[index // 512] + index % 512 * 8, 0x100 + 5 - count + i)

    def dispatch(kind=QUIT, scene=None, event_class=None):
        r.write64(event, event_class or r.GAME + 0x506a6e8)
        r.write64(event + 8, kind)
        r.uc.reg_write(UC_ARM64_REG_X1, event)
        r.uc.reg_write(UC_ARM64_REG_X2, 0x123456789abcdef0)
        before = len(r.event_calls)
        r.call(r.event_hook, r.state if scene is None else scene)
        assert len(r.event_calls) == before + 1, 'original event must run once'
        assert r.event_calls[-1][2] == 0x123456789abcdef0, 'event argument was changed'
        assert bool(r.reg(0)) == r.event_handled, 'event return value was changed'
        return r.event_calls[-1][3]

    queue()
    assert dispatch() == 1, 'Quit before any mod restart changed the queue'
    arm()
    for count in range(1, 6):
        queue(count)
        before = bytes(r.uc.mem_read(r.state + 0xc0, 40))
        assert dispatch() == 0, 'a valid retry tail reached native Quit unchanged'
        assert bytes(r.uc.mem_read(r.state + 0xc0, 40)) == before, 'map/head were changed'
        arm()
    queue(2, 511)
    assert dispatch() == 0, 'a retry tail spanning blocks was rejected'
    r.count = 4
    arm()
    queue()
    assert dispatch() == 0, 'a supported four-fighter match was rejected'
    r.count = 2
    print('PASS: all five retry suffixes and a block boundary are cleared before native Quit')

    arm()
    queue(0)
    assert dispatch() == 0
    arm()
    queue()
    assert dispatch(RETRY) == 1, 'the pause-menu Retry event was changed'
    assert dispatch() == 0, 'an unrelated event forgot the last mod restart'
    arm()
    queue()
    assert dispatch(event_class=r.vtable) == 1, 'an unrelated event class was changed'
    arm()
    queue()
    assert dispatch(scene=r.state + 0x1000) == 1, 'a different scene was changed'
    print('PASS: post-GO empty queues, Retry, unrelated events and other scenes pass through')

    mutations = [
        (r.state + 0xc0, 0x8),
        (r.state + 0xc0, 0xdead0000),
        (r.state + 0xe8, 6),
        (r.state + 0xc8, map_at + 1),
        (r.state + 0xd0, map_at),
        (r.state + 0xd8, map_at + 8),
        (r.state + 0xe0, 1024),
        (map_at, 0),
        (map_at, 0xdead0000),
        (blocks[0] + 0x100 * 8, 0xbad),
        (r.GAME + GLOBALS[-1], 0),
    ]
    for address, value in mutations:
        arm()
        queue()
        saved = r.read64(address)
        r.write64(address, value)
        count = r.read64(r.state + 0xe8)
        assert dispatch() == count, 'malformed or unexpected state was changed'
        r.write64(address, saved)
    for change, restore in [
        (lambda: r.set_mode(18), lambda: r.set_mode(1)),
        (lambda: setattr(r, 'count', 9), lambda: setattr(r, 'count', 2)),
        (lambda: setattr(r, 'cpus', {0, 1}), lambda: setattr(r, 'cpus', {1})),
        (lambda: setattr(r, 'results', True), lambda: setattr(r, 'results', False)),
        (lambda: r.write64(r.GAME + r.ROOT, 0xdead0000), r.restore_chain),
    ]:
        arm()
        queue()
        change()
        assert dispatch() == 1, 'unsupported match or invalid current scene was changed'
        restore()
    arm()
    queue(0)
    r.event_handled = False
    assert dispatch() == 0
    print('PASS: malformed pointers/queues and unsupported matches remain unchanged; ABI preserved')


if __name__ == '__main__':
    main()
