"""Pair over a trusted USB cable. No credentials in arguments, files or logs."""
import argparse
import getpass
import os
import struct
import sys
import time
import warnings

import serial
from cryptography.hazmat.primitives.ciphers.aead import AESGCM


def packet(ssid, password):
    name, secret = ssid.encode(), password.encode()
    if not 1 <= len(name) <= 32 or b'\0' in name:
        raise ValueError('SSID must be 1–32 UTF-8 bytes without NUL.')
    if not 8 <= len(secret) <= 63 or not all(32 <= b <= 126 for b in secret):
        raise ValueError('Use an 8–63 character printable ASCII WPA2/WPA3 passphrase.')
    key = AESGCM.generate_key(bit_length=256)
    nonce = os.urandom(12)
    # Fixed-size record: the SD file does not reveal either string length.
    plain = struct.pack('<33s64sI', name, secret, int(time.time()))
    return key + nonce + AESGCM(key).encrypt(nonce, plain, b'svenska-wifi-v1')


def wait_for(link, expected, seconds):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        line = link.read_until(b'\n', 128).strip()
        if line == expected:
            return
        if line == b'SV1 SD ERROR':
            raise SystemExit('Cannot mount the microSD. Check the card and FAT32 filesystem.')
        if line == b'SV1 ERROR':
            raise SystemExit('Board could not authenticate or store the settings. Check the card.')
    raise SystemExit('No confirmation from Svenska. Restart the board and try again.')


def pair(link, name, password):
    wait_for(link, b'SV1 READY', 15)
    payload = packet(name, password)
    link.write(b'PAIR\n')
    wait_for(link, b'SV1 SEND', 4)
    if link.write(payload) != len(payload):
        raise SystemExit('USB transfer interrupted.')
    wait_for(link, b'SV1 SAVED', 8)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('port', help='Waveshare hardware USB port, e.g. /dev/cu.usbmodem101')
    args = parser.parse_args()
    if not sys.stdin.isatty() or not sys.stderr.isatty():
        raise SystemExit('Use an interactive terminal so the passphrase stays hidden.')
    warnings.simplefilter('error', getpass.GetPassWarning)
    name = input('2.4 GHz Wi-Fi name: ')
    password = getpass.getpass('Wi-Fi password (hidden): ')
    print('Power on the board with USB connected. Waiting up to 90 seconds…', flush=True)
    deadline = time.monotonic() + 90
    while time.monotonic() < deadline:
        try:
            link = serial.Serial(args.port, 115200, timeout=.5, write_timeout=3, exclusive=True)
        except serial.SerialException:
            time.sleep(.3)
            continue
        try:
            with link:
                pair(link, name, password)
        except ValueError as error:
            raise SystemExit(str(error)) from None
        except serial.SerialException:
            raise SystemExit('USB disconnected. Try again with the board powered off initially.') from None
        print('Encrypted settings saved. Check the display for the forecast or connection status.')
        return
    raise SystemExit('USB port not found. Check the port name and data cable.')


if __name__ == '__main__':
    main()
