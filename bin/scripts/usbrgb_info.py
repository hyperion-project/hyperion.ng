#!/usr/bin/env python3
"""Show what the USB lighting controllers of mainboards report about themselves.

Helps to develop the usbrgb LED device and to support a new board: lists the HID devices of the
mainboard vendors and prints the raw replies and the decoded values of each known controller:

  ASRock    Polychrome USB: present zones, zone sizes and states, RGSWAP
  ASUS      Aura USB: firmware, configuration table, effect channel of each header
  Gigabyte  RGB Fusion 2 USB: information and calibration reports, color order of each header
  MSI       Mystic Light: board ID and settings report

It only sends requests that read, and changes no lighting setting. Quit Hyperion and the vendor's
software before: their requests and replies could get mixed up with those of the script.

Usage: usbrgb_info.py [--out FILE] [--probe VID:PID]
Needs hidapi (pip install hidapi). On Linux run it as root, or with write access to /dev/hidraw*.
"""
import argparse
import contextlib
import importlib
import platform
import sys


def load_hidapi():
    """hidapi's Python module, None if it is not installed."""
    # On Linux the module can have the libusb backend and hidraw be a module of its own. The
    # package "hid" has a module of the same name with another interface, without "device".
    for name in ("hidraw", "hid"):
        with contextlib.suppress(ImportError):
            module = importlib.import_module(name)
            if hasattr(module, "device"):
                return module
    return None


HIDAPI = load_hidapi()

ASROCK, ASUS, GIGABYTE, MSI, MSI_COMMON = 0x26CE, 0x0B05, 0x048D, 0x1462, 0x0DB0
VENDORS = {ASROCK: "ASRock", ASUS: "ASUS", GIGABYTE: "Gigabyte (ITE)", MSI: "MSI",
           MSI_COMMON: "MSI"}
IT5711 = 0x5711
# As in the usbrgb drivers. MSI controllers have the number of the board as product ID, or 0076
# with the number of the board at the start of the serial number.
PRODUCTS = {
    ASROCK: (0x01A2, 0x01A6),
    ASUS: (0x18F3, 0x1939, 0x19AF, 0x1AA6, 0x1BED),
    GIGABYTE: (0x8297, 0x5702, 0x8950, IT5711),
    MSI: range(0x7C00, 0x7F00),
    MSI_COMMON: (0x0076,),
}

REPLY_TIMEOUT_MS = 1000
MAX_DISCARDED_REPORTS = 100


class ControllerError(Exception):
    """A request that failed or got no usable reply."""


def hexdump(data):
    """The data as indented lines of 16 bytes. Zeros at the end are only counted."""
    used = len(data.rstrip(b"\0")) or min(len(data), 1)
    lines = [f"    {i:02x}: {data[i:i + 16].hex(' ')}" for i in range(0, used, 16)]
    zeros = len(data) - 16 * len(lines)
    return "\n".join(lines + [f"    {16 * len(lines):02x}: {zeros} zeros"] * (zeros > 0))


def text(data):
    """The string in a field that is filled up with zeros."""
    return data.split(b"\0")[0].decode("latin-1").strip()


