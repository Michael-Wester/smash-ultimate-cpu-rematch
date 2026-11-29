#!/usr/bin/env python3
"""Run the compiled rematch hook with two independent local controllers.

Game and SDK behavior is mocked; this does not run Eden or reproduce its crash.
SPDX-License-Identifier: AGPL-3.0-or-later
"""
from pathlib import Path
import struct
import sys

from test_arm import Runtime


class VersusRuntime(Runtime):
    def __init__(self, nro):
        super().__init__(nro)
        self.cpus = set()
        # style, buttons, connected; controller state remains independent.
        self.pads = {0: (1, 0, True), 1: (1, 0, True)}
        style_name = '_ZN2nn3hid15GetNpadStyleSetERKj'
        self.stubs[self.names[style_name]] = self.read_style

    def read_style(self):
        pad = self.pads.get(self.read32(self.reg(0)))
        self.result(pad[0] if pad else 0)

    def read_pad(self):
        pad = self.pads.get(self.read32(self.reg(1)), (0, 0, False))
        self.uc.mem_write(self.reg(0), struct.pack(
            '<QQiiiiII', 1, pad[1], 0, 0, 0, 0, int(pad[2]), 0))

    def inputs(self, first=0, second=0, second_connected=True):
        self.pads[0] = (1, first, True)
        self.pads[1] = (1, second, second_connected)
        self.frame()

    def release_and_wait(self):
        for _ in range(181):
            self.inputs()


def main():
    nro = Path(sys.argv[1])
    r = VersusRuntime(nro)
    r.start()
    r.inputs()
    r.inputs(first=0xc8)
    assert r.retry_calls == 1, 'local human-versus-human match was rejected'
    r.release_and_wait()
    r.inputs(second=0xc8)
    assert r.retry_calls == 2, 'Player 2 could not request a rematch'
    print('PASS: either player can restart a local human-versus-human match')

    r.release_and_wait()
    r.inputs(first=0xc0, second=0x08)
    assert r.retry_calls == 2, 'buttons were combined across controllers'
    r.inputs()
    r.inputs(second=0xc8, second_connected=False)
    assert r.retry_calls == 2, 'disconnected controller triggered a rematch'
    r.inputs()
    r.inputs(first=0xc8, second=0xc8)
    assert r.retry_calls == 3, 'simultaneous requests must produce one restart'
    for _ in range(200):
        r.inputs(first=0xc8, second=0xc8)
    assert r.retry_calls == 3, 'held buttons repeatedly restarted the match'
    print('PASS: independent inputs, disconnected pads and simultaneous/held requests')

    for mode in [0, 18, 45, 58]:
        r.set_mode(mode)
        r.inputs()
        r.inputs(first=0xc8, second=0xc8)
        assert r.retry_calls == 3, 'non-local mode allowed a restart'
    r.set_mode(1)
    r.cpus = {0, 1}
    r.inputs()
    r.inputs(first=0xc8)
    assert r.retry_calls == 3, 'CPU-only match allowed a restart'
    r.cpus = set()
    r.count = 3
    r.inputs()
    r.inputs(first=0xc8)
    assert r.retry_calls == 3, 'match with more than two fighters allowed a restart'
    print('PASS: online, training, CPU-only and larger matches remain blocked')


if __name__ == '__main__':
    main()
