// E4: the ESP32 talks to the STM32 bootloader (UART2) and stores the
//     STM32 apps (.bin) in its own flash, using LittleFS.
// Keys in the Serial Monitor:  'v' = GET_VER   'l' = list files

#include <Arduino.h>
#include <LittleFS.h>    // file system in the ESP32 flash

// ---------------- Link to the STM32 ----------------
#define STM32_RX_PIN      16      // ESP32 receives here  <- STM32 PA2 (TX)
#define STM32_TX_PIN      17      // ESP32 sends here     -> STM32 PA3 (RX)
#define STM32_BAUD        115200
#define REPLY_TIMEOUT_MS  2000    // max wait between two reply bytes

// ---------------- Protocol (same values as bl_config.h) ----------------
#define ACK          0xA5
#define NACK         0x7F
#define CMD_GET_VER  0x51

// Link errors (negative, so they can't be confused with ACK/NACK)
#define LINK_TIMEOUT  (-1)        // the STM32 did not answer in time
#define LINK_BAD_CRC  (-2)        // reply damaged on the wire

// ---------------- CRC-32 (identical to crc32.c on the STM32) ----------------
// Update a running CRC with more bytes (no init, no final XOR).
// Lets us compute the CRC of a big file piece by piece.
uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t length)
{
    for (size_t i = 0; i < length; i++)
    {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++)
        {
            if (crc & 1U)
                crc = (crc >> 1) ^ 0xEDB88320;  // reflected polynomial
            else
                crc = crc >> 1;
        }
    }
    return crc;
}

// CRC of a whole buffer in one call: init + update + final XOR
uint32_t crc32_compute(const uint8_t *data, size_t length)
{
    return ~crc32_update(0xFFFFFFFF, data, length);
}

// Little-endian helpers (same idea as read_le32 / write_le32 on the STM32)
void put_le32(uint8_t *dst, uint32_t value)
{
    dst[0] = value & 0xFF;
    dst[1] = (value >> 8) & 0xFF;
    dst[2] = (value >> 16) & 0xFF;
    dst[3] = (value >> 24) & 0xFF;
}

uint32_t get_le32(const uint8_t *src)
{
    return  (uint32_t)src[0]        | ((uint32_t)src[1] << 8) |
           ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
}

// Print bytes in hex: "TX: 05 51 D8 87 C2 20"
void print_hex(const char *label, const uint8_t *buf, size_t len)
{
    Serial.printf("%s:", label);
    for (size_t i = 0; i < len; i++)
        Serial.printf(" %02X", buf[i]);
    Serial.println();
}

// ---------------- Send one command, read the reply ----------------
// Returns ACK, NACK, LINK_TIMEOUT or LINK_BAD_CRC.
// The reply data (without status, LEN and CRC) is copied into 'reply'.
int send_command(uint8_t cmd, const uint8_t *data, uint8_t data_len,
                 uint8_t *reply, uint8_t *reply_len)
{
    uint8_t frame[256];

    // 1. Build the request: [LEN][CMD][DATA][CRC x4]
    uint8_t len = 1 + data_len + 4;             // bytes after LEN
    frame[0] = len;
    frame[1] = cmd;
    if (data_len > 0)
        memcpy(&frame[2], data, data_len);
    put_le32(&frame[2 + data_len], crc32_compute(frame, 2 + data_len));

    // 2. Throw away old bytes, then send
    while (Serial2.available())
        Serial2.read();
    Serial2.write(frame, 1 + len);
    print_hex("TX", frame, 1 + len);

    // 3. Read [STATUS][LEN]
    uint8_t rx[260];
    if (Serial2.readBytes(rx, 2) != 2)
        return LINK_TIMEOUT;

    uint8_t rlen = rx[1];                       // data + 4 CRC bytes
    if (rlen < 4)
        return LINK_BAD_CRC;

    // 4. Read the rest: DATA + CRC
    if (Serial2.readBytes(&rx[2], rlen) != rlen)
        return LINK_TIMEOUT;
    print_hex("RX", rx, 2 + rlen);

    // 5. Check the reply CRC (computed over STATUS + LEN + DATA)
    uint8_t dlen = rlen - 4;
    if (crc32_compute(rx, 2 + dlen) != get_le32(&rx[2 + dlen]))
        return LINK_BAD_CRC;

    memcpy(reply, &rx[2], dlen);
    *reply_len = dlen;
    return rx[0];                               // ACK or NACK
}

