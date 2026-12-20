"""Build paired all-IDR tests with one, two or four slices per picture."""
from pathlib import Path
import re
import shutil
import struct
import subprocess as sp

from ix35_video import frames, ff

V5 = Path('build/IX35Video5')
V8 = Path('build/IX35Video8')
START = b'\x00\x00\x01'

def encode(source, slices, use8, cabac=1):
    command = [ff, '-hide_banner', '-f', 'rawvideo', '-pix_fmt', 'rgb24',
               '-s', '800x480', '-r', '15', '-i', '-', '-pix_fmt', 'yuv420p',
               '-c:v', 'libx264', '-preset', 'medium', '-threads', '2',
               '-profile:v', 'high', '-level:v', '3.0', '-bf', '0', '-refs', '1',
               '-g', '1', '-crf', '20', '-x264-params',
               f'aud=1:scenecut=0:repeat-headers=1:cabac={cabac}:8x8dct={use8}:slices={slices}',
               '-f', 'h264', '-']
    proc = sp.run(command, input=source, capture_output=True, check=True)
    stats = re.search(rb'8x8 transform intra:([0-9.]+)%', proc.stderr)
    assert bool(stats and float(stats[1]) > 0) == bool(use8)
    units = re.split(rb'(?=\x00\x00\x00\x01\x09)', proc.stdout)[1:]
    assert len(units) == 120 and b''.join(units) == proc.stdout
    return units, float(stats[1]) if stats else 0

def nals(unit):
    return re.split(rb'\x00\x00(?:\x00)?\x01', unit)[1:]

def nal(unit, kind):
    (header,) = [n for n in nals(unit) if n[0] & 31 == kind]
    return header

def harmonize(off, on, cabac=1):
    sps, pps = nal(off[0], 7), nal(off[0], 8)
    target_sps, target_pps = nal(on[0], 7), nal(on[0], 8)
    assert sps[1] == (77 if cabac else 66) and target_sps[1] == 100
    expected = bytes.fromhex('68ee06cb20' if cabac else '68ce06cb20')
    assert pps == expected and target_pps == expected[:-1] + bytes.fromhex('22c0'), (
        pps.hex(), target_pps.hex())
    fixed = pps[:-1] + bytes.fromhex('02c0')
    assert all(nal(u, 7) == sps and nal(u, 8) == pps for u in off)
    assert all(nal(u, 7) == target_sps and nal(u, 8) == target_pps for u in on)
    # Identical SPS and PPS fields apart from transform_8x8_mode_flag.
    return [u.replace(sps, target_sps, 1).replace(pps, fixed, 1) for u in off]

def pixels(units):
    proc = sp.run([ff, '-v', 'error', '-xerror', '-f', 'h264', '-i', '-',
                   '-f', 'framemd5', '-'], input=b''.join(units), capture_output=True, check=True)
    hashes = [l.rsplit(b',',1)[1].strip() for l in proc.stdout.splitlines()
              if l and not l.startswith(b'#')]
    assert len(hashes) == 120
    return hashes

def check(number, units, slices, use8, cabac=1):
    trace = sp.run([ff, '-v', 'info', '-f', 'h264', '-i', '-', '-c', 'copy',
                    '-bsf:v', 'trace_headers', '-f', 'null', '-'],
                   input=b''.join(units), capture_output=True, check=True).stderr
    packets = re.split(rb'\[trace_headers[^\]]*\] Packet:', trace)[1:]
    assert len(packets) == 120
    def fields(packet, name):
        return list(map(int, re.findall(rb'\b'+name+rb'\s+[01]+\s+= (\d+)', packet)))
    starts = fields(packets[0], b'first_mb_in_slice')
    assert len(starts) == slices and starts[0] == 0
    assert starts == sorted(set(starts)) and all(i % 50 == 0 and i < 1500 for i in starts)
    data = bytearray(struct.pack('<4s4I', b'HAA1', 800, 480, 15, 120))
    for unit, packet in zip(units, packets):
        types = [n[0]&31 for n in nals(unit)]
        assert types.count(5) == slices and 1 not in types
        assert fields(packet, b'first_mb_in_slice') == starts
        assert fields(packet, b'profile_idc') == [100]
        assert fields(packet, b'level_idc') == [30]
        assert fields(packet, b'entropy_coding_mode_flag') == [cabac]
        assert fields(packet, b'transform_8x8_mode_flag') == [use8]
        assert 0 < len(unit) <= 262144
        data += struct.pack('<II', len(unit), 1) + unit
    assert len(data) < 3145728
    (V8 / f'test{number}.haa').write_bytes(data)
    return starts

def main():
    V8.mkdir(exist_ok=True)
    for name in ('IX35Dec3.dll', 'test1.haa'):
        shutil.copyfile(V5 / name, V8 / name)
    source = b''.join(frames(False))
    for number, slices in [(2, 1), (4, 2), (6, 4)]:
        off, _ = encode(source, slices, 0)
        on, percent = encode(source, slices, 1)
        matched = harmonize(off, on)
        assert pixels(off) == pixels(matched)
        assert len(pixels(on)) == 120
        starts = check(number, matched, slices, 0)
        assert starts == check(number+1, on, slices, 1)
        print(f'tests {number}/{number+1}: first_mb={starts}, 8x8 intra={percent}%')

if __name__ == '__main__':
    main()
