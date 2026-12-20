"""Build V2 from the exact V1 control files, verify every decoded frame with FFmpeg."""
from pathlib import Path
import re, struct, subprocess as sp, hashlib
from ix35_video import frames, ff
out=Path('build/IX35Video2')
out.mkdir(exist_ok=True)
def unpack(blob):
    assert struct.unpack_from('<4s4I',blob)==(b'HAA1',800,480,15,120)
    pos=20
    units=[]
    for i in range(120):
        n,key=struct.unpack_from('<II',blob,pos)
        assert 0<n<=262144 and key==int(i%30==0)
        pos+=8
        units.append(blob[pos:pos+n])
        pos+=n
    assert pos==len(blob)<3145728
    return units
def reference(j):
    return unpack(Path(f'build/IX35Video/test{j}.haa').read_bytes())
def encode(detail):
    cmd=[ff,'-hide_banner','-f','rawvideo','-pix_fmt','rgb24','-s','800x480','-r','15','-i','-',
         '-pix_fmt','yuv420p','-c:v','libx264','-threads','2','-profile:v','main' if detail else 'high',
         '-level:v','3.0','-bf','0','-refs','1','-g','30','-crf','19','-maxrate','2M' if detail else '1M',
         '-bufsize','2M','-x264-params','aud=1:scenecut=0:repeat-headers=1:cabac='+str(int(detail)),'-f','h264','-']
    proc=sp.run(cmd,input=b''.join(frames(detail)),capture_output=True,check=True)
    if not detail:
        assert re.search(rb'8x8 transform intra:[1-9]',proc.stderr)
    return re.split(rb'(?=\x00\x00\x00\x01\x09)',proc.stdout)[1:]
def high_header(match):
    # Rebuild SPS after seq_parameter_set_id=0 with 4:2:0, 8 bit,
    # no transform bypass, no scaling matrix. Keep slice data and PPS unchanged.
    rbsp=match[2].replace(b'\x00\x00\x03',b'\x00\x00')
    assert rbsp[0] in (66,77) and rbsp[2]==30 and rbsp[3]&128
    bits=''.join(format(x,'08b') for x in rbsp[3:]).rstrip('0')
    bits=bits[0]+'0101100'+bits[1:]
    bits+='0'*(-len(bits)%8)
    raw=bytes([100,0,30])+int(bits,2).to_bytes(len(bits)//8,'big')
    escaped=bytearray()
    for x in raw:
        if escaped[-2:]==b'\0\0' and x<=3:escaped.append(3)
        escaped.append(x)
    return match[1]+escaped
def high(units):
    return [re.sub(rb'(\x00\x00\x01\x67)(.*?)(?=\x00\x00(?:\x00)?\x01)',high_header,u,flags=re.S) for u in units]
def verify(j,units,profile,cabac,tx):
    blob=struct.pack('<4s4I',b'HAA1',800,480,15,120)
    blob+=b''.join(struct.pack('<II',len(u),int(i%30==0))+u for i,u in enumerate(units))
    data=b''.join(unpack(blob))
    assert re.findall(rb'\x00\x00\x01\x67(.)',data,re.S)==[bytes([profile])]*4
    trace=sp.run([ff,'-v','info','-f','h264','-i','-','-c','copy','-bsf:v','trace_headers','-f','null','-'],
                 input=data,capture_output=True,check=True).stderr
    for field,val in [('entropy_coding_mode_flag',cabac),('transform_8x8_mode_flag',tx),('level_idc',30)]:
        vals=re.findall(field.encode()+rb'\s+[01]+\s+= (\d+)',trace)
        if field=='transform_8x8_mode_flag' and not tx and not vals:continue
        assert vals and set(map(int,vals))=={val},(field,vals[:3])
    raw=sp.run([ff,'-v','error','-xerror','-f','h264','-i','-','-f','rawvideo','-pix_fmt','yuv420p','-'],
               input=data,stdout=sp.PIPE,check=True).stdout
    assert len(raw)==120*800*480*3//2
    digest=hashlib.sha256(raw).hexdigest()
    print(j,profile,cabac,tx,len(data),digest[:16])
    if j:(out/f'test{j}.haa').write_bytes(blob)
    return digest
if __name__=='__main__':
    main=reference(2)
    base=reference(1)
    control=verify(1,main,77,1,0)
    verify(2,encode(True),77,1,0)
    assert verify(3,high(main),100,1,0)==control
    assert verify(4,high(base),100,0,0)==verify(0,base,66,0,0)
    verify(5,encode(False),100,0,1)
    verify(6,reference(3),100,1,1)
    assert verify(7,main,77,1,0)==control
