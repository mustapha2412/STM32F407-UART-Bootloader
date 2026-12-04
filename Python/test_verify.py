# test_verify.py
# Check that the app in flash is identical to the .bin file, using VERIFY_APP.

import zlib
import serial
import bl_link

PORT = "COM8"
BAUD = 115200
BIN  = r"C:\STM32\STM32F407-UART-Bootloader\app_green\Debug\app_green.bin"

# 1. Read the file and pad it exactly like flash_app.py does
with open(BIN, "rb") as f:
    image = f.read()
while len(image) % 4 != 0:
    image += b"\xFF"

expected = zlib.crc32(image) & 0xFFFFFFFF          # CRC computed by the PC
print(f"File : {len(image)} bytes, CRC = 0x{expected:08X}")

ser = serial.Serial(PORT, BAUD, timeout=10)       # big apps take a few seconds

def verify(size):
    """Send VERIFY_APP(size) and return (status, data)."""
    return bl_link.send_command(ser, bl_link.CMD_VERIFY_APP, size.to_bytes(4, "little"))

# 2. Real test: same size as the file
status, data = verify(len(image))
if status == bl_link.ACK:
    flash_crc = int.from_bytes(data, "little")
    print(f"Flash: CRC = 0x{flash_crc:08X}")
    print("MATCH ✔ the app in flash is identical to the file"
          if flash_crc == expected else "DIFFERENT ✘")
else:
    print("FAILED:", bl_link.nack_text(data) if status == bl_link.NACK else data)

# 3. One more byte → the CRC must change (proves the CRC really reads flash)
status, data = verify(len(image) + 4)
print(f"\nSize +4    : CRC = 0x{int.from_bytes(data, 'little'):08X}  (must be different)")

# 4. Refusals
status, data = verify(0)
print("Size 0     :", bl_link.nack_text(data))      # expect ADDR_NOT_ALLOWED
status, data = verify(0x00100000)                   # 1 MB > 992 KB
print("Size 1 MB  :", bl_link.nack_text(data))      # expect ADDR_NOT_ALLOWED
status, data = bl_link.send_command(ser, bl_link.CMD_VERIFY_APP, b"\x00\x03")
print("Bad length :", bl_link.nack_text(data))      # expect BAD_LENGTH

ser.close()