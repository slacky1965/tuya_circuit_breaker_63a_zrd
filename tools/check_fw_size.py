#!/usr/bin/env python3
import os
import sys

if len(sys.argv) < 3:
    print("Usage: check_fw_size.py <file> <max_hex>")
    sys.exit(2)

path = sys.argv[1]
lim = int(sys.argv[2], 0)
sz = os.path.getsize(path)

if sz > lim:
    print("WARNING: Firmware 0x{:X} exceeds {}. DELETED.".format(sz, sys.argv[2]))
    os.remove(path)
    sys.exit(1)

print("OK: Firmware 0x{:X}, headroom {} bytes.".format(sz, lim - sz))
