# KeyGlow

Lightweight, zero-dependency, standalone keyboard backlight controller for Windows — written in pure C99 and native Win32 APIs (~89 KB).

KeyGlow automates backlit keyboards whose lighting is wired to the standard **Scroll Lock** indicator line, running cleanly from **Windows XP SP3 through Windows 11** with no runtime dependencies and zero network access.

---

## Hardware Compatibility (5-Second Check)

KeyGlow works with USB and PS/2 fixed-color or rainbow LED keyboards controlled via the Scroll Lock key:

1. Press `Win + R`, type `osk`, and press **Enter** (On-Screen Keyboard).
2. Click the **ScrLk** key.
3. If your keyboard backlight turns on/off, KeyGlow is 100% compatible.

*Note: Proprietary/addressable RGB keyboards that do not respond to Scroll Lock are not supported.*

---

## Features

**Simple Mode**
- **Manual Toggle & Sync:** Toggle lighting directly or invert state sync if the physical LED is out of phase.
- **Smart Idle:** Automatically turns the backlight off after inactivity (15 sec – 10 min).
- **Active Hours Schedule:** Restrict automation to specific hours (supports overnight windows such as `19:00–07:00`).
- **Portable & System Tray:** Single executable storing settings in `settings.ini` (falls back to `%APPDATA%\KeyGlow` in read-only directories), optional Windows startup (minimized), and middle-click tray toggle.
- **Live Bilingual UI:** Instant English / Turkish switching.

**Advanced Mode** *(active only when `Advanced >>` is expanded)*
- **Protection:** Auto-pause on excluded apps (e.g., Excel, Calculator — including UWP apps via `ApplicationFrameHost`), fullscreen auto-off (except Manual mode), and optional keyboard-only wake.
- **Audio Beat (WASAPI):** Real-time audio peak reactivity on Windows Vista and newer (dynamically loaded via `ole32.dll` to preserve XP compatibility).
- **Reactive Typing:** Event-driven `Raw Input` (`WM_INPUT`) pulse on keypress (normal or inverted) with no keylogging or storage.
- **Custom Pattern:** Configurable frequency (`0.5–8.0 Hz`) and duty cycle (`10–90%`).
- **System & Test:** CPU load flash alert, Focus Timer, 3-blink Hardware Test, and Reset to Defaults.

---

## Download & Verification

Prebuilt portable binaries are available on the [Releases](https://github.com/ag-oktem/KeyGlow/releases) page.

- **Network activity:** None (no WinSock, WinINet, or WinHTTP imports).
- **SmartScreen / Antivirus notice:** KeyGlow is an unsigned open-source binary using low-level Win32 input APIs. Windows SmartScreen or strict heuristic engines may display a warning on first launch. You can verify the release `SHA-256` hash (`certutil -hashfile KeyGlow.exe SHA256`), inspect the linked VirusTotal report, or compile it yourself from source below.

---

## Building from Source

**Requirements**
- 32-bit **MinGW-w64** (`gcc` and `windres` in `PATH` or `C:\mingw32\bin`)

**Build**
```bat
build.bat
