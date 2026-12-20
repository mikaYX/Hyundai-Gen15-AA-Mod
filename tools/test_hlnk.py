"""HLNK tests over a channel with the radio's measured USB faults (AOA4..AOA7):
 * radio -> phone (OUT): transfer length % 4 != 0 -> with probability P the first byte of the last partial word
   becomes the byte 4 earlier;
 * phone -> radio (IN): same position keeps stale memory (previous transfer's byte);
 * both: rarely a whole aligned 32-bit word repeats the previous word (AOA4 mode 133).
HLNK frames are always multiples of 4, so only the whole-word fault reaches them; tests also force much higher
fault rates and drops to exercise CRC + retransmission. Python<->Python and Python host <-> Java relay (javac).
"""
import os
import random
import struct
import subprocess
import sys
import threading
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import hlnk  # noqa: E402


class FaultyPipe:
    def __init__(self, rng, partial_p, word_p, drop_p, direction):
        self.rng, self.partial_p, self.word_p, self.drop_p, self.dir = rng, partial_p, word_p, drop_p, direction
        self.last = b''; self.stats = dict(transfers=0, partial_faults=0, word_faults=0, drops=0, unaligned=0)

    def __call__(self, data):
        d = bytearray(data); n = len(d); self.stats['transfers'] += 1
        assert n <= 4096 and n % 512, n
        if n % 4:
            self.stats['unaligned'] += 1
            if self.rng.random() < self.partial_p:
                i = n & ~3
                d[i] = d[i - 4] if self.dir == 'out' and i >= 4 else (self.last[i] if i < len(self.last) else 0x55)
                self.stats['partial_faults'] += 1
        if n >= 8 and self.rng.random() < self.word_p:
            w = self.rng.randrange(1, n // 4) * 4; d[w:w + 4] = d[w - 4:w]; self.stats['word_faults'] += 1
        self.last = bytes(d)
        if self.rng.random() < self.drop_p:
            self.stats['drops'] += 1; return None
        return bytes(d)


def assert_frames_aligned():
    for n in list(range(0, 4001)):
        t = hlnk.frame_total(n)
        assert t % 4 == 0 and t % 512 and t <= 4096 - 64, (n, t)


def run_py(seed, total, word_p, drop_p):
    """Host and relay both in Python, relay echoes; virtual clock."""
    rng = random.Random(seed); clock = [0.0]
    out_pipe = FaultyPipe(rng, 0.008, word_p, drop_p, 'out'); in_pipe = FaultyPipe(rng, 0.007, word_p, drop_p, 'in')
    to_relay, to_host = [], []
    got = bytearray()
    relay = hlnk.Link(lambda f: to_relay.append(f), None, host=False, clock=lambda: clock[0])
    echo = bytearray()
    relay.deliver = lambda b: echo.extend(b)
    host = hlnk.Link(lambda f: to_host.append(f), lambda b: got.extend(b), host=True, clock=lambda: clock[0])
    # host frames go to the relay through the OUT pipe and vice versa (names: who writes)
    host.write = lambda f: to_relay.append(f)
    relay.write = lambda f: to_host.append(f)
    data = bytes(rng.randrange(256) for _ in range(total)); sent = 0
    host.start(0x12345678)
    for step in range(400000):
        clock[0] += 0.002
        if host.up and sent < total:
            sent += host.send(data[sent:sent + rng.choice((1, 7, 209, 1500, 4000, 9000))])
        if echo and relay.up:
            k = relay.send(bytes(echo[:6000])); del echo[:k]
        while to_relay:
            r = out_pipe(to_relay.pop(0))
            if r is not None:
                relay.feed(r)
        while to_host:
            r = in_pipe(to_host.pop(0))
            if r is not None:
                host.feed(r)
        host.poll(); relay.poll()
        if len(got) == total:
            break
    assert bytes(got) == data, ('echo mismatch', len(got), total)
    return host, relay, out_pipe, in_pipe


def java_peer(files_dir=None):
    build = HERE.parent / 'build' / 'jvmtest'; build.mkdir(parents=True, exist_ok=True)
    phone = HERE.parent / 'phone'
    srcs = [str(phone / f'src/pl/hyundai/relay/{n}.java') for n in ('Hlnk', 'FileSink', 'T')] + [str(phone / 'test/HlnkPeer.java')]
    subprocess.run(['javac', '-d', str(build)] + srcs, check=True)
    return subprocess.Popen(['java', '-cp', str(build), 'HlnkPeer'] + ([str(files_dir)] if files_dir else []),
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)


def run_java(seed, total, word_p, drop_p, files=None):
    """Python host <-> Java relay (loopback echo), real time, faults injected on both directions.
    files: {name: bytes} -> MODE_FILES session instead; the Java FileSink saves them, compared afterwards."""
    import tempfile
    rng = random.Random(seed); fdir = tempfile.mkdtemp() if files else None; p = java_peer(fdir)
    out_pipe = FaultyPipe(rng, 0.008, word_p, drop_p, 'out'); in_pipe = FaultyPipe(rng, 0.007, word_p, drop_p, 'in')
    got = bytearray(); lock = threading.Lock()
    import queue
    outq = queue.Queue()     # pipe writes outside the lock (else: both sides block on full pipes)

    def writer():
        while True:
            r = outq.get()
            p.stdin.write(r); p.stdin.flush()
            if r == struct.pack('>I', 0):
                return
    wt = threading.Thread(target=writer, daemon=True); wt.start()

    def to_java(f):
        r = out_pipe(f)
        if r is not None:
            outq.put(struct.pack('>I', len(r)) + r)

    host = hlnk.Link(to_java, lambda b: got.extend(b), host=True)

    def reader():
        while True:
            h = p.stdout.read(4)
            if len(h) < 4:
                return
            b = p.stdout.read(struct.unpack('>I', h)[0])
            r = in_pipe(b)
            if r is not None:
                with lock:
                    host.feed(r)
    threading.Thread(target=reader, daemon=True).start()
    if files:
        data = b''.join(hlnk.file_record(n, d) for n, d in files.items()) + b'HLFE'; total = len(data)
    else:
        data = bytes(rng.randrange(256) for _ in range(total))
    sent = 0
    with lock:
        host.start(0xCAFE0001, mode=hlnk.MODE_FILES if files else hlnk.MODE_AA)
    t0 = time.time()
    while time.time() - t0 < 120:
        with lock:
            if (len(got) >= total) if not files else (sent >= total and not host.unacked):
                break
            if host.up and sent < total:
                sent += host.send(data[sent:sent + rng.choice((5, 211, 3000, 8000))])
            host.poll()
        time.sleep(0.001)
    with lock:
        host.close()
    outq.put(struct.pack('>I', 0)); wt.join(10); p.wait(10)
    err = p.stderr.read().decode()
    # version 3: the Java relay sends the phone clock in its HELLO answer
    assert host.peer_version >= 3 and host.peer_time and abs(host.peer_time[0] - time.time()) < 5, (host.peer_version, host.peer_time)
    if files:
        assert host.peer_version >= 2, host.peer_version
        saved = {f.name: f.read_bytes() for f in Path(fdir).iterdir()}
        assert saved == files, ('files differ', sorted(saved), sorted(files), err[-500:])
        assert f'files {len(files)} bytes {sum(map(len, files.values()))} finished true' in err, err[-500:]
    else:
        assert bytes(got) == data, ('java echo mismatch', len(got), total, err[-500:])
    return host, out_pipe, in_pipe, err.strip().splitlines()[-1]


if __name__ == '__main__':
    assert_frames_aligned(); print('PASS frame lengths: multiple of 4, never of 512, <= 4032 B')
    for name, args in (('radio faults', (1, 2_000_000, 1e-4, 0.0)),
                       ('heavy faults', (2, 500_000, 0.02, 0.01)),
                       ('drops only', (3, 300_000, 0.0, 0.05))):
        h, r, o, i = run_py(*args)
        print(f'PASS py<->py {name}: {args[1]} B echoed; host {h.stats}; OUT {o.stats}; IN {i.stats}')
    if '--no-java' not in sys.argv:
        for name, args in (('radio faults', (4, 1_000_000, 1e-4, 0.0)), ('heavy faults', (5, 300_000, 0.02, 0.01))):
            h, o, i, js = run_java(*args)
            print(f'PASS py<->java {name}: {args[1]} B echoed; host {h.stats}; OUT {o.stats}; java {js}')
        rng = random.Random(7)
        files = {'Hyundai134_HyundaiDiag103-report.txt': bytes(rng.randrange(256) for _ in range(700_000)),
                 'maly.txt': b'abc', 'pusty.txt': b''}
        h, o, i, js = run_java(8, 0, 1e-3, 0.005, files=files)
        print(f'PASS py<->java files: {len(files)} files saved by FileSink; host {h.stats}; java {js}')
