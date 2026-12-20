"""Generate and round-trip the ix35 decoder probes. Requires Pillow and imageio-ffmpeg."""
from pathlib import Path
import struct, subprocess as sp, re, sys, math
from PIL import Image, ImageDraw, ImageFont
import imageio_ffmpeg
ff=imageio_ffmpeg.get_ffmpeg_exe()
font=lambda s:ImageFont.truetype("arialbd.ttf",s)
big,small=font(68),font(25)
def frames(detail):
    for i in range(120):
        img=Image.new("RGB",(800,480),"#0d1d32")
        d=ImageDraw.Draw(img)
        for x in range(0,800,40):d.line((x,180,x,355),fill="#213852")
        for y in range(180,356,35):d.line((0,y,800,y),fill="#213852")
        d.text((55,76),"IX35   /   VIDEO",fill="#58dfcb",font=small)
        d.text((55,113),"800 x 480    15 fps",fill="white",font=small)
        d.text((740,71),f"{i+1:03} / 120",anchor="ra",fill="white",font=big)
        if detail:
            for x in range(-32,815,16):
                for y in range(180,345,16):
                    a=x+i*5%32
                    d.rectangle((a,y,a+13,y+13),fill=('#498194' if (x+y)%32 else '#364773'))
        x=60+int(680*(1-abs(i%60-30)/30));y=267+int(48*math.sin(i*math.pi/15))
        d.ellipse((x-30,y-30,x+30,y+30),fill="#ff9846",outline="white",width=4)
        for j,c in enumerate(["#f43f63","#ff9846","#ffdd55","#58dfcb","#57a6ff","#b399ff"]):
            d.rectangle((52+116*j,370,163+116*j,398),fill=c)
        d.rectangle((52,416,744,428),fill="#314765")
        d.rectangle((52,416,52+692*(i+1)//120,428),fill="#58dfcb")
        yield img.tobytes()
if __name__=='__main__':
    out=Path(sys.argv[1])
    out.mkdir(parents=True,exist_ok=True)
    for j,prof in enumerate(['baseline','main','high','high']):
        args=[ff,'-hide_banner','-f','rawvideo','-pix_fmt','rgb24','-s','800x480','-r','15','-i','-','-pix_fmt','yuv420p','-c:v','libx264','-threads','2','-profile:v',prof,'-level:v','3.0','-bf','0','-refs','1','-g','30','-crf','19','-maxrate','2M' if j==3 else '1M','-bufsize','2M','-x264-params','aud=1:scenecut=0:repeat-headers=1','-f','h264','-']
        proc=sp.run(args,input=b''.join(frames(j==3)),capture_output=True,check=True)
        data=proc.stdout
        log=proc.stderr.decode(errors='replace')
        print([x for x in log.splitlines() if 'profile ' in x or '8x8 transform' in x or 'kb/s:' in x][-3:])
        assert 'level 3.0' in log
        if j>=2:assert re.search(r'8x8 transform intra:[1-9]',log)
        units=re.split(b'(?=\\x00\\x00\\x00\\x01\\x09)',data)[1:]
        assert len(units)==120 and b''.join(units)==data
        sps=re.search(b'\\x00\\x00\\x01\\x67(...)',data,re.S)[1]
        assert sps[0]==[66,77,100,100][j] and sps[2]==30
        path=out/('test%d.haa'%(j+1))
        with path.open('wb') as f:
            f.write(struct.pack('<4s4I',b'HAA1',800,480,15,120))
            for u in units:
                assert 0<len(u)<=262144
                f.write(struct.pack('<II',len(u),int(bool(re.search(rb'\x00\x00\x01[\x05\x25\x45\x65]',u))))+u)
        blob=path.read_bytes()
        assert len(blob)<3145728
        pos=20;decoded=[];keys=[]
        for i in range(120):
            n,key=struct.unpack_from('<II',blob,pos);pos+=8
            if key:keys.append(i)
            decoded.append(blob[pos:pos+n]);pos+=n
        assert keys==[0,30,60,90] and pos==len(blob)
        raw=sp.run([ff,'-v','error','-xerror','-f','h264','-i','-','-f','rawvideo','-pix_fmt','yuv420p','-'],input=b''.join(decoded),stdout=sp.PIPE,check=True).stdout
        assert len(raw)==120*800*480*3//2
        print(path,len(blob),sps.hex(),keys)