class Controller:
    """Requests to an open controller, each printed with its raw reply."""

    def __init__(self, info):
        self.info = info
        self.device = HIDAPI.device()
        self.device.open_path(info["path"])

    def close(self):
        """Closes the device."""
        self.device.close()

    def descriptor(self):
        """The report descriptor, empty if hidapi is older than 0.14 or cannot read it."""
        try:
            return bytes(self.device.get_report_descriptor())
        except (AttributeError, OSError, ValueError):
            return b""

    def _call(self, what, function, *args):
        # Depending on the version of hidapi, an error is an exception, a negative or no result.
        try:
            result = function(*args)
        except (OSError, ValueError) as error:
            raise ControllerError(f"{what}: {error}") from error
        if isinstance(result, int) and result < 0:
            raise ControllerError(f"{what}: {self.device.error()}")
        return result

    @staticmethod
    def _printed(what, reply):
        if not reply:
            raise ControllerError(f"{what}: no reply")
        print(f"  {what}, {len(reply)} bytes:\n{hexdump(bytes(reply))}")
        return bytes(reply)

    def send_feature(self, what, packet, size):
        """Sends a feature report."""
        self._call(what, self.device.send_feature_report, packet.ljust(size, b"\0"))

    def get_feature(self, what, report_id, size):
        """Reads a feature report of up to size bytes."""
        reply = self._call(what, self.device.get_feature_report, report_id, size)
        return self._printed(what, reply)

    def send_output(self, what, packet, size):
        """Sends an output report."""
        self._call(what, self.device.write, packet.ljust(size, b"\0"))

    def request(self, what, packet, size, reply_size):
        """Sends an output report that is answered with an input report. Short replies are filled
        up with zeros, as in the usbrgb drivers."""
        # Windows gives the replies to other programs to every open handle.
        for _ in range(MAX_DISCARDED_REPORTS):
            if not self._call(what, self.device.read, reply_size, 1):
                break
        self.send_output(what, packet, size)
        reply = self._call(what, self.device.read, reply_size, REPLY_TIMEOUT_MS)
        return self._printed(what, reply).ljust(reply_size, b"\0")


# --- ASRock Polychrome USB ----------------------------------------------------------------------

ASROCK_REQUEST_SIZE = 65
ASROCK_REPLY_SIZE = 64
ASROCK_UNAVAILABLE = 0x1E
ASROCK_ZONES = ("RGB header 1", "RGB header 2", "addressable header 1", "addressable header 2",
                "PCH", "IO cover", "PCB", "addressable header 3 / audio")


def read_asrock(controller):
    """Configuration and state of the zones."""
    def request(what, *command):
        packet = bytes([0, *command])
        return controller.request(what, packet, ASROCK_REQUEST_SIZE, ASROCK_REPLY_SIZE)[4:]

    sizes = request("zone sizes (14 02)", 0x14, 0, 0x02)
    rg_swap = request("RGSWAP (14 03)", 0x14, 0, 0x03)[0]
    present = request("present zones (14 01)", 0x14, 0, 0x01)[0]
    for zone, name in enumerate(ASROCK_ZONES):
        if not present >> zone & 1 or sizes[zone] == ASROCK_UNAVAILABLE:
            print(f"  zone {zone}, {name}: not present")
            continue
        state = request(f"state of zone {zone} (11 {zone:02x})", 0x11, 0, zone)
        print(f"  zone {zone}, {name}: size {sizes[zone]}, "
              f"RGSWAP {'on' if rg_swap >> zone & 1 else 'off'}, mode {state[0]:02x}, "
              f"color {state[1:4].hex()}, speed {state[4]:02x}, brightness {state[5]:02x}, "
              f"{'' if state[6] else 'not '}synchronized")


# --- ASUS Aura USB ------------------------------------------------------------------------------

ASUS_REPORT_SIZE = 65
ASUS_MAX_CHANNELS = 16


def asus_channel(kind):
    """What the type of an effect channel stands for."""
    if kind & 0xF0 == 0x10:
        return "on-board LEDs or 12 V header"
    if kind & 0xF0 == 0x20:
        return f"addressable header {(kind & 0x0F) + 1}"
    return "unknown"


def read_asus(controller):
    """Firmware version, configuration table and effect channels."""
    def request(what, command, reply_code):
        packet = bytes([0xEC, command])
        reply = controller.request(what, packet, ASUS_REPORT_SIZE, ASUS_REPORT_SIZE)
        if reply[1] != reply_code:
            raise ControllerError(f"{what}: reply {reply[1]:02x} instead of {reply_code:02x}")
        return reply

    firmware = text(request("firmware version (82)", 0x82, 0x02)[2:18])
    table = request("configuration table (B0)", 0xB0, 0x30)[4:]
    print(f"  firmware {firmware}: {table[0x02]} addressable header(s), "
          f"{table[0x1B]} on-board LED(s), {table[0x1D]} 12 V header(s)")

    for channel in range(ASUS_MAX_CHANNELS):
        what = f"effect channel {channel} (31 {channel:02x}, B1)"
        controller.send_output(what, bytes([0xEC, 0x31, channel]), ASUS_REPORT_SIZE)
        reply = request(what, 0xB1, 0x31)
        if reply[2] != channel or reply[3] == 0:
            print(f"  {channel} effect channel(s)")
            break
        print(f"  effect channel {channel}: {asus_channel(reply[3])} (type {reply[3]:02x}), "
              f"up to {reply[5]} LED(s)")