// ---------------- Commands ----------------
void get_ver(void)
{
    uint8_t reply[256];
    uint8_t reply_len = 0;

    int status = send_command(CMD_GET_VER, NULL, 0, reply, &reply_len);

    if (status == ACK)
        Serial.printf("Bootloader version %d.%d (0x%02X)\n",
                      reply[0] >> 4, reply[0] & 0x0F, reply[0]);
    else if (status == NACK)
        Serial.printf("NACK 0x%02X\n", reply[0]);
    else if (status == LINK_TIMEOUT)
        Serial.println("TIMEOUT: no answer (wiring? bootloader mode?)");
    else
        Serial.println("BAD CRC: reply damaged");
}

// ---------------- Files in LittleFS ----------------

// CRC-32 of a file, read 128 bytes at a time.
// The file is padded with 0xFF to a multiple of 4, exactly like
// flash_app.py / bl_host.py do, so the CRC matches VERIFY_APP.
uint32_t file_crc(const char *path, size_t *padded_size)
{
    File f = LittleFS.open(path, "r");
    if (!f)
        return 0;

    uint8_t  buf[128];
    uint32_t crc  = 0xFFFFFFFF;                 // init
    size_t   size = f.size();

    while (f.available())
    {
        size_t n = f.read(buf, sizeof(buf));    // up to 128 bytes
        crc = crc32_update(crc, buf, n);
    }
    f.close();

    // Padding with 0xFF up to a multiple of 4
    uint8_t ff = 0xFF;
    while (size % 4 != 0)
    {
        crc = crc32_update(crc, &ff, 1);
        size++;
    }

    *padded_size = size;
    return ~crc;                                // final XOR
}

// List every file: name, size, CRC
void list_files(void)
{
    Serial.printf("LittleFS: %u / %u bytes used\n",
                  LittleFS.usedBytes(), LittleFS.totalBytes());

    File root = LittleFS.open("/");
    File f    = root.openNextFile();
    if (!f)
        Serial.println("  (no files)");

    while (f)
    {
        String path = f.path();                 // e.g. "/app_red.bin"
        size_t size = f.size();
        f.close();

        size_t padded;
        uint32_t crc = file_crc(path.c_str(), &padded);
        Serial.printf("  %-16s %7u bytes   CRC %08X\n", path.c_str(), size, crc);

        f = root.openNextFile();
    }
}

// ---------------- Arduino ----------------
void setup()
{
    Serial.begin(115200);                       // USB -> PC
    Serial2.begin(STM32_BAUD, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);
    Serial2.setTimeout(REPLY_TIMEOUT_MS);

    delay(500);
    Serial.println("\nESP32 bootloader host - E4");

    // Same self-test as the STM32: must print CBF43926
    const uint8_t test[] = "123456789";
    Serial.printf("CRC self-test: %08X (expected CBF43926)\n",
                  crc32_compute(test, 9));

    // Mount the file system (true = format it if it was never used)
    if (LittleFS.begin(true))
        Serial.println("LittleFS mounted");
    else
        Serial.println("LittleFS mount FAILED");

    Serial.println("Keys: 'v' = GET_VER, 'l' = list files");
}

void loop()
{
    if (Serial.available())
    {
        char c = Serial.read();                 // a key typed in the monitor
        if (c == 'v')
            get_ver();
        else if (c == 'l')
            list_files();
    }
}