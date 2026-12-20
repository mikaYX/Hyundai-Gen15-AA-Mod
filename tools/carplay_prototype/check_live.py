"""Offline boundary test. Real PC sender into the compiled CE parser in MIPS emulation."""
from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager
from io import BytesIO
import json
from pathlib import Path
import socket
import struct
import sys
from threading import Event
from types import SimpleNamespace
from unittest.mock import patch

import pefile
from unicorn import Uc, UC_ARCH_MIPS, UC_MODE_MIPS32, UC_MODE_LITTLE_ENDIAN, UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_RA, UC_MIPS_REG_SP, UC_MIPS_REG_V0

from live_pc import HEADER, HELLO, HELLO_TOUCH, HELLO_AUDIO, HELLO_NAV, PCM_ROUTE, PCM_STATS, RECORD, ROOT, STATS, handle

sys.path.insert(0,str(ROOT/'radio/player'))
from build_exe import elf_read

class Radio:
    def __init__(self, kit='CarPlayLive-Kit', navigation=False):
        folder=ROOT/'build'/kit
        image=pefile.PE(str(folder/'IX35CarPlayLive.exe'))
        self.symbols=elf_read(folder/'IX35CarPlayLive.elf')[-1]
        self.u=Uc(UC_ARCH_MIPS,UC_MODE_MIPS32|UC_MODE_LITTLE_ENDIAN)
        self.u.mem_map(0x10000,0x990000)
        self.u.mem_write(0x10000,image.get_memory_mapped_image())
        self.mapping=0x500000
        self.pending=b''
        self.audio=[]
        self.navigation=navigation
        self.source_read=False
        self.nav_messages=[]
        self.put(self.addr('cp_live'),self.mapping)
        names=json.loads((ROOT/'radio/player/coredll_exports.json').read_text())
        imports={}
        for i,item in enumerate(image.DIRECTORY_ENTRY_IMPORT[0].imports):
            addr=0x780000+i*16
            imports[addr]=names[str(item.ordinal)]
            self.put(item.address,addr)
            self.put(addr,0x03e00008)

        def call(uc,addr,_size,_user):
            name=imports.get(addr)
            if name is None:return
            a,b,c=(uc.reg_read(r) for r in (UC_MIPS_REG_A0,UC_MIPS_REG_A1,UC_MIPS_REG_A2))
            result = 0
            if name in ('memcpy', 'memmove'):
                uc.mem_write(a,bytes(uc.mem_read(b,c)))
                result = a
            elif name == 'GetTickCount':
                result = 100
            elif name == 'waveOutOpen':
                assert b == int(self.navigation)
                expected = (1, 1, 16000, 32000, 2, 16, 0) if self.navigation else (1, 2, 44100, 176400, 4, 16, 0)
                assert struct.unpack('<HHIIHHH',bytes(uc.mem_read(c,18))) == expected
                self.put(a, 1)
            elif name == 'CreateFileMappingW':
                assert self.navigation
                result = 5
            elif name == 'MapViewOfFile':
                assert a == 5 and b == 4
                result = 0x7a0000
                self.u.mem_write(result, b'\x00')  # FM
                self.source_read = True
            elif name in ('CloseHandle', 'UnmapViewOfFile'):
                result = 1
            elif name == 'FindWindowW':
                result = 4
            elif name == 'PostMessageW':
                assert a == 4 and b == 0x8321
                self.nav_messages.append(c)
                result = 1
            elif name == 'waveOutPrepareHeader':
                self.put(b+16, 2)
            elif name == 'waveOutWrite':
                assert a == 1 and c == 32
                self.audio.append(bytes(uc.mem_read(self.get(b), self.get(b+4))))
            else:
                raise AssertionError(f'Unexpected call {name}')
            uc.reg_write(UC_MIPS_REG_V0,result)
        self.u.hook_add(UC_HOOK_CODE,call,begin=0x780000,end=0x781000)

    def addr(self,name):
        return self.symbols[name][0]

    def put(self,addr,value):
        self.u.mem_write(addr,struct.pack('<I',value))

    def get(self,addr):
        return struct.unpack('<I',self.u.mem_read(addr,4))[0]

    def feed(self,data,accept=True):
        self.pending+=data
        self.u.mem_write(self.addr('stream'),self.pending)
        self.put(self.addr('stream_len'),len(self.pending))
        self.u.reg_write(UC_MIPS_REG_RA,0x790000)
        self.u.reg_write(UC_MIPS_REG_SP,0x900000)
        self.u.emu_start(self.addr('cp_parse'),0x790000,count=4000000)
        assert bool(self.u.reg_read(UC_MIPS_REG_V0))==accept
        self.pending=bytes(self.u.mem_read(self.addr('stream'),self.get(self.addr('stream_len'))))

    def drain(self):
        write=self.get(self.mapping+16)
        read=self.get(self.mapping+20)
        payload=[]
        while read!=write:
            pos=read%0x200000
            addr=self.mapping+1144+pos
            size=self.get(addr)
            if size==0xffffffff:
                read+=0x200000-pos
                continue
            assert 0<size<=262144
            key=self.get(addr+4)
            payload.append(RECORD.pack(size,key)+bytes(self.u.mem_read(addr+8,size)))
            read+=8+((size+7)&~7)
        self.put(self.mapping+20,write)
        return payload

    def touch_packets(self, events):
        queued = b''.join(struct.pack('<4I', *event, 1000) for event in events)
        self.u.mem_write(self.mapping + 120, queued)
        self.put(self.mapping + 48, len(events))
        packets = []

        def capture(uc, _addr, _size, _user):
            addr = uc.reg_read(UC_MIPS_REG_A0)
            size = uc.reg_read(UC_MIPS_REG_A1)
            packets.append(bytes(uc.mem_read(addr, size)))
            uc.reg_write(UC_MIPS_REG_V0, 1)

        address = self.addr('hl_tx')
        self.u.mem_write(address, struct.pack('<II', 0x03e00008, 0))
        self.u.hook_add(UC_HOOK_CODE, capture, begin=address, end=address)
        self.u.reg_write(UC_MIPS_REG_RA, 0x790000)
        self.u.reg_write(UC_MIPS_REG_SP, 0x900000)
        self.u.emu_start(self.addr('cp_send_touches'), 0x790000, count=10000)
        assert self.get(self.mapping + 52) == len(events)
        return packets

