#!/usr/bin/env python3
"""Takes set_robust_list (99) out of a glibc 2.31 arm64 library: Android's app seccomp filter kills the caller.
glibc ignores the result; only robust mutexes shared between processes would need it.
Each `svc #0` that follows `mov x8, #99` becomes `mov x0, #-38` (ENOSYS).   patch-glibc.py IN OUT WANTED_COUNT"""
import struct, sys
d = bytearray(open(sys.argv[1], 'rb').read()); n = 0
w = lambda o: struct.unpack_from('<I', d, o)[0]
for o in range(0, len(d) - 40, 4):
    if w(o) != 0xD2800C68: continue
    for k in range(o + 4, o + 40, 4):
        if w(k) == 0xD4000001:
            struct.pack_into('<I', d, k, 0x928004A0); n += 1; print(f'patched {sys.argv[1].split("/")[-1]} at {k:#x}'); break
    else: sys.exit(f'no svc after {o:#x}')
if n != int(sys.argv[3]): sys.exit(f'{sys.argv[1]}: {n} places, wanted {sys.argv[3]}')
open(sys.argv[2], 'wb').write(d)
