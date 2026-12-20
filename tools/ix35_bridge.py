"""Read-only Samsung bridge for the factory AA Relay. Python 3.10+ and adb."""
import argparse
from contextlib import contextmanager
import json
import secrets
import socket
import struct
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time
import zlib

ROOT = "/sdcard/Download/HyundaiRaporty"
LOCAL = Path(__file__).resolve().parents[1] / "build" / "HyundaiRaporty"
SESSION = re.compile(r"[0-9]{4}-[0-9]{2}-[0-9]{2}_[0-9]{2}-[0-9]{2}-[0-9]{2}")
REPORT = re.compile(r"Hyundai[0-9]{3}_HyundaiAA-report\.txt|HyundaiAA-report-prev\.txt|"
                    r"HyundaiPlay[0-9]{3}-report\.txt|nav_log\.txt")
MAX_BYTES = 16 * 1024 * 1024


def adb(*args, binary=False):
    p = subprocess.run(["adb", *args], capture_output=True, timeout=30)
    if p.returncode:
        raise RuntimeError(p.stderr.decode(errors="replace").strip() or "ADB indisponible")
    return p.stdout if binary else p.stdout.decode(errors="replace").strip()


def select_device(serial):
    devices = [line.split()[0] for line in adb("devices").splitlines()
               if line.split()[1:2] == ["device"]]
    if serial:
        if serial not in devices:
            raise RuntimeError("Téléphone hors ligne. Vérifier adb devices et le port Wi-Fi.")
        return serial
    if len(devices) != 1:
        raise RuntimeError("Connecter un seul téléphone ou préciser --serial.")
    return devices[0]


def shell(device, *args):
    return adb("-s", device, "shell", *args)


def reconnect(identity, current):
    """Only reconnect to the previously paired serial advertised via TLS."""
    for line in adb("mdns", "services").splitlines():
        parts = line.split()
        if (len(parts) == 3 and parts[0].startswith(f"adb-{identity}-")
                and parts[1] == "_adb-tls-connect._tcp"
                and re.fullmatch(r"[0-9.]+:[0-9]{1,5}", parts[2])):
            adb("connect", parts[2])
            if shell(parts[2], "getprop", "ro.serialno") == identity:
                return parts[2]
    return current


def status(device):
    model = shell(device, "getprop", "ro.product.model")
    relay = shell(device, "pm", "path", "pl.hyundai.relay")
    if not relay.startswith("package:"):
        raise RuntimeError("AA Relay absent sur le téléphone sélectionné.")
    usb = shell(device, "dumpsys usb | grep -A 6 current_accessory || true")
    attached = bool(re.search(r"(?m)^\s*model=AA Relay\s*$", usb))
    running = bool(shell(device, "pidof pl.hyundai.relay || true"))
    return (f"{model} | ADB OK | USB AA Relay {'détecté' if attached else 'non confirmé'}"
            f" | processus {'actif' if running else 'arrêté'}")


def manifest(device):
    # Only hash regular files in the relay's dated folders. Never evaluate
    # filenames supplied by the device in a shell command.
    cmd = (f"if [ -d {ROOT} ]; then cd {ROOT} && "
           "find . -mindepth 2 -maxdepth 2 -type f "
           r"\( -name 'Hyundai*report*.txt' -o -name nav_log.txt \) "
           r"-exec sha256sum {} \; ; fi")
    result = {}
    for line in shell(device, cmd).splitlines():
        m = re.fullmatch(r"([0-9a-f]{64})  \./([^/]+)/([^/]+)", line)
        if m and SESSION.fullmatch(m[2]) and REPORT.fullmatch(m[3]):
            result[(m[2], m[3])] = m[1]
    return result


def sha(data):
    return hashlib.sha256(data).hexdigest()


def receive(device, session, name, digest):
    target = LOCAL / session / name
    if target.is_file() and sha(target.read_bytes()) == digest:
        return False
    remote = f"{ROOT}/{session}/{name}"
    size = int(shell(device, "stat", "-c", "%s", remote))
    if not 0 < size <= MAX_BYTES:
        raise RuntimeError(f"Taille hors limites ou transfert en cours pour {name}")
    data = adb("-s", device, "exec-out", "head", "-c", str(size), remote, binary=True)
    if len(data) != size or sha(data) != digest:
        raise RuntimeError(f"{name} modifié pendant la copie. Relancer la synchronisation.")
    target.parent.mkdir(parents=True, exist_ok=True)
    tmp = tempfile.NamedTemporaryFile(dir=target.parent, delete=False)
    pending = Path(tmp.name)
    try:
        with tmp:
            tmp.write(data)
        os.replace(pending, target)
    finally:
        pending.unlink(missing_ok=True)
    return True