def check_touch(clip):
    source = Radio('CarPlayTouch-Kit')
    controls = BytesIO()

    @contextmanager
    def fake_input(seconds, touch):
        assert seconds == 5 and touch
        yield SimpleNamespace(stdout=BytesIO(clip.read_bytes())), controls

    packets = [(0, 100, 200), (2, 130, 210), (1, 150, 210)]
    with patch('live_pc.process_input', fake_input), ThreadPoolExecutor(1) as pool:
        client, server = socket.socketpair()
        with client, server:
            future = pool.submit(handle, server, None, 5)
            client.settimeout(12)
            client.sendall(HELLO_TOUCH)
            seen = []
            while not source.get(source.addr('cp_eof')):
                data = client.recv(1379)
                assert data
                source.feed(data)
                seen.extend(source.drain())
            assert source.get(source.addr('cp_touch_enabled')) == 1
            for packet in source.touch_packets(packets):
                client.sendall(packet[:3])
                client.sendall(packet[3:])
            client.sendall(STATS.pack(b'CPST', 120, 0, len(seen), 0, 0, 1))
            future.result(timeout=12)
    assert len(seen) == 120
    assert controls.getvalue() == b'0 100 200\n2 130 210\n1 150 210\n'
    print('OK — CPV2 compilé pour MIPS et retour tactile ordonné vers le pilote.')

