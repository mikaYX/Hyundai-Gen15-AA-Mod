"""Build the isolated V3 decoder from an already reconstructed GEN15 filter."""
from pathlib import Path
import zlib,pefile,shutil
root=Path('build')
out=root/'IX35Video3'
out.mkdir(exist_ok=True)
original=(root/'decoder2/original.dll').read_bytes()
assert len(original)==1074176 and zlib.crc32(original)==0x4c5f1a88
h=2166136261
for x in original:h=((h^x)*16777619)&0xffffffff
assert h==0xe164ae60
pe=pefile.PE(data=original)
assert next(e.address for e in pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name==b'DllGetClassObject')==0x99ec8
off=pe.get_offset_from_rva(0x7e190)
assert original[off:off+4]==bytes.fromhex('42000b24')
modified=original[:off]+b'\x64'+original[off+1:]
(out/'IX35Dec3.dll').write_bytes(modified)
shutil.copyfile(root/'IX35Video3.exe',out/'IX35Video3.exe')
for i in range(1,8):
 f=f'test{i}.haa'
 shutil.copyfile(root/'IX35Video2'/f,out/f)
print('Filter verified, single changed byte at',hex(off))
