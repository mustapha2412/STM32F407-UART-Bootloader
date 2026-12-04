# test_erase.py
# Test the FLASH_ERASE command: refused requests first, then a real erase.

import serial
import time
import bl_link

ser = serial.Serial("COM8", 115200, timeout=2)


def try_erase(title, data):
    """Send FLASH_ERASE with the given DATA bytes and print the answer."""
    start = time.time()
    status, reply = bl_link.send_command(ser, bl_link.CMD_FLASH_ERASE, bytes(data))
    took = time.time() - start

    if status == bl_link.ACK:
        print(f"{title:<40} -> ACK  ({took:.2f} s)")
    elif status == bl_link.NACK:
        print(f"{title:<40} -> {bl_link.nack_text(reply)}")
    else:
        print(f"{title:<40} -> Problem: {reply}")


# ---- Requests that MUST be refused (nothing gets erased) ----
try_erase("Sector 0 (bootloader!)",        [0, 1])
try_erase("Sector 1 (bootloader!)",        [1, 1])
try_erase("Sectors 10..12 (past the end)", [10, 3])
try_erase("Count = 0",                     [2, 0])
try_erase("Only 1 data byte (bad length)", [2])

# ---- A real erase: sector 2 (app_green) ----
ser.timeout = 30      # erasing can take a few seconds
try_erase("Sector 2 (real erase)",         [2, 1])

ser.close()