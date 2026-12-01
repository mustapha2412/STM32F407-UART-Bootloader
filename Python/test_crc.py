# test_crc.py
# Talk to the bootloader with the protocol from the doc:
#   request:  [LEN] [CMD] [DATA...] [CRC x4]
#   reply:    [STATUS] [LEN] [DATA...] [CRC x4]
# CRC = standard CRC-32 (zlib.crc32), sent low byte first.

import serial
import zlib

PORT = "COM8"
BAUD = 115200

# ---- Protocol values (same as the STM32 code) ----
CMD_GET_VER = 0x51
ACK  = 0xA5
NACK = 0x7F

ERROR_NAMES = {
    0x01: "BAD_CRC",
    0x02: "UNKNOWN_CMD",
    0x03: "BAD_LENGTH",
}


def crc32(data):
    """Standard CRC-32, as 4 bytes, low byte first."""
    value = zlib.crc32(data)
    return value.to_bytes(4, "little")


def build_request(command, data=b""):
    """Build [LEN] [CMD] [DATA...] [CRC x4]."""
    length = 1 + len(data) + 4                   # CMD + DATA + CRC
    body = bytes([length, command]) + data       # what the CRC covers
    return body + crc32(body)


def read_reply(ser):
    """Read [STATUS] [LEN] [DATA...] [CRC x4] and check it.
    Returns (status, data), or (None, message) on a problem."""

    # 1. Read STATUS and LEN
    header = ser.read(2)
    if len(header) < 2:
        return None, "no reply (timeout)"

    status, length = header[0], header[1]

    # 2. Read the LEN bytes that follow (DATA + 4 CRC bytes)
    rest = ser.read(length)
    if len(rest) < length:
        return None, "reply cut short"

    data = rest[:-4]          # everything except the last 4 bytes
    received_crc = rest[-4:]  # the last 4 bytes

    # 3. Check the reply's CRC (it covers STATUS + LEN + DATA)
    if crc32(header + data) != received_crc:
        return None, "reply has a bad CRC"

    return status, data


def send_and_show(ser, title, request):
    """Send one request, read the reply, print everything."""
    print(f"--- {title} ---")
    print("Sent:    ", request.hex(" "))

    ser.reset_input_buffer()
    ser.write(request)
    status, data = read_reply(ser)

    if status is None:
        print("Problem: ", data)
    elif status == ACK:
        print("ACK, data:", data.hex(" "))
    elif status == NACK:
        name = ERROR_NAMES.get(data[0], "unknown error")
        print(f"NACK, error 0x{data[0]:02X} ({name})")
    else:
        print(f"Unexpected status byte: 0x{status:02X}")
    print()


# ======================= the 3 tests =======================

ser = serial.Serial(PORT, BAUD, timeout=2)

# Test 1: a correct GET_VER  -> expected: ACK, data 10 (version 1.0)
request = build_request(CMD_GET_VER)
send_and_show(ser, "Test 1: GET_VER", request)

# Test 2: GET_VER with one CRC byte damaged on purpose
#         -> expected: NACK, error 0x01 (BAD_CRC)
damaged = bytearray(build_request(CMD_GET_VER))
damaged[-1] ^= 0xFF        # flip all bits of the last CRC byte
send_and_show(ser, "Test 2: damaged CRC", bytes(damaged))

# Test 3: an unknown command (0x99) with a correct CRC
#         -> expected: NACK, error 0x02 (UNKNOWN_CMD)
request = build_request(0x99)
send_and_show(ser, "Test 3: unknown command", request)

ser.close()