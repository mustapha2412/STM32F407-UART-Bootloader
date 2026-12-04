# test_jump.py
# python test_jump.py        → normal jump: green must blink
# python test_jump.py noapp  → erase the app first: must get NO_VALID_APP

import sys
import serial
import bl_link

ser = serial.Serial("COM8", 115200, timeout=30)

# 1. Bad length → BAD_LENGTH
status, data = bl_link.send_command(ser, bl_link.CMD_JUMP_APP, b"\x00")
print("Bad length :", bl_link.nack_text(data))

# 2. Optional: erase the app, so there is nothing valid to jump to
if len(sys.argv) > 1 and sys.argv[1] == "noapp":
    status, data = bl_link.send_command(ser, bl_link.CMD_FLASH_ERASE, bytes([2, 1]))
    print("Erase app  :", "OK" if status == bl_link.ACK else bl_link.nack_text(data))

# 3. The jump
status, data = bl_link.send_command(ser, bl_link.CMD_JUMP_APP)
if status == bl_link.ACK:
    print("JUMP_APP   : ACK → the app is starting, look at the board")
else:
    print("JUMP_APP   :", bl_link.nack_text(data) if status == bl_link.NACK else data)

ser.close()