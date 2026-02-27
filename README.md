

# 🛡️ Auto-Healing Hardware Watchdog & HID Protocol Parser

An embedded-systems utility written in **C** that reverse-engineers proprietary wireless peripheral protocols and dynamically issues kernel-level **IOCTL** commands to soft-reset failing hardware ports in real-time.

## 📖 Overview

This project was built to solve a physical hardware flaw using low-level software. A 2.4GHz wireless mouse dongle (identifying as a dual-personality HID device) was experiencing intermittent firmware hangs and USB autosuspend power-management faults. Instead of manually unplugging and replugging the device to restore functionality, this project creates a **Closed-Loop Control System** that monitors raw electrical interrupts, detects a specific hardware macro, and forces the Linux kernel to physically reboot the USB port.

## 🏗️ Architecture: The Closed-Loop System

The project operates entirely in the bare-metal space between the hardware and the Linux Kernel, bypassing high-level OS interpretation:

1. **The Sensor (Input Interception):** Attaches directly to the Linux `/dev/hidraw` character device to intercept the raw, undocumented binary stream coming from the hardware's optical sensor and microswitches.
2. **The Brain (Bitwise Parsing):** Utilizes real-time bitwise masking (`&`, `>>`) to decode the intercepted hexadecimal bytes into logical hardware states (button clicks and axis telemetry).
3. **The Actuator (Kernel Output):** Constantly monitors for a secret user macro (`Left Click + Right Click + Middle Click`). Upon detection, it bypasses user-space limitations and sends a `USBDEVFS_RESET` IOCTL (Input/Output Control) system call directly to the Linux kernel (`/dev/bus/usb/`), forcing an instantaneous power-cut and reinitialization of the hardware.

## 🕵️‍♂️ Reverse Engineering the HID Protocol

Before the watchdog could be built, the proprietary communication protocol of the wireless dongle had to be cracked.

By analyzing real-time hex dumps of the `/dev/hidraw` stream, it was discovered that the hardware transmits data in continuous **7-byte packets**. The protocol was reverse-engineered and mapped as follows:

| Byte Index | Purpose | Bitwise Structure / Data Type |
| --- | --- | --- |
| **Byte 0** | Report ID | `0x02` (Differentiates Mouse data from Keyboard data on the dual-dongle) |
| **Byte 1** | Button States | Bit 0: Left Click, Bit 1: Right Click, Bit 2: Middle Click |
| **Byte 2 & 3** | X-Axis Telemetry | 16-bit signed integer (Little-Endian) representing X-Delta |
| **Byte 4 & 5** | Y-Axis Telemetry | 16-bit signed integer (Little-Endian) representing Y-Delta |
| **Byte 6** | Scroll Wheel | 8-bit signed integer representing Z-Axis rotation |

## 🧠 Core Engineering Concepts Demonstrated

* **Linux OS Internals:** Extensive use of the Linux Virtual Filesystem (`/dev`, `/sys`) and Kernel device nodes.
* **C Memory & Pointers:** Utilizing strict memory buffers and exact byte offsets to handle raw data streams without memory leaks.
* **Hardware Interfacing:** Direct communication with USB hubs and hardware controllers via IOCTL system calls.
* **Dynamic Binary Analysis:** Extracting readable logic from undocumented, proprietary machine code streams.
* **Bitwise Operations:** Heavy reliance on bit masking and bit shifting to extract boolean states from dense data packets.

## 🚀 How It Works (Execution)

1. The tool requires root privileges (`sudo`) to interact with raw device nodes and issue IOCTLs. The program checks for effective root and will exit with a clear message if not run as root.
2. usb_reset accepts a single USB bus path and now validates the target path before issuing a reset. It will prompt for confirmation when run from a TTY; use `-f` / `--force` to skip confirmation for scripted runs.
3. auto_watchdog monitors the HID stream (`/dev/hidrawX`) and uses a small debounce (requires several consecutive reports with all three mouse buttons pressed) to avoid accidental triggers.
4. When the confirmed macro is detected, the tool opens the physical USB device with O_RDWR and sends a `USBDEVFS_RESET` IOCTL to the kernel (`/dev/bus/usb/<bus>/<dev>`). This forces the kernel to reinitialize the hardware.

### Safety note
USBDEVFS_RESET is disruptive — it reinitializes the selected USB device and may affect other devices on the same hub. Use with caution and avoid running on systems with critical USB peripherals unless you understand the impact.

## 🧰 Build & Usage

Build:
- gcc -std=c11 -O2 -Wall -Wextra -o usb_reset usb_reset.c
- gcc -std=c11 -O2 -Wall -Wextra -o hid_parser hid_parser.c
- gcc -std=c11 -O2 -Wall -Wextra -o auto_watchdog auto_watchdog.c

Usage:
- Observe raw reports:
  - sudo ./hid_parser /dev/hidrawX
- Manually reset a USB device (interactive confirmation):
  - sudo ./usb_reset /dev/bus/usb/001/006
- Force reset without confirmation (for automation):
  - sudo ./usb_reset -f /dev/bus/usb/001/006
- Run the watchdog:
  - sudo ./auto_watchdog /dev/hidrawX /dev/bus/usb/001/006
