from pathlib import Path
import struct,json,pefile,sys
from unicorn import *
from unicorn.mips_const import *
sys.path.insert(0,'radio/player')
from build_exe import elf_read
carplay='--carplay-clip' in sys.argv
v13='--v13' in sys.argv
v12=v13 or '--v12' in sys.argv
v11=v12 or '--v11' in sys.argv
v10=v11 or '--v10' in sys.argv
v9=v10 or '--v9' in sys.argv
v8=v9 or '--v8' in sys.argv
v7=v8 or '--v7' in sys.argv
v6=v7 or '--v6' in sys.argv
v5=v6 or '--v5' in sys.argv
v4=v5 or '--v4' in sys.argv
v3=v4 or '--v3' in sys.argv
v2=v3 or '--v2' in sys.argv
stem='build/IX35Video'+('13' if v13 else '12' if v12 else '11' if v11 else '10' if v10 else '9' if v9 else '8' if v8 else '7' if v7 else '6' if v6 else '5' if v5 else '4' if v4 else '3' if v3 else '2' if v2 else '')
if carplay:stem='build/CarPlayPrototype/IX35CarPlayClip'
count=1 if carplay else 2 if v12 else 7 if v2 else 4
p=pefile.PE(stem+'.exe')
sym=elf_read(Path(stem+'.elf'))[-1]
names=json.load(open('radio/player/coredll_exports.json'))
def run(case,clip=None):
 u=Uc(UC_ARCH_MIPS,UC_MODE_MIPS32|UC_MODE_LITTLE_ENDIAN)
 u.mem_map(0x10000,0x900000)
 u.mem_write(0x10000,p.get_memory_mapped_image())
 u.reg_write(UC_MIPS_REG_SP,0x800000)
 u.reg_write(UC_MIPS_REG_RA,0x700000)
 def put(a,v):u.mem_write(a,struct.pack('<I',v))
 def wide(a):return bytes(u.mem_read(a,512)).decode('utf-16le',errors='replace').split(chr(0))[0]
 def string(a,t):u.mem_write(a,(t+chr(0)).encode('utf-16le'))
 calls={};cmds=[];logs=[];exits=[];paths=[]
 for i,item in enumerate(p.DIRECTORY_ENTRY_IMPORT[0].imports):
  addr=0x600000+16*i
  calls[addr]=names[str(item.ordinal)]
  put(item.address,addr);put(addr,0x03e00008)
 def hook(u,addr,size,user):
  if addr not in calls:return
  name=calls[addr]
  sp=u.reg_read(UC_MIPS_REG_SP)
  a,b,c,d=[u.reg_read(UC_MIPS_REG_A0+i) for i in range(4)]
  ret=1
  if name=='GetModuleFileNameW':
   exe=r'\MD\IX35Diag\Video\IX35Video.exe';string(b,exe);ret=len(exe)
  elif name=='GetCommandLineW':
   ret=0x710000;string(ret,('/ixv011' if carplay else '/ixv012' if v12 else '/ixv013') if case=='child' else '')
  elif name=='GetFileAttributesW':ret=0xffffffff if case=='missing' else 0
  elif name=='CreateFileW':
   paths.append(wide(a) if a else '')
   if case=='repeat' and len(paths)==1:ret=0xffffffff
  elif name=='GetLastError':ret=80
  elif name=='MessageBoxW':ret=7 if case=='cancel' or (case=='black' and cmds) or (case=='mixed' and len(cmds)==2 and 'Lancer le test suivant' not in wide(b)) or (case=='high' and 3<=len(cmds)<=6 and 'Lancer le test suivant' not in wide(b)) else 6
  elif name=='CreateProcessW':
   cmds.append(wide(b));pi=int.from_bytes(u.mem_read(sp+36,4),'little');put(pi,44);put(pi+4,45)
  elif name=='WaitForSingleObject':ret=258 if case=='timeout' else 0
  elif name=='GetExitCodeProcess':put(b,3 if case=='fail' else 0)
  elif name=='WriteFile':logs.append(bytes(u.mem_read(b,c)).decode('utf-16le'));put(d,c)
  elif name=='ReadFile':u.mem_write(b,clip);put(d,len(clip))
  elif name=='memcpy':u.mem_write(a,bytes(u.mem_read(b,c)));ret=a
  elif name=='InterlockedIncrement':
   ret=1+int.from_bytes(u.mem_read(a,4),'little')
   put(a,ret)
  elif name=='SetLastError':pass
  elif name=='FakeQuery':
   if v13:
    assert a in (0x010d3200,0x010d4000,0x010d4100) and c==28
    if a==0x010d4100:
     ret=0
    else:
     u.mem_write(b,struct.pack('<7I',a&~0xfff,0x010d0000,4,0x1000,0x1000,
                                0x304 if a==0x010d4000 else 0x204,0x20000))
     ret=28
   else:
    assert 0x740000<=a<0x743000 and c==28
    u.mem_write(b,struct.pack('<7I',0x740000,0x740000,4,0x3000,0x1000,0x104 if a==0x742000 else 4,0x20000))
    ret=28
  elif name=='FakePool':
   assert b==0x220404 and d==32
   mapping=(0x010d0000,0x36000000,0x02000000) if v13 else (0x36000000,0x740000,0x3000)
   u.mem_write(c,struct.pack('<8I',0,*mapping,0,0,0,0))
  elif name=='FakeMPE':assert b==0x232010
  elif name=='FakeBSA':
   assert b==0x23200c and d==144
   for j,x in enumerate([128,0,0,0,11,12,13,99]):put(c+104+j*4,x)
  elif name=='RegisterClassW':ret=0
  elif name=='TerminateProcess' and a==0x42:exits.append(b);u.emu_stop()
  elif name not in ['FlushFileBuffers','CloseHandle','TerminateProcess','GetModuleHandleW']:raise ValueError(name)
  u.reg_write(UC_MIPS_REG_V0,ret)
 u.hook_add(UC_HOOK_CODE,hook,begin=0x600000,end=0x601000)
 if case=='bsa':
  calls[0x600f00]='FakeBSA'
  put(0x600f00,0x03e00008)
  put(sym['original_decoder_dio'][0],0x600f00)
  put(sym['filter_codes'][0],0x720000)
  put(0x720000,32)
  put(0x720004,39)
  if v11:
   calls[0x600f10]='FakeQuery'
   put(0x600f10,0x03e00008)
   put(sym['query_memory'][0],0x600f10)
   put(sym['mae_base'][0],0x700000-0x3bc0)
   calls[0x600f00]='FakePool'
   for i,val in enumerate([77,0x220404,0x731000,32]):
    u.reg_write(UC_MIPS_REG_A0+i,val)
   u.emu_start(sym['decoder_dio'][0],0x700000,count=10000)
   assert int.from_bytes(u.mem_read(sym['mae_size'][0],4),'little')==(0x02000000 if v13 else 0x3000)
   calls[0x600f00]='FakeBSA'
   u.reg_write(UC_MIPS_REG_RA,0x700000)
   put(0x730024,0x36000000);put(0x730028,4)
   put(0x73002c,0x35fffffc);put(0x730030,4)
   put(0x730048,0x36002fff)
   if v12:
    put(0x730024,0x740000)
    put(0x73002c,0x36000000)
    put(0x730048,0x742fff)
    put(0x730054,0x742000)
   if v13:
    u.mem_map(0x010d3000,0x1000)
    put(0x730024,0x36003200);put(0x73002c,0x010d3200)
    put(0x730048,0x37ffffff);put(0x730054,0x36004000)
    put(0x730058,0x36004100)
    u.mem_write(0x010d3200,b'ABCD')
   else:
    u.mem_write(0x740000,b'ABCD')
  put(0x730068,7)
  if v6:put(sym["video_source_au"][0],31)
  for i,val in enumerate([1,0x23200c,0x730000,144]):
   u.reg_write(UC_MIPS_REG_A0+i,val)
  u.emu_start(sym['decoder_dio'][0],0x700000,count=10000)
  assert u.reg_read(UC_MIPS_REG_V0)==1
  assert struct.unpack('<9I',u.mem_read(sym['samples'][0],36))==(1+int(v11),7,128,11,12,13,99,32,39)
  if v6:
   assert struct.unpack('<I',u.mem_read(sym['samples'][0]+36,4))[0]==31
  if v10:
   assert struct.unpack('<73I',u.mem_read(sym['bsa_requests'][0],292))[0]==1+int(v11)
   assert int.from_bytes(u.mem_read(sym['bsa_requests'][0]+(1+26)*4,4),'little')==7
   assert int.from_bytes(u.mem_read(sym['bsa_requests'][0]+(37+26)*4,4),'little')==128
  if v11:
   windows=sym['bsa_requests'][0]+292
   if v13:
    assert struct.unpack('<4I',u.mem_read(windows,16))==(0x24,0x36003200,4,0xd31646fd)
    assert struct.unpack('<4I',u.mem_read(windows+176,16))==(0x2c,0x010d3200,4,0xd31646fd)
    details=lambda i:struct.unpack('<8I',u.mem_read(windows+i*176+144,32))
    assert details(0)==(6,0x010d3200,28,0,0x010d3000,0x1000,0x1000,0x204)
    assert details(1)[0]==5 and details(2)[0]==2 and details(3)[0]==3
    assert details(4)==(4,0x010d4000,28,0,0x010d4000,0x1000,0x1000,0x304)
    assert details(5)==(4,0x010d4100,0,80,0,0,0,0)
   elif v12:
    assert struct.unpack('<4I',u.mem_read(windows,16))==(0x24,0x740000,4,0xd31646fd)
    assert struct.unpack('<4I',u.mem_read(windows+148,16))==(0x2c,0x36000000,4,0xd31646fd)
    assert [int.from_bytes(u.mem_read(windows+i*148+144,4),'little') for i in range(6)]==[5,6,2,3,4,2]
   else:
    assert struct.unpack('<4I',u.mem_read(windows,16))==(0x24,0x36000000,4,0xd31646fd)
    assert struct.unpack('<3I',u.mem_read(windows+144,12))==(0x2c,0x35fffffc,0)
    assert struct.unpack('<3I',u.mem_read(windows+3*144,12))==(0x48,0x36002fff,0)
   assert bytes(u.mem_read(windows+16,4))==b'ABCD'
  if v6:
   calls[0x600f00]='FakeMPE'
   put(sym['video_source_au'][0],32)
   u.reg_write(UC_MIPS_REG_RA,0x700000)
   for i,val in enumerate([1,0x232010,0x730000,0]):
    u.reg_write(UC_MIPS_REG_A0+i,val)
   u.emu_start(sym['decoder_dio'][0],0x700000,count=10000)
   assert struct.unpack('<2I',u.mem_read(sym['mpe_samples'][0],8))==(2+int(v11),32)
  if v8:
   calls[0x600f00]='FakeBSA'
   put(sym['bsa_calls'][0],479)
   put(sym['video_source_au'][0],120)
   put(0x730068,7)
   u.reg_write(UC_MIPS_REG_RA,0x700000)
   for i,val in enumerate([1,0x23200c,0x730000,144]):
    u.reg_write(UC_MIPS_REG_A0+i,val)
   u.emu_start(sym['decoder_dio'][0],0x700000,count=10000)
   slot=sym['samples'][0]+479*40
   assert struct.unpack('<10I',u.mem_read(slot,40))==(3+int(v11),7,128,11,12,13,99,32,39,120)
  return
 u.emu_start(sym['raw_load'][0] if clip else 0x10000+p.OPTIONAL_HEADER.AddressOfEntryPoint,0x700000,count=1000000)
 if clip:return u.reg_read(UC_MIPS_REG_V0)
 assert exits,(hex(u.reg_read(UC_MIPS_REG_PC)),cmds[:8],paths[:4],logs[-3:])
 print(case,exits,cmds,paths)
 return cmds,''.join(logs),paths
