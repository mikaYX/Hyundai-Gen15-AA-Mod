"""Video prototype. Dongle or H.264 recording -> 800x480 Main without 8x8."""

import argparse

from pathlib import Path

import re

import shutil

import struct

import subprocess as sp

import sys

import tempfile


HERE = Path(__file__).resolve().parent

ROOT = HERE.parents[1]

HEADER = struct.Struct('<4s4I')

RECORD = struct.Struct('<II')

AUD = re.compile(rb'(?=\x00\x00\x00\x01\x09)')

START = re.compile(rb'\x00\x00(?:\x00)?\x01')

MAX_AU = 262144

MAX_HAA = 3*1024*1024


def ffmpeg():

    exe = shutil.which('ffmpeg')

    if exe:

        return exe

    try:

        from imageio_ffmpeg import get_ffmpeg_exe

        return get_ffmpeg_exe()

    except ImportError as exc:

        raise RuntimeError('Installer FFmpeg avec libx264 ou le paquet Python imageio-ffmpeg.') from exc


def elementary_stream(path):

    if path.suffix.lower() != '.haa':

        return path.read_bytes()

    data = path.read_bytes()

    magic,w,h,fps,count = HEADER.unpack_from(data)

    if magic != b'HAA1' or not (1 <= count <= 360):

        raise ValueError('En-tÃªte HAA invalide')

    chunks = []

    pos = HEADER.size

    for _ in range(count):

        size,key = RECORD.unpack_from(data,pos)

        pos += RECORD.size

        if not (0 < size <= MAX_AU and key in (0,1) and pos+size <= len(data)):

            raise ValueError('UnitÃ© HAA invalide')

        chunks.append(data[pos:pos+size])

        pos += size

    if pos != len(data):

        raise ValueError('Taille HAA incohÃ©rente')

    return b''.join(chunks)


def transcode_command(exe, input_url, output_url, limit=None, live=False):

    codec = ['-an','-sn','-dn','-vf',

             'scale=800:480:force_original_aspect_ratio=decrease:force_divisible_by=2,'

             'pad=800:480:(ow-iw)/2:(oh-ih)/2,setsar=1,fps=15,format=yuv420p',

             '-c:v','libx264','-preset','ultrafast','-tune','zerolatency','-threads','2',

             '-profile:v','main','-level:v','3.0','-bf','0','-refs','1',

             '-g','15','-crf','22','-maxrate','900k','-bufsize','900k',

             '-x264-params','8x8dct=0:cabac=1:aud=1:repeat-headers=1:scenecut=0']

    opts = ['-probesize','65536','-analyzeduration','1'] if live else []

    limit_args = ['-frames:v',str(limit)] if limit else []

    cmd = [exe,'-hide_banner','-loglevel','warning','-xerror','-y','-threads','2',

           *opts,'-f','h264','-i',input_url,'-map','0:v:0',*codec,*limit_args,

           '-flush_packets','1','-f','h264',output_url]

    return cmd

def transcode(exe, input_url, output_url, limit=None, live=False, **run_args):
    cmd = transcode_command(exe,input_url,output_url,limit,live)
    return sp.run(cmd,check=True,**run_args)


def validate_clip(exe, path, frame_count=120):

    data = path.read_bytes()

    units = AUD.split(data)[1:]

    if not 1<=frame_count<=360 or len(units)!=frame_count or b''.join(units)!=data:

        raise ValueError('La lecture sur le poste attend 120 unitÃ©s H.264 avec AUD')

    trace = sp.run([exe,'-v','info','-f','h264','-i',str(path),'-c','copy',

                    '-bsf:v','trace_headers','-f','null','-'],

                   capture_output=True,check=True).stderr

    def values(field):

        return list(map(int,re.findall(rb'\b'+field+rb'\s+[01]+\s+= (\d+)',trace)))

    for field,wanted in [(b'profile_idc',77),(b'level_idc',30),(b'entropy_coding_mode_flag',1),

                         (b'pic_width_in_mbs_minus1',49),(b'pic_height_in_map_units_minus1',29),

                         (b'frame_mbs_only_flag',1)]:

        if set(values(field))!={wanted}:

            raise ValueError(f'En-tÃªte inattendu pour {field.decode()}')

    if any(values(b'transform_8x8_mode_flag')):

        raise ValueError('Le flux de sortie autorise le 8x8')

    sp.run([exe,'-v','error','-xerror','-f','h264','-i',str(path),'-f','null','-'],check=True)

    pack = bytearray(HEADER.pack(b'HAA1',800,480,15,len(units)))

    for i,unit in enumerate(units):

        types = {nal[0]&31 for nal in START.split(unit)[1:]}

        key = 5 in types

        if key!=(i%15==0) or not 0<len(unit)<=MAX_AU or (key and not {7,8}<=types):

            raise ValueError('Cadence IDR, en-tÃªte ou taille incompatible avec le poste')

        pack += RECORD.pack(len(unit),int(key))+unit

    if len(pack)>=MAX_HAA:

        raise ValueError('Le clip dÃ©passe la mÃ©moire du lecteur')

    return pack


