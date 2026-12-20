"""Build V7 from the two validated V5 GOP-30 streams."""
from pathlib import Path
import re
import shutil
import struct
import subprocess as sp

from ix35_video2 import unpack
from ix35_video import ff

V5 = Path('build/IX35Video5')
V7 = Path('build/IX35Video7')
START = b'\x00\x00\x01'

def split_nals(unit):
    assert unit.startswith(b'\0' + START)
    return re.split(rb'\x00\x00(?:\x00)?\x01', unit)[1:]

def matching_nal(unit, kind):
    (nal,) = [n for n in split_nals(unit) if n[0] & 31 == kind]
    return nal

def build_units(off, on, first, end):
    pps = [matching_nal(src[0], 8) for src in (off, on)]
    out = []
    for i in range(120):
        use_8x8_series = first <= i < end
        src = on if use_8x8_series else off
        nals = split_nals(src[i])
        if i % 30:
            assert [n[0] & 31 for n in nals] == [9, 1]
            # Repeat the matching PPS before each P slice in every mixed
            # sequence and in the control. Keep the slice bytes intact.
            nals.insert(1, pps[use_8x8_series])
        else:
            assert matching_nal(src[i], 8) == pps[use_8x8_series]
        out.append(b'\0' + START + START.join(nals))
    return out

def inspect(units, first, end):
    data = b''.join(units)
    trace = sp.run([ff, '-v', 'info', '-f', 'h264', '-i', '-', '-c', 'copy',
                    '-bsf:v', 'trace_headers', '-f', 'null', '-'],
                   input=data, capture_output=True, check=True).stderr
    # Extradata may be reported before the first packet. Each packet then
    # carries exactly one PPS and one IDR or P slice.
    packets = re.split(rb'\[trace_headers[^\]]*\] Packet:', trace)[1:]
    assert len(packets) == 120
    for i, packet in enumerate(packets):
        def field(name):
            (value,) = re.findall(rb'\b'+name+rb'\s+[01]+\s+= (\d+)', packet)
            return int(value)
        assert field(b'transform_8x8_mode_flag') == (first <= i < end)
        assert field(b'frame_num') == i % 30 % 16
        assert field(b'slice_type') % 5 == (2 if i % 30 == 0 else 0)
    proc = sp.run([ff, '-v', 'error', '-xerror', '-f', 'h264', '-i', '-',
                   '-f', 'framemd5', '-'], input=data, capture_output=True, check=True)
    hashes = [l.rsplit(b',',1)[1].strip() for l in proc.stdout.splitlines()
              if l and not l.startswith(b'#')]
    assert len(hashes) == 120
    return hashes

def pack(number, units):
    data = bytearray(struct.pack('<4s4I', b'HAA1', 800, 480, 15, 120))
    for i, au in enumerate(units):
        assert 0 < len(au) <= 262144
        data += struct.pack('<II', len(au), int(i % 30 == 0)) + au
    assert len(data) < 3145728
    (V7 / f'test{number}.haa').write_bytes(data)

def main():
    V7.mkdir(exist_ok=True)
    shutil.copyfile(V5 / 'IX35Dec3.dll', V7 / 'IX35Dec3.dll')
    off = unpack((V5 / 'test5.haa').read_bytes())
    on = unpack((V5 / 'test6.haa').read_bytes())
    assert all(matching_nal(off[i], 7) == matching_nal(on[i], 7) for i in range(0,120,30))
    sps = matching_nal(off[0], 7)
    assert sps[:4] == bytes((0x67, 100, 0, 30))
    off_pps, on_pps = (matching_nal(src[0], 8) for src in (off, on))
    assert off_pps.hex() == '68ef06cb02c0' and on_pps.hex() == '68ef06cb22c0'
    for number in (1, 7):
        shutil.copyfile(V5 / 'test1.haa', V7 / f'test{number}.haa')
    for number, first, end in [(2, 0, 0), (3, 0, 120), (4, 10, 11),
                               (5, 10, 16), (6, 0, 1)]:
        units = build_units(off, on, first, end)
        hashes = inspect(units, first, end)
        if number == 2:
            control = hashes
        elif number >= 4:
            next_idr = (end + 29) // 30 * 30
            assert hashes[:first] == control[:first]
            assert hashes[first:next_idr] != control[first:next_idr]
            assert hashes[next_idr:] == control[next_idr:]
        pack(number, units)
        print(f'test {number}: 120 images, 4 IDR, 116 P')

if __name__ == '__main__':
    main()
