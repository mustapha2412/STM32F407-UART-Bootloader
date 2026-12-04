# bl_link.py
# Shared code to talk to the bootloader (see the protocol doc):
#   request:  [LEN] [CMD] [DATA...] [CRC x4]
#   reply:    [STATUS] [LEN] [DATA...] [CRC x4]
# Other scripts use it with:  import bl_link

import zlib

# ---------------- Reply status ----------------
ACK  = 0xA5
NACK = 0x7F

# ---------------- Command codes ----------------
CMD_GET_VER  = 0x51
CMD_GET_HELP = 0x52
CMD_GET_CID  = 0x53
CMD_GET_RDP_STATUS = 0x54
CMD_FLASH_ERASE = 0x56
CMD_MEM_WRITE = 0x57
CMD_VERIFY_APP = 0x58
CMD_JUMP_APP = 0x55


# Names, to print codes in plain words
COMMAND_NAMES = {
    0x51: "GET_VER",
    0x52: "GET_HELP",
    0x53: "GET_CID",
    0x54: "GET_RDP_STATUS",
    0x55: "JUMP_APP",
    0x56: "FLASH_ERASE",
    0x57: "MEM_WRITE",
    0x58: "VERIFY_APP",
}

ERROR_NAMES = {
    0x01: "BAD_CRC",
    0x02: "UNKNOWN_CMD",
    0x03: "BAD_LENGTH",
    0x04: "ADDR_NOT_ALLOWED",
    0x05: "FLASH_ERROR",
    0x06: "NO_VALID_APP",
    0x06: "NO_VALID_APP", 
}


def crc32(data):
    """Standard CRC-32, as 4 bytes, low byte first."""
    return zlib.crc32(data).to_bytes(4, "little")


def build_request(command, data=b""):
    """Build [LEN] [CMD] [DATA...] [CRC x4]."""
    length = 1 + len(data) + 4                 # CMD + DATA + CRC
    body = bytes([length, command]) + data     # what the CRC covers
    return body + crc32(body)


def read_reply(ser):
    """Read [STATUS] [LEN] [DATA...] [CRC x4] and check its CRC.
    Returns (status, data), or (None, problem_text)."""
    header = ser.read(2)
    if len(header) < 2:
        return None, "no reply (timeout)"

    status, length = header[0], header[1]

    rest = ser.read(length)
    if len(rest) < length:
        return None, "reply cut short"

    data = rest[:-4]
    if crc32(header + data) != rest[-4:]:
        return None, "reply has a bad CRC"

    return status, data


def send_command(ser, command, data=b""):
    """Send one request and return its reply: (status, data)."""
    ser.reset_input_buffer()
    ser.write(build_request(command, data))
    return read_reply(ser)


def nack_text(data):
    """Turn a NACK's data byte into a readable error."""
    code = data[0]
    return f"NACK 0x{code:02X} ({ERROR_NAMES.get(code, 'unknown error')})"