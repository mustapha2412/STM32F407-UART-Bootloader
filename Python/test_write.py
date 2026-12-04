# test_write.py
# Test MEM_WRITE in sector 4 (0x08010000), so app_green stays safe.

import serial
import bl_link

ser = serial.Serial("COM8", 115200, timeout=2)


def write(title, address, data):
    """Send MEM_WRITE: 4 address bytes (little-endian) + the data."""
    payload = address.to_bytes(4, "little") + bytes(data)
    status, reply = bl_link.send_command(ser, bl_link.CMD_MEM_WRITE, payload)

    if status == bl_link.ACK:
        print(f"{title:<42} -> ACK")
    elif status == bl_link.NACK:
        print(f"{title:<42} -> {bl_link.nack_text(reply)}")
    else:
        print(f"{title:<42} -> Problem: {reply}")


# 0. Start clean: erase sector 4
ser.timeout = 30
status, reply = bl_link.send_command(ser, bl_link.CMD_FLASH_ERASE, bytes([4, 1]))
print("Erase sector 4                             ->", "ACK" if status == bl_link.ACK else reply)
ser.timeout = 2

# 1. Requests that MUST be refused
write("Bootloader zone 0x08000000",  0x08000000, [0x11] * 8)
write("Unaligned address 0x08010002", 0x08010002, [0x11] * 8)
write("3 data bytes (not x4)",        0x08010000, [0x11] * 3)
write("132 data bytes (> 128)",       0x08010000, [0x11] * 132)
write("Past the end 0x080FFFFC + 8",  0x080FFFFC, [0x11] * 8)

# 2. Real writes
write("8 bytes at 0x08010000",        0x08010000,
      [0x78, 0x56, 0x34, 0x12, 0xBE, 0xBA, 0xFE, 0xCA])
write("128 bytes at 0x08010100",      0x08010100, list(range(128)))

# 3. Write again on the same (not erased) place -> must fail
write("Again at 0x08010000 (not erased)", 0x08010000, [0x00, 0x00, 0xFF, 0xFF])

ser.close()