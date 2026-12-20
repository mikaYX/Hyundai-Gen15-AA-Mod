"""Compare CABAC and CAVLC with the same fixed V9 picture and slice layouts."""
from pathlib import Path
import csv
import shutil
import struct
import sys

from PIL import Image

import ix35_video8 as video
from ix35_video9 import HEIGHT, WIDTH, read_map, source
from ix35_video import frames

V9 = Path('build/IX35Video9')
V10 = Path('build/IX35Video10')

def load_idr(path):
    data = path.read_bytes()
    assert struct.unpack_from('<4s4I',data) == (b'HAA1',800,480,15,120)
    out = []
    offset = 20
    for _ in range(120):
        size,flag = struct.unpack_from('<II',data,offset)
        assert flag == 1 and 0 < size <= 262144
        offset += 8
        out.append(data[offset:offset+size])
        offset += size
    assert offset == len(data)
    return out

def main(exe):
    V10.mkdir(exist_ok=True)
    video.V8 = V10
    for name in ('IX35Dec3.dll','test1.haa'):
        shutil.copyfile(V9/name,V10/name)
    texture = Image.frombytes('RGB',(WIDTH,HEIGHT),next(iter(frames(False))))
    picture = source(texture.crop((0,160,WIDTH,368)),15)
    records = []
    for number,slices,cabac in [(2,4,1),(4,4,0),(6,1,0)]:
        if cabac:
            off,on = [load_idr(V9/f'test{i}.haa') for i in (6,7)]
        else:
            raw_off,_ = video.encode(picture,slices,0,cabac)
            on,percent = video.encode(picture,slices,1,cabac)
            off = video.harmonize(raw_off,on,cabac)
            assert video.pixels(raw_off) == video.pixels(off)
            print(f'V10 pair {number}/{number+1}: {percent}% intra 8x8 in the enabled clip')
        for test,units,use8 in [(number,off,0),(number+1,on,1)]:
            starts = video.check(test,units,slices,use8,cabac)
            assert len(video.pixels(units)) == 120
            grid = read_map(exe,units)
            any_8x8 = False
            for start,end in zip(starts,starts[1:]+[1500]):
                positions = [[i for i in range(start,end) if g[i] == 56] for g in grid]
                first = [p[0] for p in positions if p]
                any_8x8 |= bool(first)
                records.append((test,'CABAC' if cabac else 'CAVLC',start,end-1,
                                len(first),min(first,default=-1),max(first,default=-1),
                                min(map(len,positions)),max(map(len,positions))))
            assert any_8x8 == bool(use8)
    with (V10/'PREMIERS-8X8.csv').open('w',newline='',encoding='ascii') as f:
        writer=csv.writer(f)
        writer.writerow(['test','entropy','first_mb','last_mb','frames_with_8x8',
                         'first_8x8_min','first_8x8_max','min_count','max_count'])
        writer.writerows(records)

if __name__ == '__main__':
    main(sys.argv[1])
