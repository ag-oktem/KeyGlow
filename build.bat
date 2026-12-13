@echo off
setlocal enabledelayedexpansion

if exist "C:\mingw32\bin\gcc.exe" (
    set "PATH=C:\mingw32\bin;%PATH%"
)

where gcc >nul 2>&1
if errorlevel 1 (
    echo [HATA] gcc.exe bulunamadi. C:\mingw32\bin yolunu kontrol et.
    exit /b 1
)

taskkill /IM KeyGlow.exe /F >nul 2>&1
if not exist "build" mkdir "build"
if exist "build\app.res" del /q "build\app.res"

set "SRCS="
for %%f in (src\*.c) do (
    set "SRCS=!SRCS! "%%f""
)

if "!SRCS!"=="" (
    echo [HATA] src klasorunde derlenecek .c dosyasi yok.
    exit /b 1
)

set "RES_OBJ="
if exist "res\app.rc" (
    echo [1/2] Kaynak dosyasi derleniyor...
    windres --target=pe-i386 -I res res\app.rc -O coff -o build\app.res
    if errorlevel 1 (
        echo [HATA] windres basarisiz.
        exit /b 1
    )
    set "RES_OBJ=build\app.res"
)

> build\no_manifest.specs (
    echo *endfile:
    echo crtend.o%%s
    echo.
)

echo [2/2] KeyGlow.exe derleniyor...
gcc -m32 -std=c99 -O2 -Wall -Wextra -fno-ident ^
    -specs=build/no_manifest.specs ^
    -ffunction-sections -fdata-sections ^
    -DUNICODE -D_UNICODE ^
    -DWINVER=0x0501 -D_WIN32_WINNT=0x0501 -D_WIN32_IE=0x0501 ^
    !SRCS! !RES_OBJ! -o build\KeyGlow.exe ^
    -mwindows -s -static-libgcc ^
    -Wl,--gc-sections ^
    -Wl,--subsystem,windows:5.01 ^
    -Wl,--major-os-version=5 -Wl,--minor-os-version=1 ^
    -luser32 -lgdi32 -lshell32 -lcomctl32 -ladvapi32

if errorlevel 1 (
    echo [HATA] Derleme basarisiz.
    exit /b 1
)

echo.
echo [OK] Cikti hazir: build\KeyGlow.exe
for %%A in ("build\KeyGlow.exe") do echo      Boyut: %%~zA bayt
echo.
echo --- Bagli DLL Listesi ---
objdump -p build\KeyGlow.exe | findstr /I /C:"DLL Name:"
echo -------------------------