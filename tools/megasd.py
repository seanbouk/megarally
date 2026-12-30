#!/usr/bin/env python3
"""Turn a disc image into a .bin and .cue with full 2352-byte sectors, in a folder of the same name, for a Mega SD.
  python tools/megasd.py [ISO] [NAME]    after a build; build/megarally.iso and "Mega Rally N (E)" unless you say.
N is the build number inside the image, from disc/version.txt. Raise it for every disc that goes on the card: it won't
write a different disc under a number already used.
Writes private/megasd/NAME/NAME.bin and .cue. Copy the folder into "Mega CD" on the card.
Standard library only.
"""
import os, re, struct, sys
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
ISO = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'build', 'megarally.iso')
NAME = sys.argv[2] if len(sys.argv) > 2 else 'Mega Rally %s (E)' % re.search(rb'MEGA RALLY BUILD (\d+)', open(ISO, 'rb').read(65536)).group(1).decode()
OUT = os.path.join(ROOT, 'private', 'megasd', NAME)

edc_t, f_t, b_t = [], [0] * 256, [0] * 256          # the error detection and correction tables (ECMA-130)
for i in range(256):
    e = i
    for _ in range(8):
        e = e >> 1 ^ (0xD8018001 if e & 1 else 0)
    edc_t.append(e)
    j = (i << 1 ^ (0x11D if i & 0x80 else 0)) & 255
    f_t[i] = j
    b_t[i ^ j] = i


def parity(d, major, minor, step, inc):
    size, a_out, b_out = major * minor, bytearray(major), bytearray(major)
    for m in range(major):
        at, a, b = (m >> 1) * step + (m & 1), 0, 0
        for _ in range(minor):
            v = d[at]
            at += inc
            if at >= size:
                at -= size
            a ^= v
            b ^= v
            a = f_t[a]
        a = b_t[f_t[a] ^ b]
        a_out[m], b_out[m] = a, a ^ b
    return a_out + b_out


def sector(n, data):
    bcd = lambda v: v // 10 << 4 | v % 10
    n += 150
    s = bytearray(b'\0' + b'\xff' * 10 + b'\0' + bytes((bcd(n // 4500), bcd(n // 75 % 60), bcd(n % 75), 1)) + data)
    e = 0
    for v in s:
        e = e >> 8 ^ edc_t[(e ^ v) & 255]
    s += struct.pack('<I', e) + bytes(8)
    s += parity(s[12:], 86, 24, 2, 86)
    s += parity(s[12:], 52, 43, 86, 88)
    return s


iso = open(ISO, 'rb').read()
iso += bytes(max(-len(iso) % 2048, 4500 * 2048 - len(iso)))       # a minute at least, as the real thing would be longer than our 4 seconds
BIN = os.path.join(OUT, NAME + '.bin')
image = b''.join(sector(n, iso[n * 2048:n * 2048 + 2048]) for n in range(len(iso) // 2048))
if os.path.exists(BIN) and open(BIN, 'rb').read() != image:
    sys.exit('%s exists and is a different disc: raise the number in disc/version.txt and build again' % BIN)
os.makedirs(OUT, exist_ok=True)
open(BIN, 'wb').write(image)
open(os.path.join(OUT, NAME + '.cue'), 'w', newline='\r\n').write('FILE "%s.bin" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n' % NAME)
print('%s: %d sectors' % (os.path.abspath(OUT), len(iso) // 2048))