def summary(path):
    data = path.read_bytes()
    encoding = "utf-16-le" if b"\0" in data[:100] else "utf-8"
    text = data.decode(encoding, errors="replace")
    values = []
    for field, label in [
        ("SPS profile_idc", "profil H.264"), ("Video frames seen", "images"),
        ("Touch log entries (incl. not listed)", "événements tactiles"),
        ("Retransmitted frames", "retransmissions"),
        ("CRC errors (corrupted frames caught)", "erreurs CRC"), ("Send errors", "erreurs envoi")
    ]:
        found = re.findall(re.escape(field) + r":\s*([0-9]+)", text)
        if found and not (field == "SPS profile_idc" and found[-1] == "0"):
            values.append(f"{label}={found[-1]}")
    stop = re.findall(r"Session stop reason: ([0-9]+)", text)
    if stop:
        reasons = {"5": "débranchement", "12": "accessoire perdu", "15": "arrêt depuis le menu",
                   "16": "réglage vidéo modifié"}
        values.append(reasons.get(stop[-1], "code arrêt " + stop[-1]))
    return " | ".join(values) or "aucun compteur reconnu"


def sync(device, files):
    changed = 0
    for (session, name), digest in sorted(files.items()):
        changed += receive(device, session, name, digest)
    print(f"{len(files)} fichiers vérifiés, {changed} copiés dans {LOCAL}", flush=True)
    for session, name in sorted(files):
        if name.endswith("_HyundaiAA-report.txt") or name == "HyundaiAA-report-prev.txt":
            label = "précédent" if name.endswith("-prev.txt") else "courant"
            print(session, label, summary(LOCAL / session / name), flush=True)


@contextmanager
def tunnel(device, port):
    reverse = ("-s", device, "reverse")
    remote = f"tcp:{port}"
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        local = f"tcp:{listener.getsockname()[1]}"
        adb(*reverse, "--no-rebind", remote, local)
        try:
            yield listener
        finally:
            mappings = adb(*reverse, "--list").splitlines()
            if any(line.split()[-2:] == [remote, local] for line in mappings):
                adb(*reverse, "--remove", remote)


def read_exact(conn, size):
    buf = bytearray()
    while len(buf) < size:
        chunk = conn.recv(size - len(buf))
        if not chunk:
            raise RuntimeError("Connexion interrompue pendant la lecture.")
        buf.extend(chunk)
    return bytes(buf)


