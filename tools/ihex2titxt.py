#!/usr/bin/env python3
# encoding: utf-8
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 LiubomyrPater
#
# Convert an Intel HEX file to TI-TXT format, as used by ChronosTool.py.
# Fallback for systems where srecord's srec_cat is not available.
#
# usage: ihex2titxt.py <input.hex> <output.txt>

import sys


def read_ihex(filename):
    mem = {}
    base = 0
    with open(filename) as f:
        for lineno, line in enumerate(f, 1):
            line = line.strip()
            if not line:
                continue
            if line[0] != ':':
                sys.exit("%s:%d: not an Intel HEX record" % (filename, lineno))
            rec = bytes.fromhex(line[1:])
            if sum(rec) & 0xff:
                sys.exit("%s:%d: checksum error" % (filename, lineno))
            count, addr, rtype = rec[0], (rec[1] << 8) | rec[2], rec[3]
            data = rec[4:4 + count]
            if rtype == 0x00:
                for i, b in enumerate(data):
                    mem[base + addr + i] = b
            elif rtype == 0x01:
                break
            elif rtype == 0x02:
                base = ((data[0] << 8) | data[1]) << 4
            elif rtype == 0x04:
                base = ((data[0] << 8) | data[1]) << 16
            # 0x03 and 0x05 (start address) are not needed for TI-TXT
    return mem


def write_titxt(mem, filename):
    with open(filename, 'w') as f:
        prev = None
        line = []
        for addr in sorted(mem):
            if prev is None or addr != prev + 1:
                if line:
                    f.write(' '.join(line) + '\n')
                    line = []
                f.write('@%04X\n' % addr)
            line.append('%02X' % mem[addr])
            if len(line) == 16:
                f.write(' '.join(line) + '\n')
                line = []
            prev = addr
        if line:
            f.write(' '.join(line) + '\n')
        f.write('q\n')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit("usage: %s <input.hex> <output.txt>" % sys.argv[0])
    write_titxt(read_ihex(sys.argv[1]), sys.argv[2])
