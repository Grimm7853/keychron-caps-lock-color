#include <iostream>
#include <string>
#include <cstdlib>
#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

int run_cmd(const std::string& cmd) {
    std::cout << "\n>>> " << cmd << "\n";
    int ret = std::system(cmd.c_str());
    if (ret != 0) {
        std::cerr << "ERROR: command failed with code " << ret << "\n";
    }
    return ret;
}

int run_wsl(const std::string& cmd) {
    std::string full = "wsl " + cmd;
    return run_cmd(full);
}

int main() {
    std::cout << "========================================\n";
    std::cout << " Keychron K2 Ultra 8K - Caps Lock RGB\n";
    std::cout << " Custom ZMK Firmware Builder & Flasher\n";
    std::cout << "========================================\n\n";

    // --- Gather user info ---
    std::string win_user;
    std::cout << "Enter your Windows username (e.g. Owner): ";
    std::getline(std::cin, win_user);

    std::string zmk_dir = "C:\\keychron\\zmk";
    std::string kdfu_dir = "C:\\kdfu";
    std::string bin_path = "C:\\Users\\" + win_user + "\\zmk.bin";

    std::cout << "\nZMK repo:    " << zmk_dir << "\n";
    std::cout << "Flasher:     " << kdfu_dir << "\n";
    std::cout << "Output .bin: " << bin_path << "\n";
    std::cout << "Press Enter to continue (or Ctrl+C to abort)... ";
    std::cin.get();

    // --- Step 1: Check WSL is available ---
    std::cout << "\n[1/7] Checking WSL...\n";
    if (run_cmd("wsl --list --quiet") != 0) {
        std::cerr << "WSL not found. Install with: wsl --install -d Ubuntu\n";
        return 1;
    }

    // --- Step 2: Install WSL dependencies (idempotent) ---
    std::cout << "\n[2/7] Installing WSL build dependencies...\n";
    run_wsl("sudo apt update && sudo apt install -y git cmake ninja-build "
            "python3-pip python3-pyelftools west usbutils");

    // --- Step 3: Check Zephyr SDK ---
    std::cout << "\n[3/7] Checking Zephyr SDK...\n";
    if (run_wsl("test -d ~/zephyr-sdk-0.16.5") != 0) {
        std::cout << "Zephyr SDK not found. Downloading (~1.3 GB)...\n";
        run_wsl("cd ~ && wget -q "
                "https://github.com/zephyrproject-rtos/sdk-ng/releases/download/v0.16.5/"
                "zephyr-sdk-0.16.5_linux-x86_64.tar.xz && "
                "tar -xJf zephyr-sdk-0.16.5_linux-x86_64.tar.xz && "
                "cd zephyr-sdk-0.16.5 && ./setup.sh < /dev/null");
    }
    run_wsl("export ZEPHYR_SDK_INSTALL_DIR=~/zephyr-sdk-0.16.5");

    // --- Step 4: Clone repo if not present ---
    std::cout << "\n[4/7] Setting up ZMK repo...\n";
    std::string wsl_zmk = "/mnt/c/keychron/zmk";
    if (run_wsl("test -d " + wsl_zmk + "/app") != 0) {
        run_wsl("mkdir -p /mnt/c/keychron && cd /mnt/c/keychron && "
                "git clone -b rtl8762g https://github.com/Keychron/zmk.git");
        run_wsl("cd " + wsl_zmk + " && west init -l app && west update && west zephyr-export");
    }

    // --- Step 5: Write caps_rgb.c and patch rgb_matrix.c ---
    std::cout << "\n[5/7] Writing custom RGB code...\n";

    // Write caps_rgb.c
    std::ofstream caps(zmk_dir + "\\app\\caps_rgb.c");
    caps << "#include <zmk/leds.h>\n"
         << "#include \"rgb_matrix.h\"\n"
         << "#include \"rgb_matrix_conf.h\"\n"
         << "\n"
         << "bool zmk_rgb_matrix_indicators_user(void) {\n"
         << "    if (keyboard_get_led_state().caps_lock) {\n"
         << "        zmk_rgb_matrix_set_color_all(255, 0, 0);\n"
         << "        return true;\n"
         << "    }\n"
         << "    return false;\n"
         << "}\n";
    caps.close();

    // Ensure CMakeLists.txt has the target_sources line
    run_wsl("grep -q 'caps_rgb.c' " + wsl_zmk + "/app/CMakeLists.txt || "
            "echo 'target_sources(app PRIVATE caps_rgb.c)' >> " + wsl_zmk + "/app/CMakeLists.txt");

    // Patch rgb_matrix.c (add call after indicators_advanced line)
    run_wsl("grep -q 'zmk_rgb_matrix_indicators_user' " + wsl_zmk + "/app/src/rgb/rgb_matrix.c || "
            "sed -i '/zmk_rgb_matrix_indicators_advanced(&rgb_effect_params);/a\\            "
            "zmk_rgb_matrix_indicators_user();' " + wsl_zmk + "/app/src/rgb/rgb_matrix.c");

    // --- Step 6: Build ---
    std::cout << "\n[6/7] Building firmware (5-15 min)...\n";
    if (run_wsl("cd " + wsl_zmk + " && export ZEPHYR_SDK_INSTALL_DIR=~/zephyr-sdk-0.16.5 && "
                "west build -s app -p -b keychron -d app/build -- -DSHIELD=keychron_k2_ultra_ansi") != 0) {
        std::cerr << "BUILD FAILED. Check the output above.\n";
        return 1;
    }

    // Copy .bin to Windows
    run_wsl("cp " + wsl_zmk + "/app/build/zephyr/zmk.bin /mnt/c/Users/" + win_user + "/");

    // --- Step 7: Flash ---
    std::cout << "\n[7/7] Flashing...\n";
    std::cout << "Make sure keyboard is in WIRED mode and plugged in.\n";
    std::cout << "Press Enter when ready to flash... ";
    std::cin.get();

    // Check kdfu is cloned
    if (!fs::exists(kdfu_dir + "\\tools\\kdfu.py")) {
        run_cmd("git clone https://github.com/kaanklky/zmk-v1-ultra-config " + kdfu_dir);
    }

    run_cmd("pip install hidapi --quiet");

    // Patch product ID if needed
    run_cmd("cd " + kdfu_dir + " && "
            "powershell -Command \"(Get-Content tools\\kdfu.py) -replace '0x0c10','0x1620' | "
            "Set-Content tools\\kdfu.py\"");

    if (run_cmd("cd " + kdfu_dir + " && python tools\\kdfu.py info") != 0) {
        std::cerr << "Flasher could not detect keyboard.\n";
        std::cerr << "Make sure it's in wired mode and plugged in.\n";
        return 1;
    }

    if (run_cmd("cd " + kdfu_dir + " && python tools\\kdfu.py flash " + bin_path + " --yes") != 0) {
        std::cerr << "FLASH FAILED.\n";
        return 1;
    }

    std::cout << "\n========================================\n";
    std::cout << " SUCCESS! Keyboard should have rebooted.\n";
    std::cout << " Test: Caps Lock ON -> whole board red\n";
    std::cout << "========================================\n";
    return 0;
}    