def test_link(device):
    port = 40000 + secrets.randbelow(20000)
    token = secrets.token_hex(16)
    with tunnel(device, port) as listener:
        listener.settimeout(8)
        cmd = f"toybox nc -w 4 -W 5 127.0.0.1 {port}"
        with subprocess.Popen(["adb", "-s", device, "shell", "-T", cmd],
                              stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
            proc.stdin.write((token+"\n").encode())
            proc.stdin.flush()
            with listener.accept()[0] as conn:
                conn.settimeout(5)
                if read_exact(conn, len(token)+1) != (token+"\n").encode():
                    raise RuntimeError("Message du Samsung inattendu.")
                conn.sendall(token[::-1].encode())
            proc.wait(timeout=6)
            output = proc.stdout.read()
            if proc.returncode or output != token[::-1].encode():
                raise RuntimeError("Retour vers le Samsung non confirmé.")
    print("Aller-retour PC et téléphone validé.")


FIELDS = [
    ("version", "uptime_ms", "relay", "driver"),
    ("ram_total", "ram_free", "width", "height"),
    ("mps_in", "mps_out", "attaches", "detaches"),
    ("tx_frames", "rx_frames", "crc_errors", "retransmissions"),
]


def query(conn):
    conn.settimeout(10)
    if read_exact(conn, 8) != b"IX35-V2\n":
        raise RuntimeError("Signature du diagnostic V2 absente.")
    report = {}
    for op, fields in enumerate(FIELDS, 1):
        request = struct.pack("<4sII", b"IX35", secrets.randbits(32), op)
        conn.sendall(request)
        reply = read_exact(conn, 28)
        if reply[:12] != request:
            raise RuntimeError("Réponse du poste incohérente.")
        report.update(zip(fields, struct.unpack("<4I", reply[12:])))
        if report["version"] != 2:
            raise RuntimeError("Version de passerelle incompatible.")
    return report


OPS = ("system", "memory", "usb", "link", "IPOD.dll", "USBware.dll",
       "serialusbfn.dll", "usbmsfn.dll", "DecodeFilter.dll", "VideoRenderer.dll",
       "UWD", "IPOD", "OTG", "USBFN", "FunctionDrivers", "wait250")
REG_FIELDS = ("Index", "OTG", "DualRole", "RoleSwitch", "DefaultClientDriver")
DEFAULT_PROGRAMS = [list(OPS[:4]), list(OPS[4:15]),
                    ["link", "wait250", "usb", "memory", "link"]]


def checksum(data):
    return struct.pack("<I", zlib.crc32(data))


OPS4 = OPS + ("function_classes", "client_classes", "active_drivers", "accessory",
              "display", "audio_counts", "output0", "output1", "input0", "input1")
CLASSES4 = ("Mass_Storage_Class", "Serial_Class", "USBSER_Class", "RNDIS_Class",
            "Ethernet_Class", "NCM_Class", "CDC_NCM", "CDC_ECM", "CompositeFn")
ACTIVE4 = ("UWD", "IPOD", "OTG", "USBFN", "WaveDev", "WaveDev2", "MALI", "NDIS", "MPE")
PROGRAMS4 = [list(OPS[:4]), list(OPS4[16:20]), list(OPS4[20:]),
             ["IPOD.dll", "DecodeFilter.dll", "VideoRenderer.dll", "link"]]


def decode_caps(op, values):
    a, b, c, d = values
    if op in (17, 18, 19):
        names = ACTIVE4 if op == 19 else CLASSES4
        info = dict(error=a, entries=b, matched=[v for i, v in enumerate(names) if c & (1 << i)])
        if op == 17:
            info["default_driver"] = (None if d == 0xffffffff or (a and not b) else
                                      next((v for i, v in enumerate(names) if d == 1 << i), "other"))
        if op == 19:
            info["unreadable_keys"] = d
        return info
    if op == 20:
        def endpoint(word):
            return dict(address=word & 255, transfer=("control", "iso", "bulk", "interrupt")[(word >> 8) & 3]) if word else None
        return dict(aoa_version=a, interface_class=b & 255, subclass=(b >> 8) & 255,
                    interface_protocol=b >> 16, usb_in=endpoint(c), usb_out=endpoint(d))
    if op == 21:
        return dict(width=a, height=b, bits_per_pixel=c, planes=d, available=bool(a and b))
    if op == 22:
        return dict(outputs=a, inputs=b)
    if a == 0xffffffff:
        return dict(status="not_enumerated")
    if a:
        return dict(status="query_failed", error=a)
    info = dict(status="ok", formats_mask=b, channels=c)
    if op < 25:
        info["support_mask"] = d
    return info


def compile_programs(programs, version=3):
    if version not in (3, 4):
        raise ValueError("Version de passerelle inconnue.")
    ops = OPS4 if version == 4 else OPS
    if not isinstance(programs, list) or not 1 <= len(programs) <= 16:
        raise ValueError("Prévoir entre 1 et 16 programmes.")
    packets = []
    for program in programs:
        if not isinstance(program, list) or not 1 <= len(program) <= 32:
            raise ValueError("Prévoir entre 1 et 32 lectures par programme.")
        if any(name not in ops for name in program):
            raise ValueError("Instruction de diagnostic inconnue.")
        code = bytes(ops.index(name)+1 for name in program)
        body = struct.pack("<4sII32s", f"IX{version}P".encode(), secrets.randbits(32), len(code), code)
        packets.append(body + checksum(body))
    return packets


def decode_measurement(op, values, version=3):
    if version == 4 and op > 16:
        return decode_caps(op, values)
    if op <= 4:
        if op == 1 and values[0] != version:
            raise RuntimeError("Version de diagnostic inattendue.")
        return dict(zip(FIELDS[op-1], values))
    rc, a, b, c = values
    if op <= 10:
        return dict(error=rc, size=None if rc else a, attributes=None if b == 0xffffffff else b)
    if op <= 15:
        return dict(error=rc, present=[v for i, v in enumerate(REG_FIELDS) if a & (1 << i)],
                    nonzero_dwords=[v for i, v in enumerate(REG_FIELDS) if b & (1 << i)],
                    index=c if a & 1 else None)
    return dict(elapsed_ms=rc)


def query3(conn, packets):
    version = 4 if packets[0][:4] == b"IX4P" else 3
    ops = OPS4 if version == 4 else OPS
    conn.settimeout(15)
    if read_exact(conn, 8) != f"IX35-V{version}\n".encode():
        raise RuntimeError(f"Signature V{version} absente.")
    results = []
    for packet in packets:
        conn.sendall(packet)
        count = struct.unpack_from("<I", packet, 8)[0]
        reply = read_exact(conn, 52 + 16*count)
        if reply[:48] != packet or checksum(reply[:-4]) != reply[-4:]:
            raise RuntimeError(f"Réponse V{version} incohérente ou endommagée.")
        batch = []
        for i, op in enumerate(packet[12:12+count]):
            values = struct.unpack_from("<4I", reply, 48+i*16)
            batch.append(dict(operation=ops[op-1], **decode_measurement(op, values, version)))
        results.append(batch)
    return {"protocol": version, "programs": results}


def probe(device, ready=False, packets=None):
    usb = shell(device, "dumpsys usb")
    if ready:
        if not re.search(r"(?m)^\s*model=AA Relay\s*$", usb):
            raise RuntimeError("AA Relay non détecté. Attendre USB prêt sur le poste.")
    elif re.search(r"(?m)^\s*connected=true\s*$", usb):
        raise RuntimeError("Débrancher le câble USB du Samsung avant le test.")
    with tunnel(device, 5277) as listener:
        listener.settimeout(180)
        print("PC prêt pour 180 s.", "Valider Oui sur USB prêt." if ready else
              "Brancher le Samsung au poste en mode V2 puis valider OK.", flush=True)
        with listener.accept()[0] as conn:
            report = query(conn) if packets is None else query3(conn, packets)
        LOCAL.mkdir(parents=True, exist_ok=True)
        version = 2 if packets is None else report["protocol"]
        path = LOCAL / f"ix35-v{version}-{time.time_ns()}.json"
        result = json.dumps(report, indent=2)
        path.write_text(result, encoding="utf-8")
    print(result, path, sep="\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["status", "sync", "watch", "live", "test-link", "probe", "probe21", "probe3", "probe4"])
    parser.add_argument("--program", type=Path, help="Fichier JSON de diagnostics pour probe3 ou probe4")
    parser.add_argument("--serial", help="Identifiant ou adresse:port dans adb devices")
    args = parser.parse_args()
    if args.program and args.action not in ("probe3", "probe4"):
        parser.error("--program requiert probe3 ou probe4")
    if args.action in ("probe3", "probe4"):
        version = int(args.action[-1])
        programs = PROGRAMS4 if version == 4 else DEFAULT_PROGRAMS
        if args.program:
            programs = json.loads(args.program.read_text(encoding="utf-8-sig"))
        packets = compile_programs(programs, version)
    device = select_device(args.serial)
    identity = shell(device, "getprop", "ro.serialno")
    if not identity or identity == "unknown":
        raise RuntimeError("Identité du téléphone indisponible.")
    state = status(device)
    print(state, flush=True)
    if args.action == "test-link":
        return test_link(device)
    if args.action in ("probe3", "probe4"):
        return probe(device, True, packets)
    if args.action in ("probe", "probe21"):
        return probe(device, args.action == "probe21")
    if args.action == "status":
        return 0
    if args.action == "live":
        return subprocess.call(["adb", "-s", device, "logcat", "-v", "time",
                                "-T", "1", "HyundaiRelay:I", "*:S"])
    previous = None
    offline = False
    while True:
        try:
            if offline:
                device = reconnect(identity, device)
            if shell(device, "getprop", "ro.serialno") != identity:
                raise SystemExit("Le téléphone a changé. Arrêt.")
            if offline:
                print("Téléphone reconnecté", flush=True)
                offline = False
            if args.action == "watch":
                current = status(device)
                if current != state:
                    print(current, flush=True)
                    state = current
            files = manifest(device)
            if files != previous:
                sync(device, files)
                previous = files
        except (RuntimeError, subprocess.TimeoutExpired, ValueError) as exc:
            if args.action != "watch":
                raise
            if not offline:
                print(f"{exc} - nouvel essai dans 10 s", file=sys.stderr)
            offline = True
        if args.action != "watch":
            return 0
        time.sleep(10)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(0)
    except (OSError, RuntimeError, subprocess.TimeoutExpired, ValueError) as exc:
        sys.exit(str(exc))
