#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Replay native pause dispatch and scene queues with the owner's private NSO.

Game state completion, rendering, SDK calls and phase enter/exit are modeled.
The native pause action dispatcher and queue processor execute actual game code.
No game executable or instruction dump belongs in the repository.
"""
import struct
import sys
from pathlib import Path
from test_arm import Runtime
from unicorn import UC_HOOK_CODE
from unicorn.arm64_const import *

class NativeRuntime(Runtime):
    RO = 0x39c8000
    PAUSE_DISPATCH = 0x14d7ef0

    def __init__(self, nro, nso):
        self.event_hook = None
        super().__init__(nro)
        raw = Path(nso).read_bytes()
        assert raw[:4] == b'NSO0'
        assert raw[64:84].hex() == '730c2141eebf9885e4857e7e50eae441d46925df'
        # Eden's decompressed NSO dump is header + virtual image. Its original
        # compressed file offsets in the header are deliberately not used.
        image = bytearray(raw[0x100:])
        mod = struct.unpack_from('<I', image, 4)[0]
        d = mod + struct.unpack_from('<I', image, mod + 4)[0]
        tags = {}
        while True:
            tag, val = struct.unpack_from('<QQ', image, d)
            d += 16
            if not tag:
                break
            tags[tag] = val
        for at in range(tags[7], tags[7] + tags[8], 24):
            off, info, addend = struct.unpack_from('<QQq', image, at)
            if info & 0xffffffff == 0x403:
                struct.pack_into('<Q', image, off, self.GAME + addend)
        self.uc.mem_write(self.GAME, bytes(image[:0x6000000]))
        self.install_mode()  # The mode/SDK helpers remain test doubles.
        self.write64(self.manager_slot, self.manager)
        self.restore_chain()
        self.write64(self.state, self.GAME + 0x506c088)
        # Synthetic Hash40 identities preserve equality/hash-map relationships.
        # The native queue operations and dispatch decisions are not modeled.
        self.ids = {}
        self.objects = {}
        self.entries = []
        for j, (off, name) in enumerate([(0x730, 'RetryPreparations'), (0x6d8, 'WaitForSyncWhenBeginning'), (0x378, 'SetupCamera'), (0x6e8, 'AppearanceProduction'), (0x380, 'Melee'), (0x718, 'OperatorHUDDone'), (0x750, 'ApplyParameters'), (0x748, 'Result'), (0x758, 'WaitForSyncWhenEnding'), (0x3c0, 'FadeOutWhenEnding'), (0x3d0, 'Exit'), (0x710, 'Pause')]):
            val = 0x100 + j
            self.ids[name] = val
            self.write64(self.GAME + 0x52c3000 + off, val)
            obj = self.HEAP + 0x50000 + j * 64
            vt = self.HEAP + 0x60000 + j * 128
            node = self.HEAP + 0x70000 + j * 64
            sentinel = node + 32
            self.objects[name] = obj
            self.write64(obj, vt)
            self.write64(obj + 8, val)
            self.write32(obj + 16, 10)
            for slot in range(12):
                fn = (lambda n=name: self.entries.append(n)) if slot == 2 else lambda: None
                self.write64(vt + slot * 8, self.stub('phase_' + name + '_' + str(slot), fn))
            self.write64(self.HEAP + 0x40000 + val % 64 * 8, sentinel)
            self.write64(sentinel, node)
            self.write64(node + 8, val)
            self.write64(node + 16, val)
            self.write64(node + 24, obj)
        self.write64(self.state + 16, self.HEAP + 0x40000)
        self.write64(self.state + 24, 64)
        for base, mp, block, head in [(self.state + 248, self.HEAP + 0x30000, self.HEAP + 0x31000, 128), (self.state + 192, self.HEAP + 0x32000, self.HEAP + 0x33000, 0x100)]:
            for off, val in [(0, mp), (8, mp), (16, mp + 8), (24, mp + 8), (32, head), (40, 0)]:
                self.write64(base + off, val)
            self.write64(mp, block)
        self.write64(self.state + 56, self.objects['Melee'])
        self.write64(self.state + 184, 1)
        self.write64(self.state + 0x128, self.ids['Melee'])
        self.uc.mem_write(self.GAME + 0x53144d8, b'\x01')
        self.context = self.HEAP + 0x90000
        self.write64(self.context, self.state)
        self.pause_result = self.GAME + 0x150f300
        self.uc.hook_add(UC_HOOK_CODE, self.native_pause_result, begin=self.pause_result, end=self.pause_result)
        # Model a conservative 20-byte entry detour. The five displaced
        # instructions contain no PC-relative operations. This also exercises
        # retry layout validation after our own hook overwrites compare word 0.
        self.trampoline = self.SDK + 0xe0000
        start = self.PAUSE_DISPATCH
        self.uc.mem_write(self.trampoline, bytes(image[start:start + 20]) + struct.pack('<IIQ', 0x58000050, 0xd61f0200, self.GAME + start + 20))

    def native_pause_result(self, uc, address, size, data):
        self.result(2)
        uc.reg_write(UC_ARM64_REG_X1, 0x90810903d)
        uc.reg_write(UC_ARM64_REG_PC, uc.reg_read(UC_ARM64_REG_LR))

    def sdk_hook(self, uc, address, size, data):
        if self.SDK + 0xe0000 <= address < self.SDK + 0xe0040:
            return
        super().sdk_hook(uc, address, size, data)

    def install_hook(self):
        if self.reg(0) == self.GAME + self.PAUSE_DISPATCH:
            self.event_hook = self.reg(1)
            self.write64(self.reg(2), self.trampoline)
            target = self.GAME + self.PAUSE_DISPATCH
            self.uc.mem_write(target, struct.pack('<IIQI', 0x58000051, 0xd61f0220, self.event_hook, 0xd503201f))
            self.uc.ctl_remove_cache(target, target + 20)
        else:
            super().install_hook()

    def frame(self, buttons=0):
        self.buttons = buttons
        self.call(self.hook, self.state, budget=1_000_000)

    def process(self):
        self.call(self.GAME + self.FRAME, self.state, budget=100_000)

    def event(self, kind, payload=-1):
        self.write64(self.HEAP + 0x31800, kind)
        self.write64(self.HEAP + 0x31808, payload)
        self.write64(self.state + 0x118, 128)
        self.write64(self.state + 0x120, 1)
        self.process()

    def pending(self):
        head = self.read64(self.state + 224)
        n = self.read64(self.state + 232)
        names = {v: k for k, v in self.ids.items()}
        return [names[self.read64(self.HEAP + 0x33000 + (head + i) * 8)] for i in range(n)]

    def quit(self):
        self.uc.reg_write(UC_ARM64_REG_X1, self.context)
        self.call(self.GAME + 0x14d48c0, self.objects['Pause'], budget=1_000_000)
        self.process()

    def restart(self):
        self.set_mode(0)
        self.frame()
        self.set_mode(1)
        self.press()
        sequence = [
            'RetryPreparations', 'WaitForSyncWhenBeginning', 'SetupCamera',
            'AppearanceProduction', 'Melee',
        ]
        native = any('Restart requested: native retry event.' in line for line in self.logs)
        assert self.pending() == (['OperatorHUDDone'] + sequence if native else sequence)
        self.process()
        if native:
            assert self.entries[-1] == 'OperatorHUDDone'
            self.event(4)
        assert self.entries[-1] == 'RetryPreparations'

def main():
    r = NativeRuntime(sys.argv[1], sys.argv[2])
    r.start()
    # Start with AppearanceProduction -> Melee: preview3 fails this transition.
    for completed in [3, 0, 1, 2, 4]:
        r.restart()
        # A completion event models each asynchronous phase becoming ready.
        # The actual native queue processor advances the states and calls enter.
        for _ in range(completed):
            r.event(4)
        before = r.pending()
        r.event(3, r.ids['Pause'])
        assert r.entries[-1] == 'Pause'
        r.quit()
        print('Pending before Quit:', before, '-> native phase:', r.entries[-1])
        assert r.entries[-1] == 'OperatorHUDDone', 'countdown Quit re-entered a battle phase before exit cleanup'
        expected = ['ApplyParameters', 'Result', 'WaitForSyncWhenEnding', 'FadeOutWhenEnding', 'Exit']
        assert r.pending() == expected
        for name in expected:
            r.event(4)
            assert r.entries[-1] == name, 'Quit deviated from the native exit sequence'
        assert not r.pending()
    print('PASS: native Quit reaches the exit sequence at four retry phases and after Melee starts')
if __name__ == '__main__':
    main()
