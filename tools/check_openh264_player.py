"""Run the compiled WinCE OpenH264 player in Unicorn (MIPS) with simulated COREDLL calls.

Usage: python tools/check_openh264_player.py <kit folder> <output folder>
Needs unicorn and pefile. Writes the report and a picture of the last screen.
This checks the program's own code and calls, not the speed or behaviour of the car unit.
"""
import json, math, struct, sys, zlib
from collections import deque
from pathlib import Path

import pefile
from unicorn import Uc, UcError, UC_ARCH_MIPS, UC_HOOK_BLOCK, UC_HOOK_CODE, UC_MODE_LITTLE_ENDIAN, UC_MODE_MIPS32
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3,
                                UC_MIPS_REG_PC, UC_MIPS_REG_RA, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_V1)

ROOT = Path(__file__).resolve().parents[1]
STUBS, HEAP, HEAP_END, STACK_TOP = 0x0e000000, 0x10000000, 0x18000000, 0x0d000000
GRAY = '--refuse-16-bit' in sys.argv
kit, out = Path(sys.argv[1]), Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)

pe = pefile.PE(str(kit / 'Lancer-Test-OpenH264.exe'))
api = json.loads((ROOT / 'radio/player/coredll_exports.json').read_text())
files = {'\\USB\\' + str(p.relative_to(kit)).replace('/', '\\'): bytearray(p.read_bytes())
         for p in (kit / 'IX35Diag').rglob('*') if p.is_file()}

vm = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 | UC_MODE_LITTLE_ENDIAN)
vm.mem_map(0x10000, 0x2000000)
image = pe.get_memory_mapped_image()
vm.mem_write(0x10000, image)
vm.mem_map(STACK_TOP - 0x100000, 0x101000)     # the 1 MiB the PE reserves
vm.mem_map(STUBS, 0x10000)
vm.mem_map(HEAP, HEAP_END - HEAP)

imports = {}
for i, imported in enumerate(pe.DIRECTORY_ENTRY_IMPORT[0].imports):
    address = STUBS + 16 * i
    imports[address] = api[str(imported.ordinal)]
    vm.mem_write(imported.address, struct.pack('<I', address))

free_blocks, sizes, handles, calls = {}, {}, {}, {}
state = {'heap': HEAP, 'ticks': 0, 'screen': None, 'shows': 0, 'low_sp': STACK_TOP, 'exit': False, 'messages': []}


def read(address, count):
    return bytes(vm.mem_read(address, count)) if count else b''


def word(address):
    return struct.unpack('<I', read(address, 4))[0]


def put(address, value):
    vm.mem_write(address, struct.pack('<I', value & 0xffffffff))


def wide(address):
    data = b''
    while (part := read(address + len(data), 2)) != b'\0\0':
        data += part
    return data.decode('utf-16le')


def malloc(size):
    size = (size + 31) & ~15
    if free_blocks.get(size):
        address = free_blocks[size].pop()
    else:
        address = state['heap']
        state['heap'] += size
        assert state['heap'] < HEAP_END, 'out of simulated heap'
    sizes[address] = size
    vm.mem_write(address, b'\xa5' * size)     # uninitialised memory is not zero
    return address


def double(low, high):
    return struct.unpack('<d', struct.pack('<II', low, high))[0]


def single(value):
    return struct.unpack('<f', struct.pack('<I', value))[0]


