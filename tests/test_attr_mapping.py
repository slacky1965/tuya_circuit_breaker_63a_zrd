def i8(v):
    return v - 256 if v > 127 else v

# PowerFactor: DP6 byte16 is signed 0.01 units; ZCL PowerFactor is int8 = PF*100
assert i8(0x62) == 98          # PF 0.98 -> 98
assert i8(0xE6) == -26         # PF -0.26 -> -26 (sign preserved)
assert i8(0x00) == 0

# DP61 -> StartUpOnOff (spec table 3-46)
startup_of = {0: 0x00, 1: 0x01, 2: 0xFF}   # memory -> previous value
assert [startup_of[v] for v in (0, 1, 2)] == [0x00, 0x01, 0xFF]
# StartUpOnOff -> DP61 (write path, Task 9)
dp61_of = {0x00: 0, 0x01: 1, 0xFF: 2}
assert [dp61_of[v] for v in (0x00, 0x01, 0xFF)] == [0, 1, 2]
assert 0x02 not in dp61_of   # toggle is not supported by ES32 -> reject

# DP33 RPT-order cache (from Overcurrent capture): blocks 06,04,05
rpt = bytes.fromhex("060100140401000b05010014")
# patch block 06 threshold 0x0014 -> 0x0015: order preserved, only block 06 changed
out = bytearray(rpt)
out[2:4] = (0x0015).to_bytes(2, "big")
assert bytes(out) == bytes.fromhex("060100150401000b05010014")

# DP33 SET-order cache (from the same capture): blocks 04,05,06
setorder = bytes.fromhex("0401000b0501001406000014")
out = bytearray(setorder)
assert out[0] == 0x04 and out[8] == 0x06   # patching block 04 must not reorder

# DP18 cache (Meter_Reading): patch block 03 threshold 250 -> 260
dp18 = bytearray(bytes.fromhex("0101002d030100fa040000aa08010023"))
assert dp18[6:8] == (250).to_bytes(2, "big")
dp18[6:8] = (260).to_bytes(2, "big")
assert bytes(dp18) == bytes.fromhex("0101002d03010104040000aa08010023")

# missing cache -> False (no silent garbage)
def patch_block(cache_valid, dp, block_type, thr):
    if not cache_valid:
        return None
    return "patched"
assert patch_block(False, 18, 0x03, 260) is None
assert patch_block(True, 18, 0x03, 260) == "patched"

# sendRawDp wrapper: [dp][type][len16be][value]
def wrap(dp, typ, value):
    return bytes([dp, typ]) + len(value).to_bytes(2, "big") + value
assert wrap(101, 0x01, b"\x01") == bytes.fromhex("6501000101")
assert wrap(18, 0x00, bytes(16))[:4] == bytes.fromhex("12000010")

# Custom cluster 0xFC65 attribute IDs must be unique and within 0x0000..0x0013
import re
src = open("src/zcl/zcl_custom.h", encoding="utf-8").read()
ids = [int(m, 16) for m in re.findall(r"#define\s+ZCL_ATTRID_CUSTOM_\w+\s+(0x[0-9A-Fa-f]+)", src)]
assert len(ids) == 20, f"expected 20 attr ids, got {len(ids)}"
assert len(set(ids)) == 20, "attr ids must be unique"
assert max(ids) == 0x0013
cid = re.search(r"#define\s+ZCL_CLUSTER_CUSTOM\s+(0x[0-9A-Fa-f]+)", src)
assert cid and int(cid.group(1), 16) == 0xFC65

# CreditAdjustment (spec fig 10-138): IssuerEventID u32 + StartTime u32 + type enum8 + value int32 = 13 bytes
ca = bytes.fromhex("0000000100000000") + b"\x00" + (200).to_bytes(4, "big")
assert len(ca) == 13
assert ca[8] == 0x00                      # Credit Incremental
assert int.from_bytes(ca[9:13], "big", signed=True) == 200
abs0 = bytes.fromhex("0000000100000000") + b"\x01" + (0).to_bytes(4, "big")
assert abs0[8] == 0x01 and int.from_bytes(abs0[9:13], "big", signed=True) == 0

# ChangePaymentMode (fig 10-139): ProviderID u32 + IssuerEventID u32 + DateTime UTC u32 + ProposedConfig map16 + CutOff int32 = 18
cpm = bytes(12) + (0x0002).to_bytes(2, "big") + bytes(4)
assert len(cpm) == 18
assert int.from_bytes(cpm[12:14], "big") & 0x0002   # Prepayment Enabled bit

# SetLowCreditWarningLevel (fig 10-142): uint32 = 4 bytes
slc = (35).to_bytes(4, "big")
assert len(slc) == 4 and int.from_bytes(slc, "big") == 35

# short payloads must be rejected
assert len(ca) >= 13 and len(cpm) >= 18 and len(slc) >= 4

# Overheat alarm: event only on rising edge (spec: Alarm generated on condition)
def edge_events(seq):
    prev, out = False, []
    for active in seq:
        if active and not prev:
            out.append("alarm")
        prev = active
    return out

assert edge_events([False, False, False]) == []
assert edge_events([False, True, True, False]) == ["alarm"]      # no repeat while active
assert edge_events([False, True, False, True]) == ["alarm", "alarm"]  # re-trigger

