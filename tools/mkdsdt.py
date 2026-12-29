#!/usr/bin/env python3
# Собирает AML для нашего DSDT и печатает C-заголовок: массив dsdt_aml +
# смещения полей _CRS (build/dsdt_aml.h; подключается из src/acpi.c).
# ASL-эквивалент:
#   Name (_S5, Package (4) { 0, 0, 0, 0 })
#   Scope (\_SB) {
#     Device (PCI0) {
#       Name (_HID, EisaId ("PNP0A03"))
#       Name (_ADR, 0)
#       Name (_CRS, ResourceTemplate () {
#         WordBusNumber (..., 0, 0x0000, 0x00FF, 0, 0x0100)
#         WordIO (..., EntireRange, 0, 0x0D00, 0xFFFF, 0, 0xF300)
#         DWordMemory (..., NonCacheable, ReadWrite, 0, 0x80000000, 0xFEBFFFFF, 0, 0x7EC00000)
#       })
#     }
#     Device (MRES) {
#       Name (_HID, EisaId ("PNP0C02"))
#       Name (_UID, 0)
#       Name (_CRS, ResourceTemplate () { Memory32Fixed (ReadWrite, 0xE0000000, 0x10000000) })
#     }
#   }
import struct

def pkglen(payload: bytes) -> bytes:
    n = len(payload) + 1 if len(payload) < 63 else len(payload) + 2
    if n < 64:
        return bytes([n]) + payload
    return bytes([0x40 | (n & 0x0F), (n >> 4) & 0xFF]) + payload

def name(seg: str, value: bytes) -> bytes:
    return bytes([0x08]) + seg.encode() + value

def dword_const(v: int) -> bytes:
    return bytes([0x0C]) + struct.pack('<I', v)

def eisa_id(s: str) -> bytes:      # "PNP0A03" -> байты AML DWordConst (LE, как iasl)
    p = ((ord(s[0]) - 0x40) << 26) | ((ord(s[1]) - 0x40) << 21) | \
        ((ord(s[2]) - 0x40) << 16) | int(s[3:], 16)
    sw = struct.unpack('>I', struct.pack('<I', p))[0]
    return dword_const(sw)

def buffer(data: bytes) -> bytes:
    return bytes([0x11]) + pkglen(bytes([0x0A, len(data)]) + data)

def device(nm: str, body: bytes) -> bytes:
    return bytes([0x5B, 0x82]) + pkglen(nm.encode() + body)

def word_bus(min_, max_, len_) -> bytes:
    return bytes([0x88, 0x0D, 0x00, 0x02, 0x0C, 0x00]) + struct.pack('<HHHHH', 0, min_, max_, 0, len_)

def word_io(min_, max_, len_) -> bytes:
    return bytes([0x88, 0x0D, 0x00, 0x01, 0x0C, 0x03]) + struct.pack('<HHHHH', 0, min_, max_, 0, len_)

def dword_mem(min_, max_, len_) -> bytes:
    return bytes([0x87, 0x17, 0x00, 0x00, 0x0C, 0x01]) + struct.pack('<IIIII', 0, min_, max_, 0, len_)

def mem32_fixed(addr, len_, rw=1) -> bytes:
    return bytes([0x86, 0x09, 0x00, rw]) + struct.pack('<II', addr, len_)

end = bytes([0x79, 0x00])

s5 = name("_S5_", bytes([0x12]) + pkglen(bytes([0x04, 0, 0, 0, 0])))

wb = word_bus(0x0000, 0x00FF, 0x0100)
wio = word_io(0x0D00, 0xFFFF, 0xF300)
wdm = dword_mem(0x80000000, 0xFEBFFFFF, 0x7EC00000)
crs_data = wb + wio + wdm + end
crs_pci = buffer(crs_data)
pci0 = device("PCI0",
              name("_HID", eisa_id("PNP0A03")) +
              name("_ADR", bytes([0x00])) +
              name("_CRS", crs_pci))

crs_mres = buffer(mem32_fixed(0xE0000000, 0x10000000) + end)
mres = device("MRES",
              name("_HID", eisa_id("PNP0C02")) +
              name("_UID", bytes([0x00])) +
              name("_CRS", crs_mres))

scope = bytes([0x10]) + pkglen(bytes([0x5C]) + b"_SB_" + pci0 + mres)
aml = s5 + scope

# смещения полей _CRS внутри aml: acpi.c патчит окна PCI0 из board
base = aml.index(crs_data)
off = {
    "AML_IO_MIN":  base + len(wb) + 8,
    "AML_IO_MAX":  base + len(wb) + 10,
    "AML_IO_LEN":  base + len(wb) + 14,
    "AML_MEM_MIN": base + len(wb) + len(wio) + 10,
    "AML_MEM_MAX": base + len(wb) + len(wio) + 14,
    "AML_MEM_LEN": base + len(wb) + len(wio) + 22,
}

print("/* сгенерировано tools/mkdsdt.py — руками не править */")
print("#ifndef DSDT_AML_H")
print("#define DSDT_AML_H")
for k, v in off.items():
    print("#define %-11s %d" % (k, v))
print("")
print("static const u8 dsdt_aml[] = {")
for i in range(0, len(aml), 12):
    print("    " + " ".join("0x%02X," % b for b in aml[i:i + 12]))
print("};")
print("")
print("#endif")