def capture(exe, input_path, dongle, destination):

    destination.mkdir(parents=True,exist_ok=True)

    with tempfile.TemporaryDirectory(dir=destination) as work_dir:

        temp = Path(work_dir)

        out = temp/'carplay.h264'

        if dongle:

            with sp.Popen(['node',str(HERE/'receiver.mjs')],stdout=sp.PIPE) as receiver:

                try:

                    transcode(exe,'pipe:0',str(out),120,live=True,stdin=receiver.stdout)

                finally:

                    receiver.stdout.close()

                    if receiver.poll() is None:

                        receiver.terminate()

                        try:

                            receiver.wait(timeout=4)

                        except sp.TimeoutExpired:

                            receiver.kill()

        else:

            if input_path.suffix.lower()=='.haa':

                raw = temp/'input.h264'

                raw.write_bytes(elementary_stream(input_path))

                input_path = raw

            transcode(exe,str(input_path.resolve()),str(out),120)

        packed = validate_clip(exe,out)

        (temp/'carplay.haa').write_bytes(packed)

        out.replace(destination/'carplay.h264')

        (temp/'carplay.haa').replace(destination/'carplay.haa')

    print(f'120 images dÃ©codÃ©es, Main niveau 3.0, CABAC sans 8x8. Dossier {destination}')


def listen(exe, host, port, input_path):

    output = f'tcp://{host}:{port}?listen=1'

    print(f'Attente dâ€™un lecteur TCP sur {host}:{port}',file=sys.stderr,flush=True)

    if input_path:

        transcode(exe,str(input_path.resolve()),output,live=False)

        return

    with sp.Popen(['node',str(HERE/'receiver.mjs')],stdout=sp.PIPE) as receiver:

        try:

            transcode(exe,'pipe:0',output,live=True,stdin=receiver.stdout)

        finally:

            receiver.stdout.close()

            if receiver.poll() is None:

                receiver.terminate()

                try:

                    receiver.wait(timeout=4)

                except sp.TimeoutExpired:

                    receiver.kill()


def main():

    parser = argparse.ArgumentParser(description=__doc__)

    modes = parser.add_subparsers(dest='mode',required=True)

    demo = modes.add_parser('demo',help='Rejouer la mire V13 avec 8x8 sur le PC')

    demo.add_argument('--output',type=Path,default=ROOT/'build/CarPlayPrototype')

    clip = modes.add_parser('capture',help='CrÃ©er un clip de 8 s pour Windows CE')

    source = clip.add_mutually_exclusive_group(required=True)

    source.add_argument('--input',type=Path)

    source.add_argument('--dongle',action='store_true')

    clip.add_argument('--output',type=Path,default=ROOT/'build/CarPlayPrototype')

    stream = modes.add_parser('serve',help='Diffuser le flux transcodÃ© Ã  un lecteur TCP')

    stream.add_argument('--input',type=Path,help='Enregistrement Annex B sur PC. Par dÃ©faut, dongle USB.')

    stream.add_argument('--bind',choices=('127.0.0.1','0.0.0.0'),default='127.0.0.1')

    stream.add_argument('--port',type=int,default=38760)

    args = parser.parse_args()

    exe = ffmpeg()

    if args.mode=='serve':

        if not 1024<=args.port<=65535:

            parser.error('Port TCP attendu entre 1024 et 65535')

        listen(exe,args.bind,args.port,args.input)

    else:

        input_path = ROOT/'build/IX35Video13/test2.haa' if args.mode=='demo' else args.input

        capture(exe,input_path,args.mode=='capture' and args.dongle,args.output)


if __name__=='__main__':

    try:

        main()

    except (OSError,ValueError,RuntimeError,struct.error,sp.CalledProcessError) as exc:

        sys.exit(f'Erreur vidÃ©o prototype. {exc}')

