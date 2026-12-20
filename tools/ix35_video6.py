"""Build V6 using existing V5 IDR slices and constant High headers."""
from pathlib import Path
import re
import shutil
import struct
import subprocess as sp

import ix35_video4 as video
from ix35_video import ff

v5 = Path('build/IX35Video5')
video.out = Path('build/IX35Video6')
video.out.mkdir(exist_ok=True)

def idr_units(number):
    data = (v5 / f'test{number}.haa').read_bytes()
    assert struct.unpack_from('<4s4I', data) == (b'HAA1', 800, 480, 15, 120)
    offset = 20
    units = []
    for _ in range(120):
        size, key = struct.unpack_from('<II', data, offset)
        assert key == 1 and 0 < size <= 262144
        offset += 8
        units.append(data[offset:offset+size])
        offset += size
    assert offset == len(data)
    return units

def nal(unit, kind):
    (match,) = [n for n in re.split(rb'\x00\x00(?:\x00)?\x01', unit)[1:]
                if n[0] & 31 == kind]
    return match

def picture_hashes(units):
    proc = sp.run([ff, '-v', 'error', '-xerror', '-f', 'h264', '-i', '-',
                   '-f', 'framemd5', '-'], input=b''.join(units), capture_output=True, check=True)
    hashes = [line.split(b',')[-1].strip() for line in proc.stdout.splitlines()
              if line and not line.startswith(b'#')]
    assert len(hashes) == 120
    return hashes

def main():
    shutil.copyfile(v5 / 'IX35Dec3.dll', video.out / 'IX35Dec3.dll')
    reference = video.unpack((v5 / 'test1.haa').read_bytes())
    video.check(1, reference, None, 30)
    video.check(7, reference, None, 30)
    control, uses_8x8 = idr_units(2), idr_units(4)
    sps, pps = nal(uses_8x8[0], 7), nal(uses_8x8[0], 8)
    old_sps, old_pps = nal(control[0], 7), nal(control[0], 8)
    assert old_pps.hex() == '68ee06f2c0' and pps.hex() == '68ee06cb22c0'
    assert all(nal(u, 7) == old_sps and nal(u, 8) == old_pps for u in control)
    # The control uses only I16x16, so the 8x8 PPS flag does not change
    # slice syntax. Match the SPS and the PPS chroma QP offsets to test 4.
    control = [u.replace(old_sps, sps, 1).replace(old_pps, pps, 1) for u in control]
    assert [nal(u, 5) for u in control] == [nal(u, 5) for u in idr_units(2)]
    no8_hash, use8_hash = picture_hashes(control), picture_hashes(uses_8x8)
    for j, first, end in [(2, 0, 0), (3, 0, 120), (4, 30, 31), (5, 30, 60), (6, 0, 30)]:
        units = control[:first] + uses_8x8[first:end] + control[end:]
        assert all(nal(u, 7) == sps and nal(u, 8) == pps for u in units)
        video.check(j, units, 1)
        assert picture_hashes(units) == no8_hash[:first] + use8_hash[first:end] + no8_hash[end:]

if __name__ == '__main__':
    main()
