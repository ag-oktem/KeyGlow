========================================================================
  KeyGlow v1.0.0 - Universal Keyboard Backlight Controller
========================================================================

Developer     : Ahmet Gökay ÖKTEM
License       : GNU General Public License v3.0 (see LICENSE.txt)
Source Code   : https://github.com/ag-oktem/KeyGlow
Compatibility : Windows XP SP3 - Windows 11 (32-bit / 64-bit)
Installation  : None required (Standalone Portable)

------------------------------------------------------------------------
1. HARDWARE COMPATIBILITY CHECK (5 SECONDS)
------------------------------------------------------------------------
KeyGlow works with all backlit keyboards whose lighting is controlled
via the standard Scroll Lock indicator line (including 2010+ USB and
PS/2 fixed-color / rainbow LED keyboards).

To verify your keyboard before use:
  1) Press Win + R, type "osk", and press Enter (On-Screen Keyboard).
  2) Click the "ScrLk" key.
  3) If your backlight turns on/off, KeyGlow is 100% compatible.

Note: Addressable/proprietary RGB keyboards whose lighting does not
respond to Scroll Lock are not supported.

------------------------------------------------------------------------
2. USAGE & FEATURES
------------------------------------------------------------------------
Extract KeyGlow.exe anywhere and double-click to run. No .NET, Visual
C++ Redistributable, or external DLLs are required. Settings are stored
in "settings.ini" next to the executable (falls back to
"%APPDATA%\KeyGlow" in read-only folders).

* Simple Mode:
  - Manual Toggle and Sync button (inverts state if out of sync)
  - Smart Idle auto-off (15 sec - 10 min)
  - Active hours schedule (supports overnight ranges like 19:00-07:00)
  - Start with Windows (minimized) & System Tray (middle-click toggles)
  - Live EN / TR language switching

* Advanced Mode (active only when "Advanced >>" is expanded):
  - Protection: Auto-pause on excluded apps (Excel, Calculator, etc.),
    fullscreen auto-off (except Manual), optional keyboard-only wake
  - Effects: WASAPI Audio Beat (Windows Vista or newer), normal/inverted
    Reactive Typing, and Custom Pattern generator
  - System & Test: CPU load alert, Focus Timer, 3-blink Hardware Test,
    and Reset to Defaults

------------------------------------------------------------------------
3. INTEGRITY VERIFICATION (SHA-256 & VIRUSTOTAL)
------------------------------------------------------------------------
File       : KeyGlow.exe ({{SIZE_BYTES}} bytes)
Build Date : {{DATE}}
SHA-256    : {{SHA256}}
VirusTotal : {{VT_SCORE}}
Report URL : {{VT_URL}}

To verify the executable on Windows, open Command Prompt in the folder
containing KeyGlow.exe and run:

  certutil -hashfile KeyGlow.exe SHA256

The 64-character hash must match the SHA-256 above and SHA256SUMS.txt.

SmartScreen Notice: Because KeyGlow is an open-source project without a
paid code-signing certificate, Windows SmartScreen may display a warning
on first launch. You can verify the SHA-256 hash above or compile the
binary directly from source at https://github.com/ag-oktem/KeyGlow.