def call(name, a0, a1, a2, a3, sp):
    def stack(n):
        return word(sp + 4 * n)

    def real(value):
        return struct.unpack('<II', struct.pack('<d', value))

    def real32(value):
        return struct.unpack('<I', struct.pack('<f', value))[0]

    if name == 'memcpy' or name == 'memmove':
        vm.mem_write(a0, read(a1, a2)) if a2 else None
        return a0
    if name == 'memset':
        vm.mem_write(a0, bytes([a1 & 255]) * a2) if a2 else None
        return a0
    if name == 'memcmp':
        x, y = read(a0, a2), read(a1, a2)
        return (x > y) - (x < y)
    if name == 'malloc':
        return malloc(a0)
    if name == 'free':
        if a0:
            free_blocks.setdefault(sizes.pop(a0), []).append(a0)
        return 0
    if name == 'abs':
        return abs(struct.unpack('<i', struct.pack('<I', a0))[0])
    if name == 'strncpy':
        source = b''
        while len(source) < a2 and read(a1 + len(source), 1) != b'\0':
            source += read(a1 + len(source), 1)
        if a2:
            vm.mem_write(a0, source.ljust(a2, b'\0'))
        return a0
    if name == 'strlen':
        n = 0
        while read(a0 + n, 1) != b'\0':
            n += 1
        return n
    if name in ('__dpadd', '__dpsub', '__dpmul', '__dpdiv'):
        x, y = double(a0, a1), double(a2, a3)
        if name == '__dpdiv':
            return real(x / y if y else math.inf)
        return real(x + y if name == '__dpadd' else x - y if name == '__dpsub' else x * y)
    if name == '__litodp':
        return real(float(struct.unpack('<i', struct.pack('<I', a0))[0]))
    if name == '__ultodp':
        return real(float(a0))
    if name == '__ull_to_d':
        return real(float(a0 | a1 << 32))
    if name == '__ultofp':
        return real32(float(a0))
    if name == '__fptodp':
        return real(single(a0))
    if name == '__dptofp':
        return real32(double(a0, a1))
    if name == '__fpdiv':
        return real32(single(a0) / single(a1) if single(a1) else math.inf)
    if name == '__dptoli':
        return int(double(a0, a1))
    if name == 'ceil':
        return real(math.ceil(double(a0, a1)))
    if name == 'log':
        return real(math.log(double(a0, a1)))
    if name == 'GetTickCount':
        state['ticks'] += 200
        return state['ticks']
    if name == 'GlobalMemoryStatus':
        vm.mem_write(a0, struct.pack('<8I', 32, 50, 128 << 20, 64 << 20, 0, 0, 1 << 30, 900 << 20))
        return 0
    if name == 'GetModuleFileNameW':
        path = '\\USB\\Lancer-Test-OpenH264.exe'
        vm.mem_write(a1, (path + '\0').encode('utf-16le'))
        return len(path)
    if name == 'CreateFileW':
        path, creation = wide(a0), stack(4)
        if creation == 1:
            if path in files:
                return -1
            files[path] = bytearray()
        elif path not in files:
            return -1
        handle = 0x100 + len(handles)
        handles[handle] = [path, 0]
        return handle
    if name == 'GetFileSize':
        return len(files[handles[a0][0]])
    if name == 'ReadFile':
        path, position = handles[a0]
        data = bytes(files[path][position:position + a2])
        if data:
            vm.mem_write(a1, data)
        handles[a0][1] += len(data)
        put(a3, len(data))
        return 1
    if name == 'WriteFile':
        files[handles[a0][0]] += read(a1, a2)
        put(a3, a2)
        return 1
    if name == 'SetDIBitsToDevice':
        info = stack(10)
        width, height, planes, bits = struct.unpack('<iiHH', read(info + 4, 12))
        if GRAY and bits == 16:
            return 0
        state['screen'] = (bits, read(stack(9), width * abs(height) * bits // 8))
        state['shows'] += 1
        return abs(height)
    if name == 'MessageBoxW':
        state['messages'].append(wide(a1))
        return 1
    if name == 'TerminateProcess':
        state['exit'] = True
        vm.emu_stop()
        return 1
    if name == 'GetDeviceCaps':
        return 16
    if name == 'PeekMessageW':
        return 0
    if name in ('CloseHandle', 'FlushFileBuffers', 'RegisterClassW', 'ShowWindow', 'UpdateWindow', 'SetForegroundWindow',
                'DestroyWindow', 'TranslateMessage', 'DispatchMessageW', 'ReleaseDC', 'GetModuleHandleW', 'GetDC', 'CreateWindowExW', 'BeginPaint', 'EndPaint'):
        return 0x44
    raise AssertionError('Unexpected import ' + name)


def hook(machine, address, size, user):
    name = imports[address]
    calls[name] = calls.get(name, 0) + 1
    sp = vm.reg_read(UC_MIPS_REG_SP)
    state['low_sp'] = min(state['low_sp'], sp)
    result = call(name, *(vm.reg_read(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)), sp)
    low, high = result if isinstance(result, tuple) else (result & 0xffffffff, 0)
    vm.reg_write(UC_MIPS_REG_V0, low)
    vm.reg_write(UC_MIPS_REG_V1, high)
    vm.reg_write(UC_MIPS_REG_PC, vm.reg_read(UC_MIPS_REG_RA))


last_blocks = deque(maxlen=12)
if '--trace' in sys.argv:
    vm.hook_add(UC_HOOK_BLOCK, lambda machine, address, size, user: last_blocks.append(address))
vm.hook_add(UC_HOOK_CODE, hook, begin=STUBS, end=STUBS + 0xffff)
vm.reg_write(UC_MIPS_REG_SP, STACK_TOP)
try:
    vm.emu_start(0x10000 + pe.OPTIONAL_HEADER.AddressOfEntryPoint, 0)
except UcError as error:
    print('FAULT', error, 'pc', hex(vm.reg_read(UC_MIPS_REG_PC)), 'ra', hex(vm.reg_read(UC_MIPS_REG_RA)), 'blocks', [hex(a) for a in last_blocks])

report = ''.join(data.decode('ascii', 'replace') for path, data in files.items() if 'OpenH264-report' in path)
(out / 'report.txt').write_text(report, newline='')
print(report)
print('messages:', state['messages'], '| exited:', state['exit'], '| screens:', state['shows'])
if state['screen']:
    bits, data = state['screen']
    rows = bytearray()
    for line in range(480):
        y = 479 - line     # bottom-up DIB
        rows.append(0)
        for x in range(800):
            if bits == 16:
                value = struct.unpack_from('<H', data, (y * 800 + x) * 2)[0]
                rows += bytes(((value >> 11) << 3, ((value >> 5) & 63) << 2, (value & 31) << 3))
            else:
                rows += bytes((data[y * 800 + x],)) * 3
    chunk = lambda kind, body: struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body))
    (out / 'screen.png').write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 800, 480, 8, 2, 0, 0, 0))
                                     + chunk(b'IDAT', zlib.compress(bytes(rows))) + chunk(b'IEND', b''))
ok = state['exit'] and 'identical to PC 24' in report and state['shows'] and report.rstrip().endswith('end')
print('heap peak MiB', (state['heap'] - HEAP) / (1 << 20))
print('RESULT', 'PASS' if ok else 'FAIL')
sys.exit(0 if ok else 1)
