#!/usr/bin/env python3
"""Tests of bin/scripts/usbrgb_info.py with simulated controllers.

Run with: python3 test/test_usbrgb_info.py
Needs neither a controller nor hidapi. The replies of ASUS, Gigabyte and MSI are those of real
boards, the ones of ASRock follow the documentation of OpenRGB.
"""

import contextlib
import importlib.util
import io
from pathlib import Path
import re
import tempfile
import unittest.mock


ROOT = Path(__file__).resolve().parents[1]
DRIVERS = ROOT / "libsrc/leddevice/dev_hid"


def load_script():
    """The script as a module."""
    path = ROOT / "bin/scripts/usbrgb_info.py"
    spec = importlib.util.spec_from_file_location("usbrgb_info", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


usbrgb_info = load_script()


class FakeController:
    """A controller that answers nothing."""

    ids = {}

    def output(self, _packet):
        """The reply to an output report."""
        return None

    def set_feature(self, packet):
        """A feature report from the host."""

    def get_feature(self, _report_id):
        """The reply to a request for a feature report."""
        return b""


class Asrock(FakeController):
    """ASRock LED Controller: addressable header 1 with 32 LEDs, no header 2."""

    ids = {"vendor_id": 0x26CE, "product_id": 0x01A2, "usage_page": 0xFF00, "usage": 1}
    configs = {0x01: b"\xbf", 0x02: bytes([1, 1, 32, 0x1E, 1, 1, 1, 50]), 0x03: b"\x04"}

    def output(self, packet):
        _, command, _, item = packet[:4]
        value = self.configs[item] if command == 0x14 else bytes([4, 0x10, 0x20, 0x30, 0xE0])
        return (bytes([0, command, 0, item]) + value).ljust(64, b"\0")


class Asus(FakeController):
    """ROG STRIX B550-F GAMING: its only addressable header is effect channel 5."""

    ids = {"vendor_id": 0x0B05, "product_id": 0x1939, "usage_page": 0xFF72, "usage": 0xA1}
    table = bytes.fromhex("1e9f01010000783c") + bytes(19) + bytes.fromhex("05060201f4")
    channels = ["1000 0105", "1000 0105", "1000 0105", "1000 0111", "1000 0111", "2000 7825"]

    def __init__(self):
        self.channel = 0

    def output(self, packet):
        reply = {0x82: b"\x02AULA3-AR42-0222", 0xB0: b"\x30\0\0" + self.table}.get(packet[1])
        if packet[1] == 0x31:
            self.channel = packet[2]
            return None
        if packet[1] == 0xB1:
            reply = bytes([0x31, self.channel])
            if self.channel < len(self.channels):
                reply += bytes.fromhex(self.channels[self.channel]) + b"\xff\xff\xff"
        return (b"\xec" + reply).ljust(65, b"\0")


class Gigabyte(FakeController):
    """IT5711 with the four headers D_LED1 to D_LED4, D_LED2 set to BGR."""

    ids = {"vendor_id": 0x048D, "product_id": 0x5711, "usage_page": 0xFF89, "usage": 0xCC}
    reports = {
        0x60: bytes.fromhex(
            "cc010001 01001c05 00000003 49543537 31312d47 49474142 59544520 56312e30"
            "2e32382e 35000000 00010200 02000100 00010200 00010200 00c01157 00010200"),
        0x61: bytes.fromhex("cc000000" + "02000100" * 4).ljust(64, b"\0"),
    }

    def __init__(self):
        self.command = 0

    def set_feature(self, packet):
        self.command = packet[1]

    def get_feature(self, _report_id):
        return self.reports[self.command]


class Msi(FakeController):
    """PRO B760M-G DDR4 with 200 LEDs on JRAINBOW1 in per-LED mode."""

    ids = {"vendor_id": 0x1462, "product_id": 0x7D90, "usage_page": 1, "usage": 0}
    zones = ("19ff000028 00ff008000", "1aff000028 00ff008000", "1aff000028 00ff008000",
             "2500000029 0000008000c8", "1aff000028 00ff00800014", "1aff000028 00ff00800014",
             "01ff000028 00ff008000", "25ff0000a8 00ff008104", *["01ff000028 00ff008000"] * 10)

    def get_feature(self, _report_id):
        return b"\x52" + bytes.fromhex("".join(self.zones)) + b"\0"


class FakeDevice:
    """Stands for hidapi's device."""

    def __init__(self, devices, sent):
        self.devices = devices
        self.sent = sent
        self.controller = None
        self.inputs = []

    def open_path(self, path):
        """Opens the controller with this path."""
        self.controller = self.devices[path]
        if self.controller is None:
            raise OSError("open failed")
        # A reply to another program, which must not be taken for the own one.
        self.inputs = [b"\xec\x7f"]

    def close(self):
        """Closes the controller."""
        self.controller = None

    @staticmethod
    def error():
        """The last error."""
        return "simulated error"

    @staticmethod
    def get_report_descriptor():
        """The report descriptor, as a list like in hidapi."""
        return [0x06, 0x89, 0xFF]

    def write(self, packet):
        """An output report."""
        self.sent.append(packet)
        reply = self.controller.output(packet)
        if reply is not None:
            self.inputs.append(reply)
        return len(packet)

    def read(self, _size, _timeout_ms):
        """An input report, empty after the timeout."""
        return list(self.inputs.pop(0)) if self.inputs else []

    def send_feature_report(self, packet):
        """A feature report to the controller."""
        self.sent.append(packet)
        self.controller.set_feature(packet)
        return len(packet)

    def get_feature_report(self, report_id, size):
        """A feature report from the controller."""
        return list(self.controller.get_feature(report_id))[:size]


class UsbRgbInfoTest(unittest.TestCase):
    """The report about simulated controllers."""

    def setUp(self):
        self.infos = []
        self.devices = {}
        self.sent = []
        hidapi = unittest.mock.Mock(enumerate=lambda: self.infos,
                           device=lambda: FakeDevice(self.devices, self.sent))
        patcher = unittest.mock.patch.object(usbrgb_info, "HIDAPI", hidapi)
        patcher.start()
        self.addCleanup(patcher.stop)

    def add(self, controller, **changes):
        """Connects a controller, or None for one that cannot be opened."""
        path = f"path{len(self.infos)}".encode()
        self.devices[path] = controller
        self.infos.append({"path": path, "serial_number": "", "manufacturer_string": "",
                           "product_string": "LED", "interface_number": 0, "usage_page": 0,
                           "usage": 0, **getattr(controller, "ids", {}), **changes})

    def report(self, probe=None):
        """The exit code and the output of the script."""
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            code = usbrgb_info.report(probe)
        return code, output.getvalue()

    def assert_report(self, *lines, code=0, probe=None):
        """Checks the exit code and that the output has these parts. Returns the output."""
        actual, output = self.report(probe)
        self.assertEqual(actual, code, output)
        for line in lines:
            self.assertIn(line, output)
        return output

    def test_asrock(self):
        """Zones, with a missing header."""
        self.add(Asrock())
        self.assert_report(
            "26ce:01a2 ASRock",
            "zone 2, addressable header 1: size 32, RGSWAP on, mode 04, color 102030, speed e0",
            "zone 3, addressable header 2: not present",
            "zone 6, PCB: not present",
            "zone 7, addressable header 3 / audio: size 50, RGSWAP off")
        self.assertEqual({packet[1] for packet in self.sent}, {0x11, 0x14})
        self.assertEqual({len(packet) for packet in self.sent}, {65})

    def test_asus(self):
        """The header on effect channel 5, and a foreign reply that is waiting."""
        self.add(Asus())
        output = self.assert_report(
            "firmware AULA3-AR42-0222: 1 addressable header(s), 5 on-board LED(s), "
            "2 12 V header(s)",
            "effect channel 4: on-board LEDs or 12 V header (type 10), up to 1 LED(s)",
            "effect channel 5: addressable header 1 (type 20), up to 120 LED(s)",
            "6 effect channel(s)")
        self.assertNotIn("7f", output)
        self.assertEqual({packet[1] for packet in self.sent}, {0x31, 0x82, 0xB0, 0xB1})
        self.assertEqual({len(packet) for packet in self.sent}, {65})

    def test_gigabyte(self):
        """Four headers of an IT5711."""
        self.add(Gigabyte())
        self.assert_report(
            "IT5711-GIGABYTE V1.0.28.5, firmware 1.0.28.5, chip ID 5711c000, "
            "lamp array (Dynamic Lighting) yes",
            "D_LED1: color order GRB (02 00 01 00), LED count setting 0 (up to 32)",
            "D_LED2: color order BGR (00 01 02 00)",
            "D_LED4: color order GRB",
            "    30: 00 01 02 00 00 01 02 00 00 c0 11 57 00 01 02 00")
        self.assertEqual([packet[:3] for packet in self.sent], [b"\xcc\x60\0", b"\xcc\x61\0"])

    def test_gigabyte_with_two_headers(self):
        """Only the IT5711 has a calibration report."""
        self.add(Gigabyte(), product_id=0x5702)
        self.assertNotIn("D_LED3", self.assert_report("D_LED2"))
        self.assertEqual(len(self.sent), 1)

    def test_msi(self):
        """The settings are read, nothing is sent."""
        self.add(Msi())
        self.assert_report(
            "board MS-7D90",
            "JRAINBOW1 / JARGB_V2_1: effect 25, colors 000000 000000, speed and brightness 29, "
            "flags 80, 200 LED(s)",
            "JRAINBOW2 / JARGB_V2_2: effect 1a, colors ff0000 00ff00",
            "on-board LEDs: effect 25, flags 81")
        self.assertEqual(self.sent, [])

    def test_msi_board_in_serial_number(self):
        """The common product ID needs the serial number."""
        self.add(Msi(), vendor_id=0x0DB0, product_id=0x0076, serial_number="7d9022120204")
        self.assert_report("board MS-7D90")

    def test_msi_with_other_settings(self):
        """A short report is only dumped."""
        controller = Msi()
        controller.get_feature = lambda _report_id: b"\x52" + bytes(161)
        self.add(controller)
        self.assertNotIn("JRAINBOW1", self.assert_report("does not know settings of 162 bytes"))

    def test_failures_do_not_hide_other_controllers(self):
        """An error is reported, and the next controller still read."""
        silent = Asus()
        silent.output = lambda _packet: None
        self.add(silent)
        self.add(None, vendor_id=0x048D, product_id=0x5711)
        short = Gigabyte()
        short.get_feature = lambda _report_id: b"\xcc"
        self.add(short)
        broken = Msi()
        broken.get_feature = unittest.mock.Mock(side_effect=OSError("read error"))
        self.add(broken)
        self.add(Asrock())
        self.assert_report(
            "ERROR: firmware version (82): no reply",
            "ERROR: open failed. No access rights",
            "ERROR: information (60): 1 bytes instead of 64",
            "ERROR: settings (52): read error",
            "zone 2, addressable header 1: size 32", code=1)

    def test_only_lighting_controllers_are_read(self):
        """Other devices of the vendors are listed, those of others not even that."""
        self.add(None, vendor_id=0x0B05, product_id=0x1866)
        self.add(None, vendor_id=0x046D, product_id=0xC52B)
        self.add(None, vendor_id=0x048D, product_id=0x5711, usage_page=0x59, usage=1)
        output = self.assert_report("    0b05:1866 ASUS", "No known lighting controller", code=1)
        self.assertNotIn("046d", output)
        self.assertNotIn("ERROR", output)

    def test_probe(self):
        """An unknown product is read on demand."""
        self.add(Asus(), product_id=0x1234)
        self.assert_report("No known lighting controller", code=1)
        self.assertEqual(self.sent, [])
        self.assert_report("firmware AULA3-AR42-0222", probe=(0x0B05, 0x1234))

    def test_device_with_several_collections_is_read_once(self):
        """hidraw lists the same path again."""
        self.add(Gigabyte())
        self.infos.append(dict(self.infos[0]))
        self.assertEqual(self.report()[1].count("D_LED1"), 1)

    def test_command_line(self):
        """The options --out and --probe."""
        self.add(Msi())
        with tempfile.TemporaryDirectory() as folder:
            file = Path(folder) / "report.txt"
            console = io.StringIO()
            with unittest.mock.patch("sys.argv", ["usbrgb_info.py", "--out", str(file)]), \
                    contextlib.redirect_stdout(console):
                self.assertEqual(usbrgb_info.main(), 0)
            self.assertIn("board MS-7D90", file.read_text(encoding="utf-8"))
            self.assertEqual(console.getvalue(), f"Report written to {file}\n")
        for value in ("0b05", "046d:c52b", "0b05:xyz"):
            with self.subTest(value), self.assertRaises(SystemExit), \
                    unittest.mock.patch("sys.argv", ["usbrgb_info.py", "--probe", value]), \
                    contextlib.redirect_stderr(io.StringIO()):
                usbrgb_info.main()

    def test_hidapi_missing(self):
        """The hint how to install it."""
        with unittest.mock.patch.object(usbrgb_info, "HIDAPI", None), \
                unittest.mock.patch("sys.argv", ["usbrgb_info.py"]), \
                self.assertRaisesRegex(SystemExit, "pip install hidapi"):
            usbrgb_info.main()

    def test_hexdump(self):
        """Zeros at the end are counted, the last used line stays complete."""
        for data, dump in ((b"", ""),
                           (bytes(3), "    00: 00 00 00"),
                           (bytes(20), f"    00: {bytes(16).hex(' ')}\n    10: 4 zeros"),
                           (bytes(16) + b"\1\0", f"    00: {bytes(16).hex(' ')}\n    10: 01 00"),
                           (b"\1" + bytes(20), f"    00: 01{' 00' * 15}\n    10: 5 zeros")):
            with self.subTest(data):
                self.assertEqual(usbrgb_info.hexdump(data), dump)

    def test_color_order(self):
        """All six orders, and values that are none."""
        for value, order in (("00010200", "BGR"), ("01000200", "GBR"), ("02000100", "GRB"),
                             ("00020100", "BRG"), ("02010000", "RGB"), ("01020000", "RBG"),
                             ("00000000", "unknown"), ("00010201", "unknown")):
            with self.subTest(value):
                self.assertEqual(usbrgb_info.color_order(bytes.fromhex(value)), order)

    def test_products_match_the_drivers(self):
        """Every controller of the usbrgb drivers is known to the script."""
        for vendor, driver, pattern in (
                (usbrgb_info.ASROCK, "AsrockPolychrome", r"ProductId = (0x\w+)"),
                (usbrgb_info.ASUS, "AsusAura", r"MotherboardProductIds\{(.*?)\}"),
                (usbrgb_info.GIGABYTE, "GigabyteFusion2", r" ProductIds\{(.*?)\}"),
                (usbrgb_info.MSI, "MsiMysticLight", r"\{(0x\w+), Header"),
                (usbrgb_info.MSI_COMMON, "MsiMysticLight", r"CommonProductId = (0x\w+)")):
            source = (DRIVERS / f"UsbRgb{driver}.cpp").read_text(encoding="utf-8")
            numbers = re.findall(r"0x\w+", " ".join(re.findall(pattern, source)))
            products = {int(number, 16) for number in numbers}
            known = set(usbrgb_info.PRODUCTS[vendor])
            with self.subTest(vendor=usbrgb_info.VENDORS[vendor], pattern=pattern):
                self.assertTrue(products)
                self.assertLessEqual(products, known)
                if vendor != usbrgb_info.MSI:  # The script knows a range of board numbers.
                    self.assertEqual(products, known)


if __name__ == "__main__":
    unittest.main()
