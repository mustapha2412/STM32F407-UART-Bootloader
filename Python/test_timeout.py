# test_timeout.py
# Check the 100 ms receive timeout of the bootloader.

import serial
import time
import zlib

PORT = "COM8"
BAUD = 115200

# A correct GET_VER request: 05 51 D8 87 C2 20
GET_VER = bytes([0x05, 0x51, 0xD8, 0x87, 0xC2, 0x20])


def read_reply(ser):
    """Read [STATUS][LEN][DATA][CRC x4] and print it."""
    header = ser.read(2)
    if len(header) < 2:
        print("  -> no reply")
        return
    rest = ser.read(header[1])
    reply = header + rest
    ok = zlib.crc32(header + rest[:-4]).to_bytes(4, "little") == rest[-4:]
    kind = "ACK" if header[0] == 0xA5 else "NACK"
    print(f"  -> {kind}: {reply.hex(' ')}  (CRC {'OK' if ok else 'BAD'})")


ser = serial.Serial(PORT, BAUD, timeout=1)
ser.reset_input_buffer()

# Test 1: a LOST byte.
# Send only the first 3 bytes, wait 300 ms (> 100 ms), then a full GET_VER.
# With the timeout: the 3 bytes are dropped, the full GET_VER gets ACK.
# Without it:       the bootloader mixes both and answers NACK BAD_CRC.
print("Test 1: half a request, pause 300 ms, then a full GET_VER")
ser.write(GET_VER[:3])
time.sleep(0.3)
ser.write(GET_VER)
read_reply(ser)

# Test 2: a SHORT pause inside one request (20 ms < 100 ms).
# The bootloader must wait and accept it as one request -> ACK.
print("Test 2: one GET_VER sent in 2 pieces, 20 ms apart")
ser.write(GET_VER[:3])
time.sleep(0.02)
ser.write(GET_VER[3:])
read_reply(ser)

ser.close()