"""Reconstruct the bytes prepared for BSA from a V13 HAA clip on the PC."""
import argparse
import hashlib
from pathlib import Path
import re
import struct
import subprocess as sp

from unicorn import Uc, UC_ARCH_MIPS, UC_MODE_MIPS32, UC_MODE_LITTLE_ENDIAN, UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A3, UC_MIPS_REG_PC, UC_MIPS_REG_RA, UC_MIPS_REG_SP, UC_MIPS_REG_V0
from ix35_video import ff

BASE = 0x41a20000
BIT_READER = 0x41b23460
PREPARE = 0x41a9080c
RECORD = 0x41a27458

def read_units(path, count):
    data = path.read_bytes()
    assert struct.unpack_from('<4s4I',data)==(b'HAA1',800,480,15,120)
    units = []
    pos = 20
    for _ in range(count):
        size,key = struct.unpack_from('<II',data,pos)
        assert key==1 and 0<size<=262144 and pos+8+size<=len(data)
        units.append(data[pos+8:pos+8+size])
        pos += 8+size
    return units

def header_positions(units):
    proc = sp.run([ff,'-v','info','-f','h264','-i','-','-c','copy',
                   '-bsf:v','trace_headers','-f','null','-'],
                  input=b''.join(units),capture_output=True,check=True)
    packets = re.split(rb'\[trace_headers[^\]]*\] Packet:',proc.stderr)[1:]
    assert len(packets)==len(units)
    for packet in packets:
        _,header = packet.split(b'Slice Header')
        fields = re.findall(rb'\]\s+(\d+)\s+(\w+)\s+([01]+)\s+=',header)
        pos,name,bits = fields[-1]
        assert name==b'slice_beta_offset_div2'
        yield int(pos)+len(bits)

def reconstruct(module, nalu, bit_end, annex_b_tail=False):
    """Run the original packing instructions from a reconstructed reader state."""
    u = Uc(UC_ARCH_MIPS,UC_MODE_MIPS32|UC_MODE_LITTLE_ENDIAN)
    u.mem_map(BASE,(len(module)+4095)//4096*4096)
    u.mem_write(BASE,module)
    u.mem_map(0x700000,0x50000)
    u.mem_write(BIT_READER,bytes(0x70))
    inp,out,ctx = 0x710000,0x720000,0x730000
    tail = nalu[(bit_end+7)//8:]
    if annex_b_tail:
        tail += b'\x00\x00\x00\x01\x09'
    u.mem_write(inp,tail)

    def put(addr,value):
        u.mem_write(addr,struct.pack('<I',value))

    bits = (-bit_end)%8
    if bits:
        put(BIT_READER,bits)
        put(BIT_READER+4,(nalu[bit_end//8]&((1<<bits)-1))<<(32-bits))
    put(BIT_READER+8,inp)
    put(BIT_READER+12,len(tail))
    put(BIT_READER+0x24,0x700100)
    put(BIT_READER+0x40,0x0201 if annex_b_tail else 1)
    put(ctx+0x28,out)
    result = []

    def hook(uc,pc,_size,_user):
        if pc==RECORD:
            size=uc.reg_read(UC_MIPS_REG_A3)
            assert 0<size<0x10000
            result.append(bytes(uc.mem_read(out,size)))
            uc.emu_stop()
        else:
            uc.reg_write(UC_MIPS_REG_V0,0)
            uc.reg_write(UC_MIPS_REG_PC,uc.reg_read(UC_MIPS_REG_RA))

    for pc in (RECORD,0x700100):
        u.hook_add(UC_HOOK_CODE,hook,begin=pc,end=pc)
    for reg,value in [(UC_MIPS_REG_SP,0x749000),(UC_MIPS_REG_RA,0x700000),(UC_MIPS_REG_A0,ctx)]:
        u.reg_write(reg,value)
    u.emu_start(PREPARE,0x700000,count=1000000)
    payload, = result
    return payload

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('module',type=Path,help='RVA-mapped DecodeFilter image')
    parser.add_argument('clip',type=Path)
    parser.add_argument('report',type=Path)
    args = parser.parse_args()
    module = args.module.read_bytes()
    report = args.report.read_text(encoding='utf-16')
    records = {}
    for line in re.findall(r'^BSA window (\d[^\n]+)',report,re.M):
        parts = line.split(',')
        call,offset,n = map(int,(parts[0],parts[1],parts[3]))
        assert n and len(parts)==14
        records.setdefault(call,{})[offset] = bytes.fromhex(parts[-1])
    units = read_units(args.clip,len(records))
    deltas = []
    for i,(unit,end,(call,windows)) in enumerate(zip(units,header_positions(units),records.items()),1):
        slice_nal, = [n for n in re.split(rb'\x00\x00(?:\x00)?\x01',unit)[1:] if n[0]&31==5]
        address,length = struct.unpack_from('<II',windows[0x58])
        assert length>>31==1
        length &= 0x7fffffff
        params = windows[0x2c]
        pad = struct.unpack_from('<H',params,4)[0]
        bit_count = struct.unpack_from('<I',params,8)[0]
        payload = reconstruct(module,slice_nal,end)
        annex_payload = reconstruct(module,slice_nal,end,True)
        assert pad==end%8
        deltas.append((length-len(payload),length-len(annex_payload)))
        print(i,call,f'0x{address:08X}',end,pad,bit_count,length,len(payload),len(annex_payload),
              f'{payload[:8].hex()} {hashlib.sha256(payload).hexdigest()[:16]}')
    print('descriptor minus reconstructed, plain and Annex B:',sorted(set(deltas)))

if __name__=='__main__':
    main()
