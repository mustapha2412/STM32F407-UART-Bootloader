# flash_app.py
# Install an application with the bootloader: erase, then write the .bin
# in 128-byte chunks. Usage:  python flash_app.py  [path/to/app.bin]

import sys
import time
import serial
import bl_link

PORT = "COM8"
BAUD = 115200

APP_START  = 0x08008000   # where the app lives (sector 2)
CHUNK_SIZE = 128          # max data bytes per MEM_WRITE

# Size of each application sector, from sector 2 to sector 11
APP_SECTORS = [16, 16, 64, 128, 128, 128, 128, 128, 128, 128]   # in KB

# Default file: app_green.bin (built by CubeIDE)
DEFAULT_BIN = r"C:\STM32\STM32F407-UART-Bootloader\app_green\Debug\app_green.bin"


def sectors_needed(size):
    """How many sectors, starting at sector 2, hold 'size' bytes."""
    total = 0
    for count, kb in enumerate(APP_SECTORS, start=1):
        total += kb * 1024
        if size <= total:
            return count
    raise ValueError("The app is bigger than the 992 KB application zone")


# ---------------- 1. Read the .bin file ----------------
path = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_BIN
with open(path, "rb") as f:          # "rb" = read raw bytes
    image = f.read()
print(f"File: {path}")
print(f"Size: {len(image)} bytes")

# ---------------- 2. Pad to a multiple of 4 with 0xFF ----------------
while len(image) % 4 != 0:
    image += b"\xFF"                 # 0xFF = erased flash: changes nothing

ser = serial.Serial(PORT, BAUD, timeout=2)

# ---------------- 3. Erase the sectors the app needs ----------------
count = sectors_needed(len(image))
print(f"Erasing sectors 2 to {2 + count - 1} ...", end=" ", flush=True)

ser.timeout = 30                     # erasing can take several seconds
status, reply = bl_link.send_command(ser, bl_link.CMD_FLASH_ERASE, bytes([2, count]))
ser.timeout = 2

if status != bl_link.ACK:
    print("FAILED:", bl_link.nack_text(reply) if status == bl_link.NACK else reply)
    sys.exit(1)
print("OK")

# ---------------- 4. Write the app, chunk by chunk ----------------
start = time.time()
chunks = (len(image) + CHUNK_SIZE - 1) // CHUNK_SIZE

for n in range(chunks):
    offset  = n * CHUNK_SIZE
    chunk   = image[offset : offset + CHUNK_SIZE]
    address = APP_START + offset

    payload = address.to_bytes(4, "little") + chunk
    status, reply = bl_link.send_command(ser, bl_link.CMD_MEM_WRITE, payload)

    if status != bl_link.ACK:
        print(f"\nChunk {n + 1} at 0x{address:08X} FAILED:",
              bl_link.nack_text(reply) if status == bl_link.NACK else reply)
        sys.exit(1)

    # Progress bar
    done = n + 1
    bar = "#" * (done * 20 // chunks)
    print(f"\rWriting [{bar:<20}] {done}/{chunks} chunks", end="", flush=True)

print(f"\nDone: {len(image)} bytes written in {time.time() - start:.2f} s")
print("Press the BLACK reset button to start the new app.")

ser.close()