# STM32F407 UART Bootloader with a Wireless ESP32 Host

A **custom bootloader written from scratch in bare-metal C** (no HAL, registers only) for the **STM32F407G-DISC1**, with its own frame protocol protected by **CRC-32**, and two hosts that use it:

- a **Python** command-line tool (PC + USB-UART adapter);
- an **ESP32 wireless host** with a **web page**: upload a new firmware from a phone or PC, and the ESP32 resets the STM32 into its bootloader, erases, writes, verifies and starts the new application, **without anyone touching the board**.

```
 CubeIDE → app.bin ──(browser, WiFi)──► ESP32 ──(UART 115200)──► STM32 bootloader ──► new app running
```

---

## Table of contents

- [Features](#features)
- [Architecture](#architecture)
- [Hardware and wiring](#hardware-and-wiring)
- [Memory map](#memory-map)
- [Boot decision](#boot-decision)
- [The protocol](#the-protocol)
- [Safety mechanisms](#safety-mechanisms)
- [Repository structure](#repository-structure)
- [Getting started](#getting-started)
- [Writing an application for this bootloader](#writing-an-application-for-this-bootloader)
- [Design notes](#design-notes)
- [Roadmap](#roadmap)

---

## Features

**STM32 bootloader (bare-metal C, 32 KB)**
- 8 commands: version, help, chip ID, read-protection level, sector erase, memory write, **application CRC check**, **jump to application**
- Own frame format: length + command + data + **CRC-32 on every request *and* every reply**
- Error replies (NACK) carry an **error code**: bad CRC, unknown command, bad length, address not allowed, flash error, no valid application
- **Receive timeout** (SysTick, 100 ms between bytes): a broken frame never blocks the bootloader
- **Self-protection**: sectors 0–1 (the bootloader itself) can never be erased or written
- Every flash word is **read back** after programming
- The application is validated (stack pointer + reset vector) **before** every jump
- Clean hand-over to the application: SysTick stopped, USART2 reset through RCC, LEDs off

**Python host**
- `bl_host.py`: menu with every command + one-step **install** (erase → write → verify → jump, stops at the first failure)
- One test script per command (`test_*.py`), including refusal cases

**ESP32 wireless host (PlatformIO, Arduino framework)**
- Web interface: bootloader commands, **app library** (list, install, delete), **upload** with progress bar, **live terminal**
- Apps stored in the ESP32's own flash (**LittleFS**), CRC computed in 128-byte chunks (works for files bigger than RAM)
- **Image check on upload and before install**: a file not built for `0x08008000` is refused *before* the STM32 is touched
- Upload goes to a temporary file first: a failed upload never destroys an existing app
- **Automatic bootloader entry**: the ESP32 drives the STM32's NRST and PA0 pins (open-drain style), so no button has to be pressed
- WiFi credentials kept out of the repository (`secrets.h`, git-ignored)

---

## Architecture

```mermaid
flowchart LR
    subgraph Hosts
        PY["Python host<br/>bl_host.py"]
        WEB["Browser<br/>(PC / phone)"]
    end

    subgraph ESP32["ESP32 (NodeMCU-32S)"]
        W[web server] --> C[bl_commands]
        C --> L[bl_link<br/>frames + CRC-32]
        C --> S[storage<br/>LittleFS]
        C --> T[target<br/>NRST / PA0]
    end

    subgraph STM32["STM32F407 (Discovery)"]
        BL["Bootloader<br/>0x08000000<br/>32 KB"] -->|jump| APP["Application<br/>0x08008000"]
    end

    PY -- "USB → CP2102 → UART" --> BL
    WEB -- "WiFi / HTTP" --> W
    L -- "UART2 115200 8N1" --> BL
    T -- "reset + boot pin" --> BL
```

The STM32 bootloader does not know or care which host is talking to it: Python and the ESP32 send **byte-for-byte identical frames**.

---

## Hardware and wiring

| Part | Role |
|---|---|
| STM32F407G-DISC1 | Target: bootloader + application |
| NodeMCU-32S (ESP32) | Wireless host |
| CP2102 USB-UART adapter | Python host (PC) |
| 24 MHz 8-channel logic analyzer | Debugging the UART link (optional) |

### ESP32 ↔ STM32

| ESP32 | | STM32 | Signal |
|---|---|---|---|
| GPIO17 (TX2) | → | PA3 (USART2 RX), P1-13 | requests |
| GPIO16 (RX2) | ← | PA2 (USART2 TX), P1-14 | replies |
| GPIO25 | → | NRST | reset ("black button") |
| GPIO26 | → | PA0 | boot request ("blue button") |
| GND | — | GND | common reference |

Each board is powered by its own USB cable; no 3V3/5V wire between them. Both are 3.3 V logic, so no level shifter is needed.

### PC (Python) ↔ STM32

| CP2102 | | STM32 |
|---|---|---|
| TXD | → | PA3 |
| RXD | ← | PA2 |
| GND | — | GND |

Use **either** the ESP32 **or** the CP2102 on PA2/PA3, never both at the same time (two outputs would fight on PA3).

---

## Memory map

| Region | Address | Sectors | Size |
|---|---|---|---|
| **Bootloader** | `0x0800 0000` – `0x0800 7FFF` | 0–1 (16 KB + 16 KB) | 32 KB |
| **Application** | `0x0800 8000` – `0x080F FFFF` | 2–11 | 992 KB |
| RAM | `0x2000 0000` – `0x2001 FFFF` | | 128 KB |

Flash organization (RM0090 §3.3): sectors 0–3 = 16 KB, sector 4 = 64 KB, sectors 5–11 = 128 KB. The hosts compute which sectors to erase from the file size.

---

## Boot decision

```mermaid
flowchart TD
    R([Reset]) --> I[board_init]
    I --> Q{"Blue button (PA0) pressed?<br/>or no valid app?"}
    Q -- "no, and app valid" --> J["jump_to_app()<br/>MSP = app[0], PC = app[1]"]
    Q -- yes --> B["Bootloader mode<br/>orange LED on<br/>(red LED if no valid app)"]
    B --> U[USART2 + SysTick init]
    U --> L{{"wait for a request<br/>→ handle → reply"}}
    L --> L
```

**Valid app** = the first word of the app's vector table (initial stack pointer) points into RAM, and the second word (Reset_Handler) points into the application zone.

LEDs in bootloader mode: **orange** = bootloader running, **blue** = CRC-32 self-test passed, **red** = no valid application.

---

## The protocol

**Link:** USART2, 115200 baud, 8N1, no flow control.

### Frames

```
Request:  [LEN][CMD][DATA ...][CRC32 x4]        LEN = number of bytes after LEN
Reply:    [STATUS][LEN][DATA ...][CRC32 x4]     STATUS = 0xA5 (ACK) or 0x7F (NACK)
                                                LEN = data bytes + 4
```

- **CRC-32**: standard zlib / IEEE 802.3 (init `0xFFFFFFFF`, reflected polynomial `0xEDB88320`, final XOR). Check value: `CRC32("123456789") = 0xCBF43926`.
- Request CRC covers `LEN + CMD + DATA`; reply CRC covers `STATUS + LEN + DATA`.
- All multi-byte values (addresses, sizes, CRCs) are **little-endian**.
- A NACK always carries one data byte: the error code.

### Commands

| Code | Command | Request data | Reply data |
|---|---|---|---|
| `0x51` | GET_VER | – | version (`0x10` = 1.0) |
| `0x52` | GET_HELP | – | list of supported command codes |
| `0x53` | GET_CID | – | `DBGMCU_IDCODE` (4 bytes) — `0x413` = STM32F405/407 |
| `0x54` | GET_RDP_STATUS | – | RDP byte (`0xAA` = level 0) |
| `0x55` | JUMP_APP | – | ACK, then the application starts |
| `0x56` | FLASH_ERASE | first sector, sector count | – |
| `0x57` | MEM_WRITE | address (4) + 4…128 data bytes (multiple of 4) | – |
| `0x58` | VERIFY_APP | size (4) | CRC-32 of the first *size* bytes of the app zone |

### Error codes

| Code | Name | Example |
|---|---|---|
| `0x01` | BAD_CRC | a byte was corrupted on the wire |
| `0x02` | UNKNOWN_CMD | unsupported command code |
| `0x03` | BAD_LENGTH | wrong LEN for this command |
| `0x04` | ADDR_NOT_ALLOWED | erase/write inside the bootloader, read outside the app zone |
| `0x05` | FLASH_ERROR | flash controller error or read-back mismatch |
| `0x06` | NO_VALID_APP | JUMP_APP with an empty or broken application |

### Worked example: GET_VER

```
Host  → 05 51 D8 87 C2 20          LEN=5, CMD=0x51, CRC32(05 51) = 0x20C287D8
STM32 → A5 05 10 B8 A2 32 40       ACK, LEN=5, version 0x10, CRC32(A5 05 10) = 0x4032A2B8
```

### Installing an application

```
FLASH_ERASE (sectors needed for the file size)
MEM_WRITE   × N       (128-byte chunks, address 0x08008000 + offset)
VERIFY_APP  (file size)  → host compares with the CRC-32 of its file
JUMP_APP    (only if the CRCs match)
```

A 768-byte application installs in about **0.4 s** from the ESP32.

---

## Safety mechanisms

| Risk | Protection |
|---|---|
| Corrupted byte on the wire | CRC-32 on every request and every reply |
| Host stops in the middle of a frame | 100 ms inter-byte timeout, frame dropped |
| Erasing / overwriting the bootloader | Sectors 0–1 refused by `flash_erase_sector()`, addresses below `0x08008000` refused by `flash_program_word()` |
| Silent flash write failure | Each word is read back and compared |
| Incomplete or wrong application in flash | VERIFY_APP: CRC of the whole app compared with the file |
| Jumping into empty flash | `app_is_valid()` checked at boot and by JUMP_APP |
| App built for the wrong address | Image check on the ESP32 (upload and install) + `app_is_valid()` on the STM32 |
| WiFi drops during an upload | Temporary file, renamed only when complete and checked |
| ESP32 driving a pin against a pressed button | NRST / PA0 are driven only to the button's own level, otherwise high-impedance |

---

## Repository structure

```
STM32F407-UART-Bootloader/
├── bootloader/              STM32CubeIDE project (bare-metal)
│   ├── Inc/  Src/
│   │   ├── bl_config.h      all addresses, command codes, error codes, timings
│   │   ├── main.c           boot decision + request loop
│   │   ├── protocol.c       frame reception, CRC check, command handlers
│   │   ├── flash.c          unlock/lock, sector erase, word program + read-back
│   │   ├── uart.c           USART2 (PA2/PA3, AF7), receive with timeout
│   │   ├── systick.c        1 ms tick (polling COUNTFLAG)
│   │   ├── crc32.c          CRC-32 + self-test
│   │   ├── app.c            app validity check, jump
│   │   ├── chip.c           IDCODE, RDP level
│   │   └── board.c          LEDs, blue button
│   └── STM32F407VGTX_FLASH.ld   FLASH ORIGIN 0x08000000, LENGTH 32K
├── app_green/               test application: blinks PD12, built for 0x08008000
├── app_red/                 test application: blinks PD14, built for 0x08008000
├── Python/
│   ├── bl_link.py           protocol: CRC, frame building, reply parsing
│   ├── bl_host.py           menu: all commands + install
│   ├── flash_app.py         erase + write a .bin
│   └── test_*.py            one test per command (including refusal cases)
└── esp32_host/              PlatformIO project (NodeMCU-32S, Arduino)
    ├── include/  src/
    │   ├── crc32            CRC-32 (incremental, same algorithm as the STM32)
    │   ├── bl_link          UART2 frames to the STM32
    │   ├── bl_commands      commands, install sequence, image check
    │   ├── storage          LittleFS: list, CRC, chunked read, upload
    │   ├── target           NRST / PA0 control
    │   ├── net              WiFi (station) + mDNS (stm32-bl.local)
    │   ├── web              HTTP server and web page
    │   ├── term             output shared by the serial monitor and the web terminal
    │   └── main.cpp         startup + command dispatch (keyboard or web)
    ├── data/                .bin files uploaded with "Upload Filesystem Image"
    └── include/secrets_example.h   template for your WiFi credentials
```

Each module follows the same rules: the `.h` says **what**, the `.c/.cpp` says **how**; private helpers are `static`; public functions carry the module prefix; lower modules never call higher ones.

---

## Getting started

### 1. Bootloader

1. Open `bootloader/` in STM32CubeIDE, build, and flash it with **Run** (not Debug: a halted debug session stops the UART replies).
2. Hold the **blue** button and press **black** → orange + blue LEDs: bootloader mode.

> Recovery: if the bootloader ever breaks the ST-Link connection, connect **BOOT0 to VDD** (P2-21) during flashing to start ST's built-in system bootloader instead, then remove the wire.

### 2. Python host

```bash
pip install pyserial
cd Python
python bl_host.py          # set PORT at the top of the file (e.g. COM8)
```

Choose **9** and type `green` or `red` to install an application.

### 3. ESP32 wireless host

1. Open `esp32_host/` in VS Code with PlatformIO.
2. Copy `include/secrets_example.h` to `include/secrets.h` and put your WiFi name and password in it (2.4 GHz network).
3. Set `upload_port` / `monitor_port` in `platformio.ini`.
4. **Upload** the firmware, then **Upload Filesystem Image** (sends `data/*.bin`).
5. Open the Serial Monitor: the ESP32 prints its IP address. Open `http://<ip>` or `http://stm32-bl.local`.

On the web page: **Install** an app from the list, or **upload** a new `.bin` first. The ESP32 enters the bootloader by itself.

The Serial Monitor also accepts single keys: `1`–`4` (info commands), `g`/`r` (install green/red), `b` (enter bootloader), `x` (reset → app), `j` (jump), `l` (list files).

---

## Writing an application for this bootloader

Any STM32F407 application works if it is built for the application zone:

1. **Linker script** (`STM32F407VGTX_FLASH.ld`):
   ```
   FLASH (rx) : ORIGIN = 0x8008000, LENGTH = 992K
   ```
2. **First line of `main()`**: move the vector table, so interrupts use the app's handlers:
   ```c
   SCB->VTOR = 0x08008000;
   ```
3. Enable the binary output: *Properties → C/C++ Build → Settings → MCU Post build outputs → Convert to binary file*.
4. Upload the resulting `.bin` from the web page.

If step 1 is forgotten, the Reset_Handler points into the bootloader (`0x0800xxxx` below `0x08008000`) and the image check refuses the file.

---

## Design notes

- **Why a CRC on the replies too?** The host must be sure that the data it acts on (for example the application CRC returned by VERIFY_APP) was not corrupted on the way back.
- **Why VERIFY_APP if every MEM_WRITE is already checked?** Each write check is local ("this chunk was written correctly"). VERIFY_APP is end-to-end ("the whole application equals the file"): it catches a skipped chunk, a host bug in the address computation, the wrong file, or a power cut between two chunks.
- **Why the host compares the CRC, not the STM32?** Only the host has the file. The bootloader measures; the host decides.
- **Why wait for TC before the jump?** TXE only means the data register is free; TC means the last bit has left the wire. Resetting USART2 after TXE would cut the ACK of JUMP_APP.
- **Why open-drain on NRST?** NRST is shared with the reset button and the ST-Link. Driving it high while someone presses the button would short 3.3 V to ground; letting it float back to the internal pull-up never fights anyone.

---

## Roadmap

- [ ] Logic analyzer captures of the frames and timings
- [ ] Install in a background task with a live progress bar for large applications
- [ ] Third demo application using a peripheral (UART message after the jump)

---

**Author:** Mustapha Ben Ayed — embedded systems student (INSAT)
