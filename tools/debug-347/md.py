import struct, sys
dmp, out = sys.argv[1], sys.argv[2]
d = open(dmp,'rb').read()
sig, ver, n, rva = struct.unpack_from('<4sIII', d, 0)
ranges = []
ctx = None
for i in range(n):
    t, size, r = struct.unpack_from('<III', d, rva + 12*i)
    if t == 9:
        cnt, base = struct.unpack_from('<QQ', d, r)
        off = base
        for j in range(cnt):
            s, sz = struct.unpack_from('<QQ', d, r + 16 + 16*j)
            ranges.append((s, sz, off)); off += sz
    elif t == 5:
        cnt, = struct.unpack_from('<I', d, r)
        for j in range(cnt):
            s, sz, o = struct.unpack_from('<QII', d, r + 4 + 16*j)
            ranges.append((s, sz, o))
    elif t == 6:
        tid, = struct.unpack_from('<I', d, r)
        code, fl, rec, addr, np = struct.unpack_from('<IIQQI', d, r+8)
        info = struct.unpack_from('<15Q', d, r+8+32)
        csz, crva = struct.unpack_from('<II', d, r+8+152)
        ctx = d[crva:crva+csz]
        print('exc tid', tid, hex(code), 'addr', hex(addr), 'info', [hex(x) for x in info[:np]])
names = 'rax rcx rdx rbx rsp rbp rsi rdi r8 r9 r10 r11 r12 r13 r14 r15 rip'.split()
for k, nm in enumerate(names):
    print(nm, hex(struct.unpack_from('<Q', ctx, 0x78 + 8*k)[0]))
RD = int(sys.argv[3], 16)
for s, sz, o in ranges:
    if s <= RD < s + sz:
        raw = d[o + (RD - s): o + (RD - s) + min(0x800000, s + sz - RD)]
        print('rdram bytes', hex(len(raw)))
        # host LE words -> N64 big-endian image
        w = struct.unpack('<%dI' % (len(raw)//4), raw)
        open(out,'wb').write(struct.pack('>%dI' % len(w), *w))
print('ranges', len(ranges))
