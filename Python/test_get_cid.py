# test_get_cid.py
# Read the chip ID (DBGMCU_IDCODE) through the bootloader.

import serial
import bl_link

ser = serial.Serial("COM8", 115200, timeout=2)

status, data = bl_link.send_command(ser, bl_link.CMD_GET_CID)

if status == bl_link.ACK:
    idcode = int.from_bytes(data, "little")   # 4 bytes -> one number
    dev_id = idcode & 0xFFF                    # bits 11:0
    rev_id = idcode >> 16                      # bits 31:16

    print(f"IDCODE: 0x{idcode:08X}")
    print(f"DEV_ID: 0x{dev_id:03X}", "(STM32F405/407/415/417)" if dev_id == 0x413 else "")
    print(f"REV_ID: 0x{rev_id:04X}")
elif status == bl_link.NACK:
    print(bl_link.nack_text(data))
else:
    print("Problem:", data)

ser.close()