# test_get_help.py
# Ask the bootloader which commands it supports.

import serial
import bl_link     # our shared module (bl_link.py, same folder)

ser = serial.Serial("COM8", 115200, timeout=2)

status, data = bl_link.send_command(ser, bl_link.CMD_GET_HELP)

if status == bl_link.ACK:
    print(f"ACK: {len(data)} supported commands")
    for code in data:
        name = bl_link.COMMAND_NAMES.get(code, "unknown")
        print(f"  0x{code:02X}  {name}")
elif status == bl_link.NACK:
    print(bl_link.nack_text(data))
else:
    print("Problem:", data)

ser.close()