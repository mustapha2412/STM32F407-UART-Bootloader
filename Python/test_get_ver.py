# test_get_ver.py
# Send a GET_VER message and read the bootloader's answer.

import serial

PORT = "COM8"
BAUD = 115200

ACK  = 0xA5
NACK = 0x7F

ser = serial.Serial(PORT, BAUD, timeout=2)
ser.reset_input_buffer()

# 1. Build GET_VER: length 5, order 0x51, 4 CRC bytes (zeros for now)
message = bytes([0x05, 0x51, 0x00, 0x00, 0x00, 0x00])
ser.write(message)
print("Sent:", message.hex(" "))

# 2. Read the first answer byte: ACK or NACK?
first = ser.read(1)

if len(first) == 0:
    print("No answer (timeout). Is the board in bootloader mode?")

elif first[0] == NACK:
    print("NACK: the bootloader refused the order")

elif first[0] == ACK:
    # 3. ACK: next byte = how many reply bytes follow
    reply_length = ser.read(1)[0]

    # 4. Read the reply bytes
    reply = ser.read(reply_length)
    print("ACK, reply length:", reply_length)
    print("Reply bytes:", reply.hex(" "))

    # 5. 0x10 -> "1.0": high 4 bits = major, low 4 bits = minor
    version = reply[0]
    print(f"Bootloader version: {version >> 4}.{version & 0x0F}")

else:
    print(f"Unexpected byte: {first[0]:02x}")

ser.close()