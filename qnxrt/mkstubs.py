#!/usr/bin/env python3
"""mkstubs.py LIB OUT_SO CLANG LLD - a link-time stand-in for a firmware shared library: every exported symbol,
functions as empty functions, data objects with their real size (so copy relocations get the right size)."""
import struct, subprocess, sys

def exports(path):
    d = open(path, "rb").read()
    phoff, = struct.unpack_from("<I", d, 28)
    phentsize, phnum = struct.unpack_from("<HH", d, 42)
    segs, dyn = [], None
    for i in range(phnum):
        t, off, va, _pa, fsz, _msz, _fl, _al = struct.unpack_from("<8I", d, phoff + i * phentsize)
        if t == 1: segs.append((va, off, fsz))
        if t == 2: dyn = (off, fsz)
    v2o = lambda v: next(o + (v - va) for va, o, sz in segs if va <= v < va + sz)
    tags = {}
    for i in range(0, dyn[1], 8):
        tag, val = struct.unpack_from("<iI", d, dyn[0] + i)
        tags.setdefault(tag, val)
        if tag == 0: break
    strtab, symtab = v2o(tags[5]), v2o(tags[6])
    nchain = struct.unpack_from("<I", d, v2o(tags[4]) + 4)[0]
    soname = d[strtab + tags[14]:d.index(b"\0", strtab + tags[14])].decode() if 14 in tags else None
    out = {}
    for i in range(1, nchain):
        nm, _val, size, info, _oth, shn = struct.unpack_from("<IIIBBH", d, symtab + i * 16)
        if not shn: continue
        name = d[strtab + nm:d.index(b"\0", strtab + nm)].decode()
        out[name] = (info & 0xf, size)
    return soname, out

def main():
    lib, out, clang, lld = sys.argv[1:5]
    soname, syms = exports(lib)
    src = out + ".c"
    with open(src, "w") as f:
        for name, (typ, size) in sorted(syms.items()):
            if not name.replace("_", "a").isalnum(): continue
            if typ == 1:  # STT_OBJECT
                f.write(f'__attribute__((used)) char {name}[{max(size, 1)}];\n')
            else:
                f.write(f'void {name}(void) {{}}\n')
    subprocess.run([clang, "--target=armv7-none-eabi", "-fPIC", "-ffreestanding", "-fno-builtin", "-w", "-c", src,
                    "-o", out + ".o"], check=True)
    subprocess.run([lld, "-m", "armelf", "-shared", "-soname", soname or lib.rsplit("/", 1)[-1], "-o", out, out + ".o"],
                   check=True)
    print(f"{out}: {len(syms)} symbols")

main()