def check_audio(clip, navigation=False):
    source = Radio('CarPlayAudioRoute-Kit', navigation=True) if navigation else Radio('CarPlayAudio-Kit')
    controls = BytesIO()
    pcm = struct.pack('<hh',1000,3000) * 256 if navigation else bytes(range(256)) * 4
    ready = Event()
    address = []

    class VideoSource(BytesIO):
        def read1(self, size):
            if self.tell():
                assert ready.wait(9)
            return self.read(65536)

    @contextmanager
    def fake_input(seconds, touch, argument):
        assert seconds == 5 and touch
        port, token = argument.removeprefix('--pcm=').split(':')
        address.append((int(port), bytes.fromhex(token)))
        yield SimpleNamespace(stdout=VideoSource(clip.read_bytes())), controls

    with patch('live_pc.process_input', fake_input), ThreadPoolExecutor(1) as pool:
        client, server = socket.socketpair()
        with client, server, socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sender:
            future = pool.submit(handle, server, None, 5, not navigation, navigation)
            client.settimeout(12)
            client.sendall(HELLO_NAV if navigation else HELLO_AUDIO)
            seen = []
            sent = False
            while not source.get(source.addr('cp_eof')):
                data = client.recv(4096)
                assert data
                source.feed(data)
                seen.extend(source.drain())
                if seen and not sent:
                    port, token = address[0]
                    sender.sendto(token+struct.pack('<I',44100)+pcm, ('127.0.0.1',port))
                    sent = True
                if source.audio:
                    ready.set()
            if navigation:
                assert source.source_read and source.get(source.addr('cp_audio_source_first')) == 0
                source.u.reg_write(UC_MIPS_REG_RA,0x790000)
                source.u.reg_write(UC_MIPS_REG_SP,0x900000)
                source.u.emu_start(source.addr('cp_release_nav'),0x790000,count=10000)
                assert source.nav_messages == [0x21,0x22]
                client.sendall(b'CPAR' + PCM_ROUTE.pack(0,0,1,1))
            client.sendall(b'CPAS' + PCM_STATS.pack(1,1,0,0,0))
            client.sendall(STATS.pack(b'CPST', 120, 0, len(seen), 0, 0, 1))
            future.result(timeout=12)
    expected_pcm = struct.pack('<h',2000) * (256*16000//44100) if navigation else pcm
    assert len(seen) == 120 and source.audio == [expected_pcm]
    print('OK — PCM stéréo et vidéo sur le même flux, PCM intact jusqu’à waveOut simulé.')


def main():
    clip=ROOT/'build/CarPlayCapture-01/carplay.h264'
    haa=(clip.parent/'carplay.haa').read_bytes()
    source=Radio()
    seen=[]
    client,server=socket.socketpair()
    with client,server,ThreadPoolExecutor(1) as pool:
        future=pool.submit(handle,server,clip,20)
        client.settimeout(12)
        client.sendall(HELLO)
        while not source.get(source.addr('cp_eof')):
            data=client.recv(1379)
            assert data
            source.feed(data)
            seen.extend(source.drain())
        frames=source.get(source.addr('cp_frames'))
        drops=source.get(source.addr('cp_drops'))
        client.sendall(STATS.pack(b'CPST',frames,drops,len(seen),0,0,1))
        future.result(timeout=12)
    assert b''.join(seen)==haa[20:] and frames==120 and drops==0
    reject=Radio()
    reject.feed(b'IVID'+HEADER[4:],accept=False)
    reject=Radio()
    reject.feed(HEADER+RECORD.pack(262145,0),accept=False)
    first,flag=RECORD.unpack_from(haa,20)
    assert flag==1
    bad=bytearray(haa[28:28+first])
    index=bad.find(b'\x00\x00\x01\x67')
    assert index>=0
    bad[index+4]=100
    reject=Radio()
    reject.feed(HEADER+RECORD.pack(len(bad),1)+bad,accept=False)
    recovery=Radio()
    second,flag=RECORD.unpack_from(haa,28+first)
    assert flag==0
    off=36+first
    recovery.feed(HEADER+RECORD.pack(second,0)+haa[off:off+second])
    assert recovery.get(recovery.addr('cp_drops'))==1
    assert not recovery.drain()
    recovery.feed(RECORD.pack(first,1)+haa[28:28+first])
    assert recovery.drain()==[RECORD.pack(first,1)+haa[28:28+first]]
    print('OK — 120 unités identiques après TCP et lecture MIPS ; rejets et reprise IDR vérifiés.')
    if '--touch' in sys.argv:
        check_touch(clip)
    if '--audio' in sys.argv:
        check_audio(clip)
    if '--audio-nav' in sys.argv:
        check_audio(clip, navigation=True)

if __name__=='__main__':
    main()
