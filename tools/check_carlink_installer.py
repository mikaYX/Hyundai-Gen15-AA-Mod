"""Verify the compiled CE installer with a simulated filesystem and process API."""
import json
import struct
import sys
from pathlib import Path

import pefile
from unicorn import Uc, UC_ARCH_MIPS, UC_HOOK_CODE, UC_MODE_LITTLE_ENDIAN, UC_MODE_MIPS32
from unicorn.mips_const import (
    UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3,
    UC_MIPS_REG_RA, UC_MIPS_REG_SP, UC_MIPS_REG_V0,
)

ROOT = Path(__file__).resolve().parents[1]
KIT = Path(sys.argv[1]) if len(sys.argv)>1 else ROOT / 'build/CarlinkPipes-Kit'
START = r'\USB\Lancer-Test-Carlinkit.exe'
SOURCE_DLL = r'\USB\IX35Diag\CarlinkPipes\IX35CarlinkHost.dll'
SOURCE_EXE = r'\USB\IX35Diag\IX35CarlinkPipes.exe'
TARGET_DLL = r'\Storage Card\CarlinkUSB\IX35CarlinkHost.dll'
TARGET_EXE = r'\Temp\IX35CarlinkPipes.exe'
EXTRA = {name:(KIT/name).read_bytes() for name in (
    'IX35Dec3.dll','IX35CarlinkView.exe','IX35CarlinkReference.exe','CarlinkReference.haa')
    if (KIT/name).is_file()}


def simulate(dll, exe, preexisting=None, fail_move=None):
    pe = pefile.PE(str(KIT / 'Lancer-Test-Carlinkit.exe'))
    api_names = json.loads((ROOT / 'radio/player/coredll_exports.json').read_text())
    vm = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 | UC_MODE_LITTLE_ENDIAN)
    vm.mem_map(0x10000, 0x990000)
    vm.mem_write(0x10000, pe.get_memory_mapped_image())
    files = {SOURCE_DLL: dll, SOURCE_EXE: exe,
             **{rf'\USB\IX35Diag\CarlinkPipes\{name}':data for name,data in EXTRA.items()},
             **(preexisting or {})}
    directories = {r'\Storage Card', r'\Temp'}
    handles, imports, launches, copies = {}, {}, [], []

    def put(addr, number):
        vm.mem_write(addr, struct.pack('<I', number))

    def string(addr):
        data = bytearray()
        while (part := bytes(vm.mem_read(addr + len(data), 2))) != b'\0\0':
            data.extend(part)
        return data.decode('utf-16le')

    for i, imported in enumerate(pe.DIRECTORY_ENTRY_IMPORT[0].imports):
        addr = 0x700000 + 16*i
        imports[addr] = api_names[str(imported.ordinal)]
        put(imported.address, addr)
        put(addr, 0x03e00008)  # jr ra

    def hook(uc, addr, _size, _context):
        name = imports.get(addr)
        if not name:
            return
        a, b, c, d = (uc.reg_read(r) for r in (
            UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3))
        value = 1
        if name == 'GetModuleFileNameW':
            uc.mem_write(b, (START + '\0').encode('utf-16le'))
            value = len(START)
        elif name == 'CreateFileW':
            path = string(a)
            value = 0xffffffff
            if path in files:
                value = 100 + len(handles)
                handles[value] = (files[path], 0)
        elif name == 'ReadFile':
            data, offset = handles[a]
            chunk = data[offset:offset+c]
            uc.mem_write(b, chunk)
            put(d, len(chunk))
            handles[a] = (data, offset+len(chunk))
        elif name == 'CreateDirectoryW':
            path = string(a)
            value = int(path not in directories)
            directories.add(path)
        elif name == 'GetFileAttributesW':
            path = string(a)
            value = 0x10 if path in directories else 0x80 if path in files else 0xffffffff
        elif name == 'CopyFileW':
            source, target = string(a), string(b)
            files[target] = files[source]
            copies.append(target)
        elif name == 'MoveFileW':
            source, target = string(a), string(b)
            value = int(target not in files and (source, target) != fail_move)
            if value:
                files[target] = files.pop(source)
        elif name == 'DeleteFileW':
            value = int(files.pop(string(a), None) is not None)
        elif name == 'CreateProcessW':
            launches.append(string(a))
        elif name == 'TerminateProcess':
            uc.emu_stop()
        else:
            assert name in ('CloseHandle', 'MessageBoxW'), name
        uc.reg_write(UC_MIPS_REG_V0, value)

    vm.hook_add(UC_HOOK_CODE, hook, begin=0x700000, end=0x701000)
    vm.reg_write(UC_MIPS_REG_SP, 0x900000)
    vm.reg_write(UC_MIPS_REG_RA, 0x710000)
    vm.emu_start(0x10000+pe.OPTIONAL_HEADER.AddressOfEntryPoint, 0x710000,
                 count=35_000_000+350*sum(len(data) for data in EXTRA.values()))
    return files, launches, copies


if __name__ == '__main__':
    dll = (KIT / 'IX35CarlinkHost.dll').read_bytes()
    exe = (KIT / 'IX35CarlinkPipes.exe').read_bytes()
    files, launches, copies = simulate(dll, exe)
    assert files[TARGET_DLL] == dll and files[TARGET_EXE] == exe
    assert launches == [TARGET_EXE] and len(copies) == 2+len(EXTRA)
    current={TARGET_DLL:dll,TARGET_EXE:exe}
    for name,data in EXTRA.items():
        folder = r'\Storage Card\CarlinkUSB' if name in ('IX35Dec3.dll','CarlinkReference.haa') else r'\Temp'
        current[folder + '\\' + name] = data
    assert all(files[path]==data for path,data in current.items())
    _, launches, copies = simulate(dll, exe, current)
    assert launches == [TARGET_EXE] and not copies
    _, launches, copies = simulate(dll[:-1], exe)
    assert not launches and not copies
    files, launches, _ = simulate(dll, exe, {TARGET_DLL: b'old'},
                                  (TARGET_DLL+'.new', TARGET_DLL))
    assert files[TARGET_DLL] == b'old' and not launches
    print('MIPS installer passed copy, repeat, invalid kit and rollback checks.')
