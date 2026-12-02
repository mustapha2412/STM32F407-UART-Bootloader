# test_get_rdp.py
# Read the flash read-protection level (RDP) through the bootloader.

import serial
import bl_link

ser = serial.Serial("COM8", 115200, timeout=2)

status, data = bl_link.send_command(ser, bl_link.CMD_GET_RDP_STATUS)

if status == bl_link.ACK:
    rdp = data[0]
    if rdp == 0xAA:
        level = "Level 0: no protection (development)"
    elif rdp == 0xCC:
        level = "Level 2: PERMANENT protection, debug disabled"
    else:
        level = "Level 1: flash cannot be read by a debugger"
    print(f"RDP byte: 0x{rdp:02X}")
    print(level)
elif status == bl_link.NACK:
    print(bl_link.nack_text(data))
else:
    print("Problem:", data)

ser.close()