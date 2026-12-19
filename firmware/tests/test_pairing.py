import os
import secrets
import struct
import time
import unittest
from unittest.mock import Mock

from cryptography.exceptions import InvalidTag
from cryptography.hazmat.primitives.ciphers.aead import AESGCM

from provision import pair


class Pairing(unittest.TestCase):
    def test_usb_and_sd_record(self):
        link = Mock()
        link.read_until.side_effect = [b'SV1 READY\n', b'SV1 SEND\n', b'SV1 SAVED\n']
        link.write.side_effect = len
        name, password = 'Testnät', secrets.token_urlsafe(16)
        pair(link, name, password)
        request, payload = [x.args[0] for x in link.write.call_args_list]
        self.assertEqual(request, b'PAIR\n')
        self.assertEqual(len(payload), 161)
        key, sd = payload[:32], payload[32:]
        self.assertNotIn(password.encode(), payload)
        self.assertNotIn(key, sd)
        plain = AESGCM(key).decrypt(sd[:12], sd[12:], b'svenska-wifi-v1')
        ssid, secret, timestamp = struct.unpack('<33s64sI', plain)
        self.assertEqual((ssid.rstrip(b'\0'), secret.rstrip(b'\0')), (name.encode(), password.encode()))
        self.assertLess(abs(timestamp - time.time()), 5)
        with self.assertRaises(InvalidTag):
            AESGCM(os.urandom(32)).decrypt(sd[:12], sd[12:], b'svenska-wifi-v1')
        with self.assertRaises(InvalidTag):
            AESGCM(key).decrypt(sd[:12], sd[12:-1] + bytes([sd[-1] ^ 1]), b'svenska-wifi-v1')

    def test_no_key_sent_without_sd_or_acknowledgement(self):
        for replies, writes in [([b'SV1 SD ERROR'], 0), ([b'SV1 READY', b'SV1 ERROR'], 1)]:
            link = Mock()
            link.read_until.side_effect = replies
            with self.assertRaises(SystemExit):
                pair(link, 'test', secrets.token_urlsafe(16))
            self.assertEqual(link.write.call_count, writes)