if v5:run('bsa')
for j in range(1,count+1):
 clip=(Path(stem).parent/'carplay.haa' if carplay else Path(f'{stem}/test{j}.haa')).read_bytes()
 assert run('clip',clip)==1 and run('clip',clip[:-1])==0
for case in ['success','repeat','black','fail','cancel','missing','timeout','child']:
 cmds,log,paths=run(case)
 if case in ['success','repeat']:
  assert cmds==['/ixv0'+('2' if case=='repeat' else '1')+str(i) for i in range(1,count+1)] and f'Clean tests {count}' in log
 elif case=='child':assert paths[0].endswith(('CarPV' if carplay else 'Vid13' if v13 else 'Vid12' if v12 else 'Vid11' if v11 else 'Vid10' if v10 else 'VidV9' if v9 else 'VidV8' if v8 else 'VidV7' if v7 else 'VidV6' if v6 else 'VidV5' if v5 else 'VidV4' if v4 else 'VidV3' if v3 else 'VidV2' if v2 else 'Video')+('-01-1.txt' if carplay else '-01-2.txt' if v12 else '-01-3.txt')) and 'RegisterClass error' in log
 elif case in ['cancel','missing']:assert not cmds and not paths
 else:assert len(cmds)==1 and 'Clean tests 0' in log
if v12:
 cmds,log,paths=run('mixed')
 assert len(cmds)==2 and 'Clean tests 1' in log and 'Reached end 1' in log and 'Partial still picture (6 yes, 7 no) 7' in log
elif v2:
 cmds,log,paths=run('high')
 assert len(cmds)==7 and 'Clean tests 3' in log and 'Reached end 1' in log and log.count('Partial still picture (6 yes, 7 no) 7' if v9 else 'Visible (6 yes, 7 no) 7')==4
print('OK')