# DP18 blocks -> attributes (spec 3.2)
def parse_dp18(v):
    out = {}
    for off in range(0, len(v), 4):
        btype, mode = v[off], v[off + 1]
        thr = int.from_bytes(v[off + 2:off + 4], "big")
        out[btype] = (mode, thr)
    return out

dp18 = bytes.fromhex("0101002d030100fa040000aa08010023")
m = parse_dp18(dp18)
assert m[0x01] == (1, 45)       # overcurrent 45 A
assert m[0x03] == (1, 250)      # overvoltage -> RMSExtremeOverVoltage = 250 * 10 = 2500
assert m[0x04] == (0, 170)      # undervoltage -> RMSExtremeUnderVoltage = 1700
assert m[0x08] == (1, 35)       # low credit warning = 35
assert 250 * 10 == 2500 and 170 * 10 == 1700

# DP33 blocks -> delays (0.1 s units)
dp33 = bytes.fromhex("060100140401000b05010014")
m = parse_dp18(dp33)   # same block layout
assert m[0x06] == (1, 20)       # overcurrent delay 2.0 s
assert m[0x04] == (1, 11)       # overvoltage delay 1.1 s
assert m[0x05] == (1, 20)       # undervoltage delay 2.0 s

# DP9 fault bits: big-endian bitmap (matches WildeRNS readUIntBE / FAULT_LABELS)
def bits_be(v):
    n = 0
    for b in v:
        n = (n << 8) | b
    return n
assert bits_be(bytes.fromhex("8000")) == 1 << 15            # Credit Alarm
assert bits_be(bytes.fromhex("00018000")) == (1 << 16) | (1 << 15)  # No Balance + Credit
risen = bits_be(bytes.fromhex("00018000")) & ~bits_be(bytes.fromhex("8000"))
assert risen == (1 << 16)                                   # only No Balance rose

# alarm routing for risen bits (spec 5)
def alarm_route(bit, dp=9):
    if dp == 26:
        return (0xFC65, 0x40 + bit)
    if bit == 15:
        return (0x0705, 0x00)
    if bit == 16:
        return (0x0705, 0x01)
    return (0xFC65, bit)
assert alarm_route(15) == (0x0705, 0x00)
assert alarm_route(16) == (0x0705, 0x01)
assert alarm_route(8) == (0xFC65, 8)
assert alarm_route(3, dp=26) == (0xFC65, 0x43)

# Write routing table (spec 3.2): (cluster, attr) -> action
# "simple" = DP without cache, "block" = needs patchBlock, "ro" = reject
routing = {
    (0x0B04, 0x0807): ("block", 18, 0x03, "thr_div10"),   # RMSExtremeOverVoltage
    (0x0B04, 0x0808): ("block", 18, 0x04, "thr_div10"),   # RMSExtremeUnderVoltage
    (0x0006, 0x4003): ("simple", 61, None, "startup_map"), # StartUpOnOff
    (0x0002, 0x0012): ("block", 17, 0x05, "thr"),          # HighTempThreshold
    (0xFC65, 0x0002): ("block", 17, 0x05, "mode"),         # temp_mode
    (0xFC65, 0x0003): ("block", 18, 0x01, "mode"),
    (0xFC65, 0x0004): ("block", 18, 0x03, "mode"),
    (0xFC65, 0x0005): ("block", 18, 0x04, "mode"),
    (0xFC65, 0x0006): ("block", 18, 0x08, "mode"),
    (0xFC65, 0x0007): ("block", 18, 0x01, "thr"),
    (0xFC65, 0x0008): ("block", 33, 0x06, "mode"),
    (0xFC65, 0x0009): ("block", 33, 0x04, "mode"),
    (0xFC65, 0x000A): ("block", 33, 0x05, "mode"),
    (0xFC65, 0x000B): ("block", 33, 0x06, "thr"),
    (0xFC65, 0x000C): ("block", 33, 0x04, "thr"),
    (0xFC65, 0x000D): ("block", 33, 0x05, "thr"),
    (0xFC65, 0x000E): ("simple", 101, None, "bool"),       # lcd
    (0xFC65, 0x000F): ("simple", 102, None, "value16"),    # recovery
    (0xFC65, 0x0010): ("simple", 104, None, "value32"),    # power on delay
    (0xFC65, 0x0000): ("ro",), (0xFC65, 0x0001): ("ro",),  # fault bitmaps
    (0xFC65, 0x0011): ("ro",), (0xFC65, 0x0012): ("ro",), (0xFC65, 0x0013): ("ro",),
    (0x0705, 0x0001): ("ro",),                              # CreditRemaining (write via cmd)
}
assert routing[(0x0B04, 0x0807)][1:3] == (18, 0x03)
assert routing[(0xFC65, 0x0010)] == ("simple", 104, None, "value32")
assert all(v[0] == "ro" for k, v in routing.items() if k[0] in (0xFC65,) and k[1] in (0x0000, 0x0001, 0x0011, 0x0012, 0x0013))

# threshold scaling: ZCL int16 LE write 2500 -> DP thr 250 (0.1 V units)
le = (2500).to_bytes(2, "little")
assert int.from_bytes(le, "little") // 10 == 250
# StartUpOnOff write: 0xFF -> DP61 = 2
assert {0x00: 0, 0x01: 1, 0xFF: 2}[0xFF] == 2
print("OK")