# --- Gigabyte RGB Fusion 2 USB ------------------------------------------------------------------

GIGABYTE_REPORT_SIZE = 64
GIGABYTE_LED_COUNTS = {0: 32, 1: 64, 2: 256, 3: 512, 4: 1024}


def color_order(calibration):
    """The order of a header from its calibration: the byte positions of blue, green and red."""
    *positions, last = calibration
    if sorted(positions) != [0, 1, 2] or last != 0:
        return "unknown"
    return "".join(color for _, color in sorted(zip(positions, "BGR")))


def read_gigabyte(controller):
    """Information report, and the calibration report of the IT5711 with its headers 3 and 4."""
    def request(what, command):
        controller.send_feature(what, bytes([0xCC, command]), GIGABYTE_REPORT_SIZE)
        reply = controller.get_feature(what, 0xCC, GIGABYTE_REPORT_SIZE)
        if len(reply) < GIGABYTE_REPORT_SIZE:
            raise ControllerError(f"{what}: {len(reply)} bytes instead of {GIGABYTE_REPORT_SIZE}")
        return reply

    info = request("information (60)", 0x60)
    print(f"  {text(info[12:40])}, firmware {'.'.join(map(str, info[4:8]))}, "
          f"chip ID {info[59:55:-1].hex()}, "
          f"lamp array (Dynamic Lighting) {'yes' if info[11] & 0x02 else 'no'}")
    calibrations = [info[44:48], info[48:52]]
    if controller.info["product_id"] == IT5711:
        more = request("calibration (61)", 0x61)
        calibrations += [more[4:8], more[8:12]]
    for index, calibration in enumerate(calibrations):
        code = info[8 + index // 2] >> 4 * (index % 2) & 0x0F
        print(f"  D_LED{index + 1}: color order {color_order(calibration)} "
              f"({calibration.hex(' ')}), LED count setting {code} "
              f"(up to {GIGABYTE_LED_COUNTS.get(code, 'unknown')})")


# --- MSI Mystic Light ---------------------------------------------------------------------------

MSI_SETTINGS_SIZE = 185
MSI_ZONES = {31: "JRAINBOW1 / JARGB_V2_1", 42: "JRAINBOW2 / JARGB_V2_2", 53: "JCORSAIR"}


def read_msi(controller):
    """Board ID and the settings of the addressable headers."""
    info = controller.info
    board = f"{info['product_id']:04X}"
    if info["vendor_id"] == MSI_COMMON:
        board = (info["serial_number"] or "unknown")[:4].upper()
    print(f"  board MS-{board}, usbrgb needs it in Boards[] of UsbRgbMsiMysticLight.cpp")

    # Windows may count one byte more than the report holds.
    settings = controller.get_feature("settings (52)", 0x52, MSI_SETTINGS_SIZE + 1)
    if len(settings) < MSI_SETTINGS_SIZE:
        print(f"  usbrgb does not know settings of {len(settings)} bytes, only of "
              f"{MSI_SETTINGS_SIZE}")
        return
    for offset, name in MSI_ZONES.items():
        zone = settings[offset:offset + 11]
        print(f"  {name}: effect {zone[0]:02x}, colors {zone[1:4].hex()} {zone[5:8].hex()}, "
              f"speed and brightness {zone[4]:02x}, flags {zone[8]:02x}, {zone[10]} LED(s)")
    print(f"  on-board LEDs: effect {settings[74]:02x}, flags {settings[82]:02x}")


# ------------------------------------------------------------------------------------------------

READERS = {ASROCK: read_asrock, ASUS: read_asus, GIGABYTE: read_gigabyte, MSI: read_msi,
           MSI_COMMON: read_msi}


def is_controller(info, probe=None):
    """Whether a HID collection is a lighting controller, as the usbrgb drivers select it."""
    vendor, product = info["vendor_id"], info["product_id"]
    if (vendor, product) != probe and product not in PRODUCTS.get(vendor, ()):
        return False
    usage = info["usage_page"], info["usage"]
    if usage[0] == 0:  # The libusb backend does not know it.
        return True
    if vendor == GIGABYTE:
        return usage == (0xFF89, 0x00CC)
    if vendor == ASUS and product == 0x19AF:
        return usage == (0xFF72, 0x00A1)
    return vendor not in (MSI, MSI_COMMON) or usage[0] == 0x0001


def describe(info):
    """One line about a HID collection."""
    strings = filter(None, (info["manufacturer_string"], info["product_string"]))
    return (f"{info['vendor_id']:04x}:{info['product_id']:04x} {VENDORS[info['vendor_id']]}, "
            f"interface {info['interface_number']}, "
            f"usage {info['usage_page']:04x}/{info['usage']:04x}, \"{' '.join(strings)}\"")


def read_controller(info):
    """Prints all about a controller. Returns whether it answered every request."""
    print(f"\n{describe(info)}\n  path {info['path'].decode(errors='replace')}, "
          f"serial number \"{info['serial_number'] or ''}\"")
    try:
        controller = Controller(info)
    except OSError as error:
        print(f"  ERROR: {error}. No access rights, or does another program use it?")
        return False
    try:
        descriptor = controller.descriptor()
        print(f"  report descriptor:\n{hexdump(descriptor) or '    not available'}")
        READERS[info["vendor_id"]](controller)
    except ControllerError as error:
        print(f"  ERROR: {error}")
        return False
    finally:
        controller.close()
    return True


def report(probe=None):
    """Prints the whole report. Returns the exit code."""
    print(f"usbrgb_info.py, Python {platform.python_version()}, "
          f"{platform.system()} {platform.release()}")
    print("\nHID devices of the mainboard vendors (* = lighting controller, read below):")
    controllers = {}
    for info in HIDAPI.enumerate():
        if info["vendor_id"] not in VENDORS:
            continue
        is_known = is_controller(info, probe)
        print(f"  {'*' if is_known else ' '} {describe(info)}")
        if is_known:
            # hidraw lists a device once for each of its collections, with the same path.
            controllers.setdefault(info["path"], info)
    if not controllers:
        print("\nNo known lighting controller found.")
        return 1
    failed = [info for info in controllers.values() if not read_controller(info)]
    return 1 if failed else 0


def usb_id(value):
    """The vendor and product ID of the option --probe."""
    try:
        vendor, product = (int(part, 16) for part in value.split(":"))
    except ValueError:
        raise argparse.ArgumentTypeError(f"{value} is not a USB ID like 0b05:19af") from None
    if vendor not in VENDORS:
        known = ", ".join(f"{known:04x}" for known in VENDORS)
        raise argparse.ArgumentTypeError(f"vendor {vendor:04x} is not one of {known}")
    return vendor, product


def main():
    """Command line."""
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", metavar="FILE", help="write the report to a file")
    parser.add_argument("--probe", metavar="VID:PID", type=usb_id,
                        help="also read this device, with the protocol of its vendor. Only for a "
                        "lighting controller, never for a keyboard or a mouse")
    args = parser.parse_args()
    if HIDAPI is None:
        sys.exit("Install hidapi first: pip install hidapi")
    if not args.out:
        return report(args.probe)
    with open(args.out, "w", encoding="utf-8") as file, contextlib.redirect_stdout(file):
        code = report(args.probe)
    print(f"Report written to {args.out}")
    return code


if __name__ == "__main__":
    sys.exit(main())
