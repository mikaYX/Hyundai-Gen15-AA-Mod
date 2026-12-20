import tempfile
import struct
from unittest.mock import Mock
import unittest
from pathlib import Path
from unittest.mock import patch

import ix35_bridge as bridge


class BridgeTests(unittest.TestCase):
    def test_v4_separate_protocol(self):
        with self.assertRaises(ValueError):
            bridge.compile_programs([["display"]])
        packets = bridge.compile_programs([["display"]], 4)
        self.assertEqual(packets[0][:4], b"IX4P")
        conn = Mock()
        conn.recv.return_value = b"IX35-V3\n"
        with self.assertRaises(RuntimeError):
            bridge.query3(conn, packets)
        conn.sendall.assert_not_called()

    def test_v4_usb_and_registry(self):
        packet = bridge.compile_programs([["function_classes", "accessory"]], 4)[0]
        body = packet + struct.pack("<8I", 0, 3, 7, 2, 2, 65535, 0x281, 0x202)
        conn = Mock()
        conn.recv.side_effect = [b"IX35-V4\n", body, bridge.checksum(body)]
        classes, acc = bridge.query3(conn, [packet])["programs"][0]
        self.assertEqual(classes["default_driver"], "Serial_Class")
        self.assertEqual(len(classes["matched"]), 3)
        self.assertEqual(acc["usb_in"], dict(address=129, transfer="bulk"))
        self.assertEqual(acc["usb_out"]["address"], 2)

    def test_v4_unavailable_distinct_from_failed(self):
        self.assertEqual(bridge.decode_caps(23, (0xffffffff,0,0,0))["status"], "not_enumerated")
        self.assertEqual(bridge.decode_caps(25, (2,0,0,0))["status"], "query_failed")
        self.assertIsNone(bridge.decode_caps(17, (2,0,0,0))["default_driver"])
        self.assertEqual(bridge.decode_caps(19, (0,40,3,1))["matched"], ["UWD","IPOD"])

    def test_program_limits(self):
        for invalid in ([], [[]], [["usb"]*33], [["usb"]]*17, [["run"]], ["usb"]):
            with self.assertRaises(ValueError):
                bridge.compile_programs(invalid)
        packets = bridge.compile_programs([["usb"]*32]*16)
        self.assertEqual(len(packets), 16)
        self.assertEqual(len(packets[-1]), 48)

    def test_v3_report_and_integrity(self):
        packets = bridge.compile_programs([["memory", "OTG", "IPOD.dll"]])
        body = packets[0] + struct.pack("<12I", 10, 5, 800, 480, 2, 0, 0, 0, 0, 11776, 128, 0)
        reply = body + bridge.checksum(body)
        conn = Mock()
        conn.recv.side_effect = [b"IX35-V3\n", reply[:7], reply[7:]]
        result = bridge.query3(conn, packets)["programs"][0]
        self.assertEqual(result[0]["width"], 800)
        self.assertEqual(result[1]["error"], 2)
        self.assertEqual(result[2]["size"], 11776)
        other = b"FAIL" + body[4:]
        for bad in (reply[:-1], reply[:-4]+b"FAIL", other+bridge.checksum(other)):
            conn.recv.side_effect = [b"IX35-V3\n", bad, b""]
            with self.assertRaises(RuntimeError):
                bridge.query3(conn, packets)

    def test_probe21_requires_relay_before_opening_port(self):
        with patch.object(bridge, "shell", return_value="connected=true"), patch.object(bridge, "tunnel") as t:
            with self.assertRaises(RuntimeError):
                bridge.probe("phone", ready=True)
            t.assert_not_called()

    def test_probe21_allows_accessory_but_v2_refuses(self):
        usb = "connected=true\ncurrent_accessory={\n  model=AA Relay\n}"
        with patch.object(bridge, "shell", return_value=usb), patch.object(bridge, "tunnel", side_effect=TimeoutError) as t:
            with self.assertRaises(RuntimeError):
                bridge.probe("phone")
            with self.assertRaises(TimeoutError):
                bridge.probe("phone", ready=True)
            t.assert_called_once_with("phone", 5277)

    def test_fragmented_probe(self):
        conn = Mock()
        data = bytearray(b"IX35-V2\n")
        def receive(n):
            part = bytes(data[:min(n, 3)])
            del data[:len(part)]
            return part
        conn.recv.side_effect = receive
        conn.sendall.side_effect = lambda req: data.extend(req + struct.pack("<4I", 2, 1, 800, 480))
        self.assertEqual(bridge.query(conn)["height"], 480)
        self.assertEqual([struct.unpack("<4sII", call.args[0])[2]
                          for call in conn.sendall.call_args_list], [1, 2, 3, 4])

    def test_bad_reply(self):
        for reply in ([b"badmagic"], [b"IX35-V2\n", b"part", b""],
                      [b"IX35-V2\n", bytes(28)]):
            conn = Mock()
            conn.recv.side_effect = reply
            with self.assertRaises(RuntimeError):
                bridge.query(conn)

    def test_cleanup_on_timeout_only_if_still_owned(self):
        for owned in (True, False):
            with patch.object(bridge, "adb") as adb:
                with self.assertRaises(TimeoutError), bridge.tunnel("phone", 5277) as sock:
                    port = sock.getsockname()[1] if owned else 0
                    adb.return_value = f"UsbFfs tcp:5277 tcp:{port}"
                    raise TimeoutError
                self.assertEqual(adb.call_count, 3 if owned else 2)
                if owned:
                    adb.assert_called_with("-s", "phone", "reverse", "--remove", "tcp:5277")

    session = "2026-01-15_17-30-02"

    def test_only_known_reports_in_dated_folders(self):
        digest = "f" * 64
        listing = "\n".join(f"{digest}  ./{p}" for p in [
            f"{self.session}/nav_log.txt", f"{self.session}/hu_key.der",
            "../nav_log.txt", f"{self.session}/nav_log.txt;id",
            f"{self.session}/sub/HyundaiAA-report-prev.txt"])
        with patch.object(bridge, "shell", return_value=listing):
            self.assertEqual(bridge.manifest("test"), {(self.session, "nav_log.txt"): digest})

    def test_incomplete_transfer_keeps_old_report(self):
        with tempfile.TemporaryDirectory() as root, patch.object(bridge, "LOCAL", Path(root)), \
                patch.object(bridge, "shell", return_value="4"), \
                patch.object(bridge, "adb", return_value=b"cut"):
            target = Path(root) / self.session / "nav_log.txt"
            target.parent.mkdir()
            target.write_bytes(b"old")
            with self.assertRaises(RuntimeError):
                bridge.receive("test", self.session, target.name, bridge.sha(b"full"))
            self.assertEqual(target.read_bytes(), b"old")

    def test_reconnect_ignores_other_devices_and_pairing_services(self):
        listing = ("adb-other-x _adb-tls-connect._tcp 192.0.2.1:1234\n"
                   "adb-test-x _adb-tls-pairing._tcp 192.0.2.2:2345\n"
                   "adb-test-x _adb-tls-connect._tcp 192.0.2.2:3456")
        with patch.object(bridge, "adb", side_effect=[listing, "connected", "test"]) as adb:
            self.assertEqual(bridge.reconnect("test", "old"), "192.0.2.2:3456")
            self.assertEqual(adb.call_args_list[1].args, ("connect", "192.0.2.2:3456"))


if __name__ == "__main__":
    unittest.main()
