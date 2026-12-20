"""Build fixed-content probes and map transform sizes with instrumented FFmpeg.

The host FFmpeg executable uses libavcodec's normal mb_type debug grid.
Its third character is '8' exactly when IS_8x8DCT(mb_type) is true.
Pass the path to that executable in WSL as the first argument.
"""
from pathlib import Path
import csv
import re
import shutil
import subprocess as sp
import sys

from PIL import Image

import ix35_video8 as video
from ix35_video import frames

V9 = Path('build/IX35Video9')
WIDTH, HEIGHT = 800, 480

def source(texture, row):
    picture = Image.new('RGB', (WIDTH, HEIGHT), '#0d1d32')
    y = row*16
    picture.paste(texture, (0,y))
    return picture.tobytes()*120

def read_map(exe, units):
    args = ['wsl.exe', '--exec', exe, '-hide_banner', '-nostdin',
            '-loglevel', 'debug', '-xerror', '-threads', '1', '-debug', 'mb_type',
            '-f', 'h264', '-i', 'pipe:0', '-f', 'null', '-']
    proc = sp.run(args, input=b''.join(units), capture_output=True, check=True)
    pattern = rb'^\[h264 @ [^\]]+\]\s+(\d+) ((?:[^\r\n]{3}){50})\r?$'
    rows = [(int(y), r) for y,r in re.findall(pattern, proc.stderr, re.M)]
    # Input probing can emit extra grids before the 120 decoded pictures.
    assert len(rows) >= 120*30 and len(rows)%30 == 0, len(rows)
    assert all(y == i%30*16 for i,(y,_) in enumerate(rows))
    grids = [b''.join(r[2::3] for _,r in rows[i:i+30])
             for i in range(0,len(rows),30)]
    return grids[-120:]

def main(exe):
    V9.mkdir(exist_ok=True)
    video.V8 = V9
    for name in ('IX35Dec3.dll', 'test1.haa'):
        shutil.copyfile(video.V5 / name, V9 / name)
    # Identical picture repeated throughout a test removes ambiguity from
    # source/decoder pipeline delays. The two bands move the textured content.
    texture = Image.frombytes('RGB', (WIDTH, HEIGHT), next(iter(frames(False))))
    texture = texture.crop((0,160,WIDTH,368))
    band = {row: source(texture,row) for row in (5,15)}
    results = []
    for number,slices,row in [(2,1,5),(4,1,15),(6,4,15)]:
        off,_ = video.encode(band[row],slices,0)
        on,_ = video.encode(band[row],slices,1)
        matched = video.harmonize(off,on)
        assert video.pixels(off) == video.pixels(matched)
        assert len(video.pixels(on)) == 120
        for test,units,use8 in [(number,matched,0),(number+1,on,1)]:
            starts = video.check(test,units,slices,use8)
            grid = read_map(exe,units)
            all_starts = []
            for start,end in zip(starts,starts[1:]+[1500]):
                positions = [[i for i in range(start,end) if g[i]==ord('8')] for g in grid]
                first = {p[0] if p else -1 for p in positions}
                assert len(first)==1,(test,start,sorted(first))
                idx = first.pop()
                assert use8 or idx==-1
                min_count = min(map(len,positions))
                max_count = max(map(len,positions))
                results.append((test,start,end-1,idx,min_count,max_count))
                all_starts.append(idx)
                print(results[-1])
            assert not use8 or any(n>=0 for n in all_starts)
    assert results[1][3] != results[3][3]
    with (V9/'PREMIERS-8X8.csv').open('w',newline='',encoding='ascii') as f:
        writer=csv.writer(f)
        writer.writerow(['test','first_mb','last_mb','first_8x8_or_minus1','min_count','max_count'])
        writer.writerows(results)

if __name__ == '__main__':
    main(sys.argv[1])
