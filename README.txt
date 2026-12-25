================================================================
KEYCHRON K2 ULTRA 8K - CAPS LOCK WHOLE BOARD RED
Custom ZMK Firmware Build & Flash Guide
================================================================

WHAT THIS DOES
--------------
- Caps Lock ON  -> all per-key LEDs turn solid red
- Caps Lock OFF -> normal RGB effect resumes
- No other behavior is changed


REQUIREMENTS
------------
- Keychron K2 Ultra 8K (wired mode)
- Windows 10/11
- WSL2 (Ubuntu)
- Python 3.11+ (Windows, for the flasher)
- Git for Windows
- USB-C data cable
- C++ compiler (MSVC or MinGW) to build the helper exe
  (or skip the exe and run the commands manually)


QUICK START (using the .exe)
-----------------------------
1. Compile keychron_caps_rgb.cpp (see below)
2. Run keychron_caps_rgb.exe
3. Enter your Windows username when prompted
4. Wait for the build (5-15 min)
5. When it asks, make sure the keyboard is in wired mode
6. Press Enter to flash
7. Done - test Caps Lock

COMPILE THE .EXE
----------------
Option A - MSVC (install Visual Studio Build Tools):
  Open "x64 Native Tools Command Prompt":
    cl /EHsc /std:c++17 /O2 keychron_caps_rgb.cpp /Fe:keychron_caps_rgb.exe

Option B - MinGW:
    g++ -std=c++17 -O2 keychron_caps_rgb.cpp -o keychron_caps_rgb.exe


MANUAL BUILD (if you prefer not to use the .exe)
------------------------------------------------

STEP 1: WSL Dependencies
  sudo apt update
  sudo apt install -y git cmake ninja-build python3-pip python3-pyelftools west

STEP 2: Zephyr SDK (one-time, ~1.3 GB)
  cd ~
  wget https://github.com/zephyrproject-rtos/sdk-ng/releases/download/v0.16.5/zephyr-sdk-0.16.5_linux-x86_64.tar.xz
  tar -xJf zephyr-sdk-0.16.5_linux-x86_64.tar.xz
  cd zephyr-sdk-0.16.5 && ./setup.sh
  export ZEPHYR_SDK_INSTALL_DIR=~/zephyr-sdk-0.16.5
  echo 'export ZEPHYR_SDK_INSTALL_DIR=~/zephyr-sdk-0.16.5' >> ~/.bashrc

STEP 3: Clone ZMK Fork
  mkdir -p C:\keychron  (on Windows)
  cd /mnt/c/keychron
  git clone -b rtl8762g https://github.com/Keychron/zmk.git
  cd zmk
  west init -l app
  west update
  west zephyr-export

STEP 4: Write caps_rgb.c
  nano /mnt/c/keychron/zmk/app/caps_rgb.c

  Content:
  --------
  #include <zmk/leds.h>
  #include "rgb_matrix.h"
  #include "rgb_matrix_conf.h"

  bool zmk_rgb_matrix_indicators_user(void) {
      if (keyboard_get_led_state().caps_lock) {
          zmk_rgb_matrix_set_color_all(255, 0, 0);
          return true;
      }
      return false;
  }

STEP 5: Add to build
  echo 'target_sources(app PRIVATE caps_rgb.c)' >> /mnt/c/keychron/zmk/app/CMakeLists.txt

STEP 6: Patch rgb_matrix.c
  nano /mnt/c/keychron/zmk/app/src/rgb/rgb_matrix.c
  Find line with: zmk_rgb_matrix_indicators_advanced(&rgb_effect_params);
  Add after it:   zmk_rgb_matrix_indicators_user();

STEP 7: Build
  cd /mnt/c/keychron/zmk
  west build -s app -p -b keychron -d app/build -- -DSHIELD=keychron_k2_ultra_ansi
  (wait for "MP header appending OK!")

STEP 8: Copy to Windows
  cp app/build/zephyr/zmk.bin /mnt/c/Users/<your-username>/

STEP 9: Flash (Windows Command Prompt)
  git clone https://github.com/kaanklky/zmk-v1-ultra-config C:\kdfu
  cd C:\kdfu
  pip install hidapi
  :: Edit tools\kdfu.py: change 0x0c10 to 0x1620
  python tools\kdfu.py info
  python tools\kdfu.py flash C:\Users\<your-username>\zmk.bin --yes


DEBUGGING
---------

BUILD ERRORS:
  "Could not find Zephyr-sdk"
    -> export ZEPHYR_SDK_INSTALL_DIR=~/zephyr-sdk-0.16.5

  "No module named 'elftools'"
    -> sudo apt install python3-pyelftools

  "implicit declaration of 'keyboard_get_led_state'"
    -> Add #include <zmk/leds.h> to caps_rgb.c

  "#include expects FILENAME"
    -> Typo in include, missing closing >

  "build/zephyr/zmk.bin not exist" (post-build)
    -> Use -d app/build flag in west build

FLASH ERRORS:
  "python module 'hid' is missing"
    -> pip uninstall hid, then pip install hidapi

  "no device with vendor 0x3434, product 0x0c10"
    -> Change 0x0c10 to 0x1620 in kdfu.py

  "no device found"
    -> Keyboard must be in WIRED mode, try different USB port

"BOARD DOESN'T GO RED":
  1. Test unconditionally: change caps_rgb.c to just
     zmk_rgb_matrix_set_color_all(255,0,0); return true;
     If board goes red on boot -> hook works, caps_lock state is the issue
     If not -> hook isn't being called (check rgb_matrix.c patch)

  2. Verify the patch: grep "indicators_user" app/src/rgb/rgb_matrix.c
     Should show the call you added

  3. Verify build includes your file:
     Look for "Building C object CMakeFiles/app.dir/caps_rgb.c.obj" in output

BRICKED KEYBOARD:
  - Hold Esc + plug USB repeatedly (Realtek DFU)
  - kdfu.py can flash stock firmware back
  - Keychron Launcher as last resort


MODIFYING THE BEHAVIOR
----------------------

Change color:
  Edit the RGB values in caps_rgb.c:
    (255, 0, 0)   = red
    (0, 255, 0)   = green
    (0, 0, 255)   = blue
    (255, 165, 0) = orange

Add Num Lock / Scroll Lock:
  bool zmk_rgb_matrix_indicators_user(void) {
      hid_led_t s = keyboard_get_led_state();
      if (s.caps_lock)    { zmk_rgb_matrix_set_color_all(255,0,0);   return true; }
      if (s.num_lock)     { zmk_rgb_matrix_set_color_all(0,0,255);   return true; }
      if (s.scroll_lock)  { zmk_rgb_matrix_set_color_all(128,0,128); return true; }
      return false;
  }


FILE LOCATIONS
--------------
  app/caps_rgb.c                          Your custom RGB logic
  app/CMakeLists.txt                      Build system (target_sources line)
  app/src/rgb/rgb_matrix.c                RGB task (added the call)
  app/src/rgb/rgb_matrix.h                Declares the user hook (stock)
  app/include/zmk/leds.h                  Declares keyboard_get_led_state()
  C:\kdfu\tools\kdfu.py                   Windows flasher (PID patched)


REFERENCES
----------
  Keychron/zmk (branch rtl8762g)         Keychron's ZMK fork
  kaanklky/zmk-v1-ultra-config           Source of kdfu.py flasher
  zmkfirmware/zmk                        Upstream ZMK
  Zephyr SDK 0.16.5                      ARM cross-compiler toolchain
================================================================   