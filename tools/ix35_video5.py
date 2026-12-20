"""Controlled pairs with fixed preset, source and GOP. Run from repository root."""
import ix35_video4 as v
from ix35_video import frames, ff
import subprocess as sp, re, shutil

def encode(period,tx):
    cmd=[ff,'-hide_banner','-f','rawvideo','-pix_fmt','rgb24','-s','800x480','-r','15','-i','-',
         '-pix_fmt','yuv420p','-c:v','libx264','-preset','medium',
         '-threads','2','-profile:v','high','-level:v','3.0','-bf','0','-refs','1','-g',str(period),'-crf','20',
         '-x264-params',f'aud=1:scenecut=0:repeat-headers=1:cabac=1:8x8dct={tx}','-f','h264','-']
    p=sp.run(cmd,input=source,capture_output=True,check=True)
    stats=p.stderr.decode(errors='replace')
    print([x for x in stats.splitlines() if 'mb I ' in x or '8x8 transform' in x])
    assert bool(re.search(r'8x8 transform intra:[1-9]',stats))==bool(tx)
    units=re.split(rb'(?=\x00\x00\x00\x01\x09)',p.stdout)[1:]
    assert len(units)==120 and b''.join(units)==p.stdout
    return units if tx else v.high(units)

def header(u,t):
    return next(n for n in re.split(rb'\x00\x00(?:\x00)?\x01',u)[1:] if n[0]&31==t)

old=v.out
v.out=old.with_name('IX35Video5')
v.out.mkdir(exist_ok=True)
shutil.copyfile(old/'IX35Dec3.dll',v.out/'IX35Dec3.dll')
main=v.unpack((old/'test1.haa').read_bytes())
v.check(1,main,None,30)
v.check(2,v.pps(v.encode(False),1),1)
source=b''.join(frames(False))
for j,g in [(3,1),(5,30)]:
    off,on=encode(g,0),encode(g,1)
    for t in (7,8):print(t,header(off[0],t).hex(),header(on[0],t).hex())
    # Match the native High SPS (including intra constraints and VUI).
    # In these two PPSs bit 0x20 is the original stop bit. Insert
    # transform=0, scaling_matrix=0 and the same second chroma offset.
    sps,pps=header(off[0],7),header(off[0],8)
    target=header(on[0],7)
    assert pps.hex() in ('68ee06cb20','68ef06cb20')
    assert header(on[0],8)==pps[:-1]+bytes.fromhex('22c0')
    fixed=pps[:-1]+bytes.fromhex('02c0')
    paired=off.copy()
    for i in range(0,120,g):
        assert header(off[i],7)==sps and header(on[i],7)==target
        assert header(off[i],8)==pps and header(on[i],8)==header(on[0],8)
        paired[i]=off[i].replace(sps,target,1).replace(pps,fixed,1)
        assert header(paired[i],7)==target and header(paired[i],8)==fixed
    original=v.check(j,off,None,g)
    normalized=v.check(j,paired,0,g)
    assert original==normalized
    v.check(j+1,on,1,g)
v.check(7,main,None,30)
