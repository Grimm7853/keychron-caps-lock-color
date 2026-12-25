@echo off
setlocal

echo ========================================
echo  Keychron K2 Ultra 8K - Caps Lock RGB
echo  Custom ZMK Firmware Builder ^& Flasher
echo ========================================
echo.

set /p WIN_USER=Enter your Windows username (e.g. Owner): 
set ZMK_DIR=C:\keychron\zmk
set KDFU_DIR=C:\kdfu
set BIN_PATH=C:\Users\%WIN_USER%\zmk.bin

echo.
echo ZMK repo:    %ZMK_DIR%
echo Flasher:     %KDFU_DIR%
echo Output .bin: %BIN_PATH%
echo.
pause

echo.
echo [1/7] Checking WSL...
wsl --list --quiet >nul 2>&1
if errorlevel 1 (
    echo WSL not found. Install with: wsl --install -d Ubuntu
    pause & exit /b 1
)

echo.
echo [2/7] Installing WSL build dependencies...
wsl sudo apt update && wsl sudo apt install -y git cmake ninja-build python3-pip python3-pyelftools west

echo.
echo [3/7] Checking Zephyr SDK...
wsl test -d ~/zephyr-sdk-0.16.5
if errorlevel 1 (
    echo Zephyr SDK not found. Downloading (~1.3 GB)...
    wsl bash -c "cd ~ && wget -q https://github.com/zephyrproject-rtos/sdk-ng/releases/download/v0.16.5/zephyr-sdk-0.16.5_linux-x86_64.tar.xz && tar -xJf zephyr-sdk-0.16.5_linux-x86_64.tar.xz && cd zephyr-sdk-0.16.5 && ./setup.sh < /dev/null"
)

echo.
echo [4/7] Setting up ZMK repo...
wsl test -d /mnt/c/keychron/zmk/app
if errorlevel 1 (
    wsl bash -c "mkdir -p /mnt/c/keychron && cd /mnt/c/keychron && git clone -b rtl8762g https://github.com/Keychron/zmk.git"
    wsl bash -c "cd /mnt/c/keychron/zmk && west init -l app && west update && west zephyr-export"
)

echo.
echo [5/7] Writing custom RGB code...

> %ZMK_DIR%\app\caps_rgb.c (
echo #include ^<zmk/leds.h^>
echo #include "rgb_matrix.h"
echo #include "rgb_matrix_conf.h"
echo.
echo bool zmk_rgb_matrix_indicators_user(void) {
echo     if (keyboard_get_led_state().caps_lock) {
echo         zmk_rgb_matrix_set_color_all(255, 0, 0);
echo         return true;
echo     }
echo     return false;
echo }
)

wsl bash -c "grep -q 'caps_rgb.c' /mnt/c/keychron/zmk/app/CMakeLists.txt || echo 'target_sources(app PRIVATE caps_rgb.c)' >> /mnt/c/keychron/zmk/app/CMakeLists.txt"

wsl bash -c "grep -q 'zmk_rgb_matrix_indicators_user' /mnt/c/keychron/zmk/app/src/rgb/rgb_matrix.c || sed -i '/zmk_rgb_matrix_indicators_advanced(&rgb_effect_params);/a\            zmk_rgb_matrix_indicators_user();' /mnt/c/keychron/zmk/app/src/rgb/rgb_matrix.c"

echo.
echo [6/7] Building firmware (5-15 min)...
wsl bash -c "cd /mnt/c/keychron/zmk && export ZEPHYR_SDK_INSTALL_DIR=~/zephyr-sdk-0.16.5 && west build -s app -p -b keychron -d app/build -- -DSHIELD=keychron_k2_ultra_ansi"
if errorlevel 1 (
    echo BUILD FAILED.
    pause & exit /b 1
)

wsl cp /mnt/c/keychron/zmk/app/build/zephyr/zmk.bin /mnt/c/Users/%WIN_USER%/

echo.
echo [7/7] Flashing...
echo Make sure keyboard is in WIRED mode and plugged in.
pause

if not exist %KDFU_DIR%\tools\kdfu.py (
    git clone https://github.com/kaanklky/zmk-v1-ultra-config %KDFU_DIR%
)

pip install hidapi --quiet

powershell -Command "(Get-Content '%KDFU_DIR%\tools\kdfu.py') -replace '0x0c10','0x1620' | Set-Content '%KDFU_DIR%\tools\kdfu.py'"

cd /d %KDFU_DIR%
python tools\kdfu.py info
if errorlevel 1 (
    echo Flasher could not detect keyboard.
    pause & exit /b 1
)

python tools\kdfu.py flash %BIN_PATH% --yes
if errorlevel 1 (
    echo FLASH FAILED.
    pause & exit /b 1
)

echo.
echo ========================================
echo  SUCCESS! Keyboard should have rebooted.
echo  Test: Caps Lock ON -^> whole board red
echo ========================================
pause   