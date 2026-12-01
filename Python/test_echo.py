# test_echo.py
# Send exact bytes to the STM32 and read back the echo.

import serial   # pyserial library

PORT = "COM8"      # the CP2102 adapter
BAUD = 115200      # same as the STM32

# 1. Open the COM port (timeout = wait at most 2 s when reading)
ser = serial.Serial(PORT, BAUD, timeout=2)

# 2. Throw away anything already waiting (like "Bootloader ready")
ser.reset_input_buffer()

# 3. Build the message: length, order, 4 CRC bytes (zeros for now)
message = bytes([0x05, 0x51, 0x00, 0x00, 0x00, 0x00])

# 4. Send it
ser.write(message)
print("Sent:    ", message.hex(" "))

# 5. Read back the same number of bytes (the echo)
answer = ser.read(len(message))
print("Received:", answer.hex(" "))

# 6. Close the port
ser.close()