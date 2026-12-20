"""V4: PPS extension absent, explicit 0, explicit 1 on identical I16x16 slices."""
from pathlib import Path
import re, struct, subprocess as sp, hashlib, shutil
from ix35_video import frames, ff
from ix35_video2 import high, unpack
out=Path('build/IX35Video4')
out.mkdir(exist_ok=True)
old=Path('build/IX35Video3')
if __name__=="__main__":shutil.copyfile(old/'IX35Dec3.dll',out/'IX35Dec3.dll')

def encode(use8):
    cmd=[ff,'-hide_banner','-f','rawvideo','-pix_fmt','rgb24','-s','800x480','-r','15','-i','-',
         '-pix_fmt','yuv420p','-c:v','libx264','-preset','medium' if use8 else 'ultrafast',
         '-threads','2','-profile:v','high','-level:v','3.0','-bf','0','-refs','1','-g','1','-crf','20',
         '-x264-params',f'aud=1:scenecut=0:repeat-headers=1:cabac=1:8x8dct={int(use8)}','-f','h264','-']
    p=sp.run(cmd,input=b''.join(frames(False)),capture_output=True,check=True)
    stats=p.stderr.decode(errors='replace')
    print([x for x in stats.splitlines() if 'mb I ' in x or '8x8 transform' in x])
    if use8:
        assert re.search(r'8x8 transform intra:[1-9]',stats)
    else:
        assert 'I16..4: 100.0%  0.0%  0.0%' in stats
    units=re.split(rb'(?=\x00\x00\x00\x01\x09)',p.stdout)[1:]
    assert len(units)==120 and b''.join(units)==p.stdout
    return units if use8 else high(units)

def pps(units,flag):
    # ee06f2: 22 syntax bits, chroma_qp_index_offset=0, stop bit, padding.
    # Append transform flag, no scaling matrix, se(0), stop bit and padding.
    src=bytes.fromhex('00000168ee06f2')
    dst=bytes.fromhex('00000168ee06')+bytes([0xf0|(flag<<1),0xc0])
    assert all(x.count(src+b'\0\0')==1 for x in units)
    return [x.replace(src,dst,1) for x in units]

def check(j,units,tx,period=1):
    assert len(units)==120
    blob=struct.pack('<4s4I',b'HAA1',800,480,15,120)
    for i,u in enumerate(units):
        types=[n[0]&31 for n in re.split(rb'\x00\x00(?:\x00)?\x01',u)[1:]]
        assert (5 in types)==(i%period==0) and 0<len(u)<=262144
        blob+=struct.pack('<II',len(u),int(i%period==0))+u
    assert len(blob)<3145728
    data=b''.join(units)
    trace=sp.run([ff,'-v','info','-f','h264','-i','-','-c','copy','-bsf:v','trace_headers','-f','null','-'],
                 input=data,capture_output=True,check=True).stderr
    for field,val in [('entropy_coding_mode_flag',1),('transform_8x8_mode_flag',tx),('level_idc',30),('profile_idc',77 if j in (1,7) else 100)]:
        vals=re.findall(field.encode()+rb'\s+[01]+\s+= (\d+)',trace)
        if val is None:assert not vals
        else:assert len(vals)>=120//period and set(map(int,vals))=={val},(field,vals[:4])
    raw=sp.run([ff,'-v','error','-xerror','-f','h264','-i','-','-f','rawvideo','-pix_fmt','yuv420p','-'],
        input=data,stdout=sp.PIPE,check=True).stdout
    assert len(raw)==120*800*480*3//2
    digest=hashlib.sha256(raw).hexdigest()
    print(j,len(blob),digest[:16])
    (out/f'test{j}.haa').write_bytes(blob)
    return digest

if __name__=="__main__":
    main=unpack((old/'test1.haa').read_bytes())
    control=check(1,main,None,30)
    simple=encode(False)
    off,on=pps(simple,0),pps(simple,1)
    for a,b in zip(off,on):
        assert len(a)==len(b) and [x^y for x,y in zip(a,b) if x!=y]==[2]
    hashes=[check(2,simple,None),check(3,off,0),check(4,on,1)]
    assert len(set(hashes))==1
    check(5,encode(True),1)
    check(6,unpack((old/'test6.haa').read_bytes()),1,30)
    assert check(7,main,None,30)==control
