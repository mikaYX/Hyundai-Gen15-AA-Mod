"""Build a WinCE MIPSII program that links the OpenH264 decoder (C++, several files).

Usage: python tools/build_openh264_ce.py <openh264 source> <output.exe>
The source is Cisco OpenH264 2.6.0 (commit 652bdb7719f30b52b08e506645a7322ff1b2cc6f,
BSD-2-Clause), not stored in this repository. Zig 0.13.0 comes from build/ziglang.
The PE is written by radio/player/build_exe.py; COREDLL is the only import.
"""
import os, sys, subprocess as sp
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'radio/player'))
import build_exe as ce

ZIG = ROOT / 'build/ziglang'
CLANG = [str(ZIG / 'zig.exe'), 'clang']
LLD = [str(ZIG / 'zig.exe'), 'ld.lld', '-m', 'elf32ltsmip']
# Same code generation as build_exe.py: the unit runs these MIPS II programs.
MACHINE = ['-target', 'mipsel-none-elf', '-march=mips2', '-mabi=32', '-mno-abicalls', '-fno-pic', '-G0',
           '-msoft-float', '-ffreestanding', '-fno-stack-protector', '-fno-unwind-tables',
           '-fno-asynchronous-unwind-tables', '-nostdinc']
# Headers give declarations only; every call must end in our runtime or in COREDLL.
HEADERS = [a for d in (ZIG / 'lib/include', ZIG / 'lib/libc/include/mips-linux-musl',
                       ZIG / 'lib/libc/include/generic-musl') for a in ('-isystem', str(d))]
CXX = ['-x', 'c++', '-std=c++11', '-fno-exceptions', '-fno-rtti', '-fno-threadsafe-statics',
       '-fno-use-cxa-atexit', '-O2', '-w']
# Threads are not used: the decoder runs with 0 threads and the runtime stubs what stays referenced.
SKIP = {'WelsThread.cpp', 'WelsThreadLib.cpp', 'WelsTaskThread.cpp', 'WelsThreadPool.cpp'}


def compile_all(source, work):
    codec = source / 'codec'
    includes = [a for d in ('api/wels', 'common/inc', 'decoder/core/inc', 'decoder/plus/inc') for a in ('-I', str(codec / d))]
    units = sorted((codec / 'common/src').glob('*.cpp')) + sorted((codec / 'decoder/core/src').glob('*.cpp'))         + sorted((codec / 'decoder/plus/src').glob('*.cpp'))
    def one(unit):
        obj = work / (unit.stem + '.o')
        flags = [a for a in MACHINE if a not in ('-ffreestanding', '-nostdinc')]
        sp.run([*CLANG, *flags, '-nostdinc', '-fno-builtin', *HEADERS, *CXX, *includes, '-c', str(unit), '-o', str(obj)], check=True)
        return obj
    with ThreadPoolExecutor(max(1, (os.cpu_count() or 4) - 2)) as pool:
        objects = list(pool.map(one, [u for u in units if u.name not in SKIP]))
    for unit, extra in [(ROOT / 'radio/player/openh264/runtime.c', []),
                        (ROOT / 'radio/player/src/IX35Decode.c', ['-fshort-wchar', '-I', str(ROOT / 'radio/player/src'),
                                                                  '-I', str(ROOT / 'radio/launcher')])]:
        obj = work / (unit.stem + '.o')
        sp.run([*CLANG, *MACHINE, '-isystem', str(ZIG / 'lib/include'), '-std=c11', '-O2', '-fno-builtin',
                '-Wall', '-Wextra', '-Wno-unused-function', *includes, *extra, '-c', str(unit), '-o', str(obj)], check=True)
        objects.append(obj)
    return objects


def build(source, out):
    work = ROOT / 'build/openh264-ce/obj'
    work.mkdir(parents=True, exist_ok=True)
    out.parent.mkdir(parents=True, exist_ok=True)
    objects = compile_all(source, work)
    # merged.o only lists what is undefined: ld.lld -r breaks MIPS REL addends, so it is never linked.
    merged = work / 'merged.o'
    sp.run([*LLD, '-r', *map(str, objects), '-o', str(merged)], check=True)
    _, _, sections, symbols = ce.elf_read(merged)
    bad = [n for n, s in sections.items() if s[5] and n.startswith(('.init_array', '.ctors', '.dtors', '.gcc_except', '.tbss', '.tdata'))]
    assert not bad, ('Static constructors, unwind tables or TLS are not supported', bad)
    # The same objects with Linux system calls instead of COREDLL, for qemu-mipsel.
    host = work / 'host_qemu.o'
    sp.run([*CLANG, *MACHINE, '-isystem', str(ZIG / 'lib/include'), '-std=c11', '-O1', '-fno-builtin', '-fshort-wchar',
            '-I', str(ROOT / 'radio/player/src'), '-c', str(ROOT / 'radio/player/openh264/host_qemu.c'), '-o', str(host)], check=True)
    sp.run([*LLD, '-static', '-e', '__start', *map(str, objects), str(host), '-o', str(work / 'qemu-check.elf')], check=True)
    names = sorted(n for n, (_, _, index) in symbols.items() if index == 0)
    missing = [n for n in names if n not in ce.EXPORTS]
    assert not missing, ('Unresolved, not in COREDLL', missing)

    lines = ['.set noreorder', '.set noat', '.text']
    for i, n in enumerate(names):
        lines += [f'.globl {n}', f'{n}:', f'lui $8,%hi(__iat+{i*4})', f'lw $8,%lo(__iat+{i*4})($8)', 'jr $8', 'nop']
    ordinals = [f'.word {0x80000000 | ce.EXPORTS[n]}' for n in names]
    lines += ['.section .idata,"aw",@progbits', '.balign 4', '.globl __import_desc', '__import_desc:',
              '.word __ilt-0x10000,0,0,__dll-0x10000,__iat-0x10000', '.space 20', '__ilt:', *ordinals, '.word 0',
              '.globl __iat', '__iat:', *ordinals, '.word 0', '.globl __iat_end', '__iat_end:', '__dll:', '.asciz "COREDLL.dll"']
    (work / 'imports.s').write_text('\n'.join(lines) + '\n')
    sp.run([*CLANG, *MACHINE, '-c', str(work / 'imports.s'), '-o', str(work / 'imports.o')], check=True)
    (work / 'link.ld').write_text(
        'ENTRY(DiagEntry)\nSECTIONS { . = 0x11000; .text : { *(.text .text.*) } . = ALIGN(4096); '
        '.rdata : { *(.rodata .rodata.* .data.rel.ro .data.rel.ro.*) } . = ALIGN(4096); '
        '.data : { *(.data .data.* .sdata .sdata.*) *(.idata) *(.got) } . = ALIGN(4096); '
        '.bss (NOLOAD) : { *(.bss .bss.* .sbss .sbss.* COMMON) } '
        '/DISCARD/ : { *(.MIPS.abiflags .reginfo .pdr .comment .note* .mdebug* .llvm_addrsig .eh_frame*) } }\n')
    elf = out.with_suffix('.elf')
    sp.run([*LLD, '-static', '-T', str(work / 'link.ld'), *map(str, objects), str(work / 'imports.o'), '-o', str(elf)], check=True)
    print('Imports:', names)
    ce.pe_pack(elf, out)


if __name__ == '__main__':
    build(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
