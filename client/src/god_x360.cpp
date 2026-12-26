#include "god_install.hpp"
#include <cerrno>
#include <cstdio>
#include <string>
#include <xsdk/display.h>
#include <xsdk/gpu.h>
#include <xsdk/log.h>
#include <xsdk/present.h>
#include <xsdk/text.h>
#include <xsdk/thread.h>
#include <xsdk/xam.h>

#ifndef TUBE360_GOD_MANIFEST_SHA256
#error The GOD bootstrap must be bound to its exact bundled manifest SHA-256.
#endif

namespace {
// The SDK's bitmap font is embedded in the executable. No SDL, external fonts,
// network, user settings or account files are needed to display install errors.
class Screen {
    bool gpu = false, present = false, text = false;
    uint32_t width = 0, height = 0;
    static std::string wrap(const std::string& s, size_t columns) {
        std::string out; size_t line = 0;
        for (char c : s) {
            if (c == '\n') line = 0;
            else if (line == columns) { out += '\n'; line = 0; }
            out += c; if (c != '\n') ++line;
        }
        return out;
    }
public:
    ~Screen() { close(); }
    bool open() {
        if (gpu) return present && text;
        gpu = NT_SUCCESS(xsdk_gpu_open()); if (!gpu) return false;
        present = NT_SUCCESS(xsdk_present_open(XSDK_DISPLAY_720P, 2, 1, &width, &height));
        if (!present) return false;
        text = NT_SUCCESS(xsdk_text_open()); return text;
    }
    bool show(const std::string& heading, const std::string& details, bool error = false) {
        if (!present || !text || width < 160 || height < 160) return false;
        uint32_t address = 0;
        if (!NT_SUCCESS(xsdk_present_begin(&address, 1500))) return false;
        const uint32_t scale = width >= 1000 ? 2 : 1, margin = width / 20;
        const size_t columns = (width - margin * 2) / (XSDK_TEXT_CELL_WIDTH * scale);
        xsdk_gpu_resolve(address, width, height, 0xFF111118);
        xsdk_gpu_set_target(width, height);
        xsdk_text_draw(margin, height / 12, scale, 0xFFFFFFFF, "Tube360 GOD");
        xsdk_text_draw(margin, height / 12 + 40 * scale, scale, error ? 0xFFFF9090 : 0xFFFFFFFF,
                       wrap(heading, columns).c_str());
        xsdk_text_draw(margin, height / 12 + 80 * scale, scale, 0xFFCCCCD5,
                       wrap(details, columns).c_str());
        xsdk_gpu_resolve(address, width, height, 0xFF111118);
        xsdk_present_end();
        return NT_SUCCESS(xsdk_gpu_wait(xsdk_gpu_fence(), 1500));
    }
    bool close() {
        if (present) { xsdk_present_close(); present = false; }
        if (text) { xsdk_text_close(); text = false; }
        bool ok = true;
        if (gpu) { ok = NT_SUCCESS(xsdk_gpu_close()); gpu = false; }
        return ok;
    }
};
std::string explain(const std::string& error) {
    if (error == "manifest" || error.rfind("payload:", 0) == 0)
        return "A bundled file is missing or could not be verified.\nCopy the complete GOD package again.";
    if (error == "recovery_pending" || error.find("rollback_pending") != std::string::npos ||
        error.find("journal_pending") != std::string::npos)
        return "The interrupted installation needs recovery.\nKeep its original drive connected and retry.";
    if (error == "cancelled") return "The installation was stopped. It is safe to retry.";
    if (error.find(' ') != std::string::npos) return error; // Native launch/display errors are already English.
    return "Could not finish writing the installation.\nConnect writable HDD or USB storage and retry.";
}
bool retry(Screen& screen, const std::string& error) {
    xsdk_log_write("god: installation/launch failed: %s", error.c_str());
    const std::string details = explain(error) + "\n\nYour settings and history have been kept.\nPress A to retry, or B to exit.";
    if (!screen.open()) return false;
    bool released = false;
    while (true) {
        // XAM renders its Guide during presents; keep presenting this error
        // screen while waiting for input, and do not act on Guide navigation.
        if (!screen.show("Could not open Tube360", details, true)) return false;
        if (xsdk_system_ui_open()) { released = false; xsdk_thread_sleep(20); continue; }
        uint16_t buttons = 0;
        for (unsigned user = 0; user < 4; ++user) {
            INPUT_STATE state{};
            if (XamInputGetState(user, 0, &state) == ERROR_SUCCESS) buttons |= state.gamepad.buttons;
        }
        if (!buttons) released = true;
        if (released && (buttons & (INPUT_GAMEPAD_B | INPUT_GAMEPAD_BACK))) return false;
        if (released && (buttons & INPUT_GAMEPAD_A)) return true;
        xsdk_thread_sleep(20);
    }
}
}

int main() {
    Screen screen;
    if (!screen.open()) { std::fprintf(stderr, "Tube360 GOD: could not initialize embedded status screen\n"); return 1; }
    god_install::Options options;
    options.sourceRoot = "game:/";
    options.manifestSha256 = TUBE360_GOD_MANIFEST_SHA256;
    // SDK aliases retain the closing separator required by native device roots.
    // Raw device paths lose it during POSIX normalization and cannot be stat'ed.
    options.deviceRoots = {"hdd:/", "usb0:/", "usb1:/", "usb2:/"};
    options.progress = [&](const std::string& phase, const std::string& path, size_t done, size_t total) {
        xsdk_log_write("god: %s %u/%u %s", phase.c_str(), unsigned(done), unsigned(total), path.c_str());
        std::string action;
        if (phase == "verify") action = "Checking bundled files";
        else if (phase == "stage") action = "Preparing writable installation";
        else if (phase == "publish") action = "Finishing installation";
        else if (phase == "reuse") action = "Opening installed Tube360";
        else action = "Installation ready";
        return screen.show(action, std::to_string(done) + " / " + std::to_string(total) + "\n" + path +
                           "\n\nSettings and history stay on your writable drive.");
    };
    while (true) {
        const auto result = god_install::install(options);
        if (!result.ok) { if (retry(screen, result.error)) continue; return 1; }
        // Never hand XAM an incomplete installation or a path inside the GOD.
        if (result.executable.empty()) { if (retry(screen, "No verified installed launcher")) continue; return 1; }
        screen.show("Opening Tube360", result.directory);
        if (!screen.close()) { if (retry(screen, "Could not return display to the system")) continue; return 1; }
        errno = 0;
        xsdk_launch(result.executable.c_str(), nullptr, 0);
        const int saved = errno;
        if (!retry(screen, "Installed launcher could not start (error " + std::to_string(saved) + ")")) return 1;
    }
}
