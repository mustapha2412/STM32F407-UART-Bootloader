# bl_host.py
# Host tool for the STM32F407 UART bootloader: one menu for every command.
# Usage:  python bl_host.py

import time
import zlib
import serial
import bl_link

PORT = "COM8"
BAUD = 115200

APP_START   = 0x08008000                                    # app zone = sector 2
CHUNK_SIZE  = 128                                           # max data per MEM_WRITE
APP_SECTORS = [16, 16, 64, 128, 128, 128, 128, 128, 128, 128]   # KB, sectors 2..11

# Short names for the two apps (you can also type a full path)
APPS = {
    "green": r"C:\STM32\STM32F407-UART-Bootloader\app_green\Debug\app_green.bin",
    "red":   r"C:\STM32\STM32F407-UART-Bootloader\app_red\Debug\app_red.bin",
}


# ===================== Helpers =====================

def run(ser, command, data=b"", timeout=2):
    """Send one command. Returns (True, data) on ACK, (False, data) otherwise."""
    ser.timeout = timeout
    status, reply = bl_link.send_command(ser, command, data)
    ser.timeout = 2
    if status == bl_link.ACK:
        return True, reply
    if status == bl_link.NACK:
        print("  " + bl_link.nack_text(reply))
    else:
        print("  ERROR:", reply)              # timeout or bad frame CRC
    return False, reply


def load_image(name):
    """Read a .bin (short name or full path) and pad it to a multiple of 4."""
    path = APPS.get(name, name)
    with open(path, "rb") as f:
        image = f.read()
    while len(image) % 4 != 0:
        image += b"\xFF"                      # 0xFF = erased flash
    print(f"  File: {path} ({len(image)} bytes)")
    return image


def ask_image():
    """Ask the user which app to use. Returns the image, or None."""
    name = input("  App (green / red / full path): ").strip()
    try:
        return load_image(name)
    except OSError:
        print("  File not found")
        return None


def sectors_needed(size):
    """How many sectors, from sector 2, are needed for 'size' bytes."""
    total = 0
    for count, kb in enumerate(APP_SECTORS, start=1):
        total += kb * 1024
        if size <= total:
            return count
    raise ValueError("App bigger than 992 KB")


# ===================== One function per command =====================

def get_ver(ser):
    ok, data = run(ser, bl_link.CMD_GET_VER)
    if ok:
        print(f"  Bootloader version {data[0] >> 4}.{data[0] & 0xF}  (0x{data[0]:02X})")


def get_help(ser):
    ok, data = run(ser, bl_link.CMD_GET_HELP)
    if ok:
        print("  Supported commands:")
        for code in data:
            print(f"    0x{code:02X}  {bl_link.COMMAND_NAMES.get(code, '?')}")


def get_cid(ser):
    ok, data = run(ser, bl_link.CMD_GET_CID)
    if ok:
        idcode = int.from_bytes(data, "little")
        dev_id = idcode & 0xFFF               # bits 11:0  = device ID
        rev_id = idcode >> 16                 # bits 31:16 = revision
        name = "STM32F405/407" if dev_id == 0x413 else "unknown"
        print(f"  IDCODE 0x{idcode:08X} → DEV_ID 0x{dev_id:03X} ({name}), REV_ID 0x{rev_id:04X}")


def get_rdp(ser):
    ok, data = run(ser, bl_link.CMD_GET_RDP_STATUS)
    if ok:
        rdp = data[0]
        level = {0xAA: "level 0 (no protection)", 0xCC: "level 2 (chip locked FOREVER)"}
        print(f"  RDP 0x{rdp:02X} → {level.get(rdp, 'level 1 (read protected)')}")


def erase(ser, first, count):
    print(f"  Erasing sectors {first} to {first + count - 1} ...", end=" ", flush=True)
    start = time.time()
    ok, _ = run(ser, bl_link.CMD_FLASH_ERASE, bytes([first, count]), timeout=30)
    if ok:
        print(f"OK ({time.time() - start:.2f} s)")
    return ok


def write_image(ser, image):
    chunks = (len(image) + CHUNK_SIZE - 1) // CHUNK_SIZE
    start = time.time()
    for n in range(chunks):
        offset  = n * CHUNK_SIZE
        address = APP_START + offset
        payload = address.to_bytes(4, "little") + image[offset : offset + CHUNK_SIZE]
        ok, _ = run(ser, bl_link.CMD_MEM_WRITE, payload)
        if not ok:
            print(f"  Chunk {n + 1} at 0x{address:08X} failed")
            return False
        bar = "#" * ((n + 1) * 20 // chunks)
        print(f"\r  Writing [{bar:<20}] {n + 1}/{chunks}", end="", flush=True)
    print(f"\n  {len(image)} bytes written in {time.time() - start:.2f} s")
    return True


def verify(ser, image):
    expected = zlib.crc32(image) & 0xFFFFFFFF            # CRC of the file (PC)
    ok, data = run(ser, bl_link.CMD_VERIFY_APP,
                   len(image).to_bytes(4, "little"), timeout=10)
    if not ok:
        return False
    flash_crc = int.from_bytes(data, "little")           # CRC of the flash (STM32)
    match = (flash_crc == expected)
    print(f"  File 0x{expected:08X} / Flash 0x{flash_crc:08X} → "
          + ("MATCH ✔" if match else "DIFFERENT ✘"))
    return match


def jump(ser):
    ok, _ = run(ser, bl_link.CMD_JUMP_APP)
    if ok:
        print("  ACK → the app is running. The bootloader no longer answers.")
        print("  To come back: hold BLUE, press BLACK, release BLUE.")
    return ok


def install(ser, image):
    """ERASE → WRITE → VERIFY → JUMP. Stops at the first failure."""
    print("\n  [1/4] ERASE");  
    if not erase(ser, 2, sectors_needed(len(image))):
        return
    print("  [2/4] WRITE")
    if not write_image(ser, image):
        return
    print("  [3/4] VERIFY")
    if not verify(ser, image):
        print("  App is NOT correct → JUMP refused")
        return
    print("  [4/4] JUMP")
    jump(ser)


# ===================== Menu =====================

MENU = """
========== STM32F407 UART Bootloader ==========
 1  GET_VER          5  FLASH_ERASE
 2  GET_HELP         6  MEM_WRITE (write a .bin)
 3  GET_CID          7  VERIFY_APP
 4  GET_RDP_STATUS   8  JUMP_APP
 9  INSTALL an app  (erase + write + verify + jump)
 0  Quit
==============================================="""

def main():
    ser = serial.Serial(PORT, BAUD, timeout=2)
    print(f"Connected to {PORT} at {BAUD} baud")

    while True:
        print(MENU)
        choice = input("Choice: ").strip()

        if choice == "1":
            get_ver(ser)
        elif choice == "2":
            get_help(ser)
        elif choice == "3":
            get_cid(ser)
        elif choice == "4":
            get_rdp(ser)
        elif choice == "5":
            try:
                first = int(input("  First sector (2-11): "))
                count = int(input("  Number of sectors: "))
            except ValueError:
                print("  Please type a number")
                continue
            erase(ser, first, count)          # the bootloader checks the range
        elif choice == "6":
            image = ask_image()
            if image:
                write_image(ser, image)
        elif choice == "7":
            image = ask_image()
            if image:
                verify(ser, image)
        elif choice == "8":
            jump(ser)
        elif choice == "9":
            image = ask_image()
            if image:
                install(ser, image)
        elif choice == "0":
            break
        else:
            print("  Unknown choice")

    ser.close()
    print("Bye")


if __name__ == "__main__":
    main()