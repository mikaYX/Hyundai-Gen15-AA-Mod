"""PC video, touch and PCM relay for the IX35 CarPlay workshop bridge."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager, ExitStack, suppress
from pathlib import Path
import socket
import struct
import subprocess as sp
import sys
import time
from secrets import token_bytes
from threading import Event, Lock

from video import AUD, HERE, MAX_AU, RECORD, ROOT, START, ffmpeg, transcode_command, validate_clip

sys.path.insert(0,str(HERE.parent))
from ix35_bridge import read_exact, select_device, tunnel

HELLO = b'IX35CP1\n'
HELLO_TOUCH = b'IX35CP2\n'
HELLO_AUDIO = b'IX35CP3\n'
HELLO_NAV = b'IX35CP4\n'
HEADER = struct.pack('<4sIII',b'CPV1',800,480,15)
HEADER_TOUCH = b'CPV2' + HEADER[4:]
HEADER_AUDIO = b'CPV3' + HEADER[4:]
HEADER_NAV = b'CPV4' + HEADER[4:]
STATS = struct.Struct('<4s6I')
TOUCH = struct.Struct('<3I')
PCM_MAX = 4096
PCM_STATS = struct.Struct('<5I')
PCM_ROUTE = struct.Struct('<4I')

def access_units(source):
    buffer = bytearray()
    while chunk := source.read1(8192):
        buffer.extend(chunk)
        offsets = [m.start() for m in AUD.finditer(buffer)]
        if offsets and offsets[0]:
            raise ValueError('Flux sans AUD initial')
        if len(offsets)>1:
            for start,end in zip(offsets,offsets[1:]):
                yield bytes(buffer[start:end])
            del buffer[:offsets[-1]]
        if len(buffer)>MAX_AU:
            raise ValueError('Unité vidéo trop longue')
    if buffer:
        if not AUD.match(buffer):
            raise ValueError('Fin du flux vidéo invalide')
        yield bytes(buffer)

def send_record(conn,unit):
    if not 0<len(unit)<=MAX_AU:
        raise ValueError('Taille de trame hors limites')
    types = {nal[0]&31 for nal in START.split(unit)[1:]}
    key = 5 in types
    if not ({1,5}&types) or (key and not {7,8}<=types):
        raise ValueError('Trame IDR sans SPS/PPS ou trame sans image')
    conn.sendall(RECORD.pack(len(unit),int(key))+unit)

@contextmanager
def process_input(seconds, touch, pcm_argument=None):
    with ExitStack() as cleanup:
        command = ['node', str(HERE/'receiver.mjs')]
        if touch:
            command.append('--touch-stdin')
        if pcm_argument:
            command.append(pcm_argument)
        receiver = sp.Popen(command, stdout=sp.PIPE, stdin=sp.PIPE if touch else None)
        cleanup.callback(stop_process,receiver)
        encoder = sp.Popen(transcode_command(ffmpeg(),'pipe:0','pipe:1',limit=15*seconds,live=True),
                           stdin=receiver.stdout,stdout=sp.PIPE)
        cleanup.callback(stop_process,encoder)
        receiver.stdout.close()
        yield encoder, receiver.stdin
        status = encoder.wait(timeout=4)
        if status:
            raise RuntimeError(f'Transcodage terminé avec le code {status}')

def stop_process(process):
    if process.stdin:
        with suppress(BrokenPipeError):
            process.stdin.close()
        with suppress(sp.TimeoutExpired):
            process.wait(timeout=1)
    if process.stdout:
        process.stdout.close()
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=4)
        except sp.TimeoutExpired:
            process.kill()
            process.wait()

@contextmanager
def local_listener(port):
    with socket.socket() as listener:
        listener.bind(('127.0.0.1',port))
        listener.listen(1)
        yield listener

def receive_report(conn, touch_input=None, audio=False):
    touches = 0
    pcm = None
    route = None
    while True:
        stamp = read_exact(conn, 4)
        if stamp == b'CPST':
            if audio:
                if pcm is None:
                    raise ValueError('Compteurs PCM absents')
                return STATS.unpack(stamp + read_exact(conn, STATS.size - 4)), touches, pcm, route
            return STATS.unpack(stamp + read_exact(conn, STATS.size - 4)), touches
        if stamp == b'CPAS' and audio and pcm is None:
            pcm = PCM_STATS.unpack(read_exact(conn, PCM_STATS.size))
            continue
        if stamp == b'CPAR' and audio and route is None:
            route = PCM_ROUTE.unpack(read_exact(conn, PCM_ROUTE.size))
            continue
        if stamp != b'CPTC' or touch_input is None:
            raise ValueError('Message du poste inconnu')
        action, x, y = TOUCH.unpack(read_exact(conn, TOUCH.size))
        if action > 2 or x >= 800 or y >= 480:
            raise ValueError('Coordonnées tactiles hors limites')
        touch_input.write(f'{action} {x} {y}\n'.encode('ascii'))
        touch_input.flush()
        touches += 1


def forward_pcm(source, token, conn, lock, started, stop):
    sent = 0
    while not stop.is_set():
        try:
            packet = source.recv(20 + PCM_MAX + 1)
        except socket.timeout:
            continue
        if packet[:16] != token or not 20 < len(packet) <= 20 + PCM_MAX:
            continue
        rate, = struct.unpack_from('<I', packet, 16)
        size = len(packet) - 20
        if rate not in (44100, 48000) or size % 4 or not started.is_set():
            continue
        with lock:
            if stop.is_set():
                break
            conn.sendall(RECORD.pack(size, rate) + packet[20:])
            sent += 1
    return sent


def forward_live(conn, seconds, touch, audio=False):
    with ExitStack() as cleanup:
        started, stop = Event(), Event()
        lock = Lock()
        pcm_source = None
        if audio:
            pcm_source = cleanup.enter_context(socket.socket(socket.AF_INET, socket.SOCK_DGRAM))
            pcm_source.bind(('127.0.0.1', 0))
            pcm_source.settimeout(0.1)
            token = token_bytes(16)
            pcm_arg = f'--pcm={pcm_source.getsockname()[1]}:{token.hex()}'
            proc = process_input(seconds, touch, pcm_arg)
        else:
            proc = process_input(seconds, touch)
        encoder, touch_input = cleanup.enter_context(proc)
        with ThreadPoolExecutor(2 if audio else 1) as pool:
            report = pool.submit(receive_report, conn, touch_input, audio)
            pcm_job = pool.submit(forward_pcm, pcm_source, token, conn, lock, started, stop) if audio else None
            count = 0
            try:
                for unit in access_units(encoder.stdout):
                    if report.done():
                        report.result()
                        raise RuntimeError('Le poste a terminé la session avant la fin du flux')
                    with lock:
                        send_record(conn, unit)
                    started.set()
                    count += 1
                if not count:
                    raise RuntimeError('Aucune image reçue du dongle')
                stop.set()
                sent_pcm = pcm_job.result(timeout=5) if pcm_job else 0
                conn.sendall(RECORD.pack(0, 0))
                result = report.result(timeout=12)
                return (count, *result, sent_pcm) if audio else (count, *result)
            except BaseException:
                stop.set()
                with suppress(OSError):
                    conn.shutdown(socket.SHUT_RDWR)
                raise


def handle(conn,replay,seconds,audio=False,navigation_audio=False):
    conn.settimeout(12)
    hello = read_exact(conn,len(HELLO))
    if hello not in (HELLO, HELLO_TOUCH, HELLO_AUDIO, HELLO_NAV):
        raise ValueError('Signature du lecteur IX35 inattendue')
    if navigation_audio and hello != HELLO_NAV:
        raise ValueError('Ce test de sortie navigation demande le kit CarPlayAudioRoute')
    if audio and hello not in (HELLO_AUDIO, HELLO_NAV):
        raise ValueError('Ce test audio demande le kit CarPlayAudio sur le poste')
    audio = audio or navigation_audio
    touch = not replay and hello in (HELLO_TOUCH, HELLO_AUDIO, HELLO_NAV)
    conn.sendall(HEADER_NAV if navigation_audio else HEADER_AUDIO if audio else HEADER_TOUCH if touch else HEADER)
    print('Poste identifié. Démarrage vidéo.',flush=True)
    count=0
    touches = 0
    if replay:
        payload = validate_clip(ffmpeg(),replay)
        pos = 20
        start = time.monotonic()
        while pos<len(payload):
            n,_ = RECORD.unpack_from(payload,pos)
            time.sleep(max(0,start+count/15-time.monotonic()))
            send_record(conn,payload[pos+8:pos+8+n])
            count += 1
            pos += n+8
        conn.sendall(RECORD.pack(0,0))
        stats, _ = receive_report(conn)
    else:
        conn.settimeout(130)
        result = forward_live(conn, seconds, touch, audio)
        count, stats, touches = result[:3]
        if audio:
            received, played, lost, errors, open_rc = result[3]
            route, sent_pcm = result[4:6]
            opened = 'non tenté' if open_rc == 0xffffffff else str(open_rc)
            print(f'PCM PC envoyé {sent_pcm} | reçu {received} | soumis à waveOut {played} | '
                  f'perdu {lost} | erreurs {errors} | ouverture {opened}', flush=True)
            if not played or errors or received != sent_pcm:
                print('Lecture audio non confirmée par les compteurs.', flush=True)
            if route:
                first, last, nav, requested = route
                sources = {0:'FM', 1:'AM', 2:'CD', 3:'USB', 4:'iPod', 5:'Bluetooth Audio', 6:'AUX'}
                first, last = (sources.get(code, f'inconnue ({code})') for code in (first, last))
                output = f'Navigation, demande envoyée {requested}' if nav else 'Bluetooth Audio'
                print(f'Source du poste au début {first} | à la fin {last} | sortie PCM {output}', flush=True)
    _,queued,dropped,fed,failed,bad,ended = stats
    print(f'PC envoyé {count} | poste mis en file {queued} | ignoré {dropped} | '
          f'donné au décodeur {fed} | erreurs de lecture {failed} | refus {bad} | fin reçue {ended}',flush=True)
    if touch:
        print(f'Événements tactiles relayés au pilote Carlinkit {touches}', flush=True)
    if failed or bad or not ended or not fed or queued+dropped!=count:
        raise RuntimeError('Session incomplète. Consulter les compteurs du poste.')

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial',help='Adresse ADB du Samsung déjà appairé en Wi-Fi')
    parser.add_argument('--replay',type=Path,help='Rejouer le clip Main validé sur le PC')
    parser.add_argument('--seconds',type=int,default=20,choices=range(5,46),metavar='5..45')
    audio_options = parser.add_mutually_exclusive_group()
    audio_options.add_argument('--audio', action='store_true', help='Activer le PCM sur Bluetooth Audio')
    audio_options.add_argument('--audio-nav', action='store_true', help='Tester le PCM mono sur la sortie navigation')
    parser.add_argument('--local',type=int,metavar='PORT',help='Tester sans Samsung ni ADB')
    args=parser.parse_args()
    if args.replay and not args.replay.is_file():
        parser.error('Fichier de relecture absent')
    if args.replay and (args.audio or args.audio_nav):
        parser.error('Le clip enregistré contient seulement la vidéo')
    if args.local and not 1024<=args.local<=65535:
        parser.error('Port de test local attendu entre 1024 et 65535')
    listener_scope=local_listener(args.local) if args.local else tunnel(select_device(args.serial),5277)
    with listener_scope as listener:
        print(f'En attente du poste sur {listener.getsockname()}.',flush=True)
        listener.settimeout(180)
        conn,_=listener.accept()
        with conn:
            handle(conn,args.replay,args.seconds,args.audio,args.audio_nav)

if __name__=='__main__':
    try:
        main()
    except (OSError,ValueError,RuntimeError,EOFError,sp.CalledProcessError) as exc:
        sys.exit(f'Erreur pendant la session CarPlay. {exc}')
