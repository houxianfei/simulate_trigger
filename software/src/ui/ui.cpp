#include "ui/ui.h"
#include "app_version.h"
#include "imgui.h"
#include <windows.h>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <cfloat>

namespace Trigger {
ui::ui(bool persist, const std::filesystem::path& directory) : persist_(persist) {
    if (persist_) {
        try {
            wchar_t executable[32768]{};
            GetModuleFileNameW(nullptr, executable, static_cast<DWORD>(std::size(executable)));
            const auto folder = directory.empty() ? std::filesystem::path(executable).parent_path() / L"cfg" : directory;
            settings_path_ = folder / L"camera_trigger.ini";
            std::filesystem::create_directories(folder);
            // Let ImGui persist window position/size independently from business settings.
            static std::string layout_path;
            layout_path = (folder / L"camera_trigger_layout.ini").u8string();
            ImGui::GetIO().IniFilename = layout_path.c_str();
            const bool migrate = !std::filesystem::exists(settings_path_) &&
                std::filesystem::exists(folder / L"camera_trigger.cfg");
            save_allowed_ = load_settings(migrate ? folder / L"camera_trigger.cfg" : settings_path_, settings_, settings_status_);
        } catch (const std::exception& error) {
            save_allowed_ = false;
            settings_status_ = error.what();
        }
    }
    std::snprintf(count_text_, sizeof(count_text_), "%u", settings_.parameters.count);
}
ui::~ui() { persist(true); }
void ui::persist(bool force) {
    if (!persist_ || !save_allowed_ || settings_path_.empty()) return;
    try { (void)quantize(settings_.parameters); } catch (...) { return; }
    const auto text = serialize(settings_);
    if (text != pending_) {
        pending_ = text;
        dirty_since_ = ImGui::GetTime();
    }
    if ((force || (ImGui::GetTime() - dirty_since_ >= 0.5 && ImGui::GetTime() - last_save_attempt_ >= 1)) && text != saved_) {
        last_save_attempt_ = ImGui::GetTime();
        if (save_settings(settings_path_, settings_, settings_status_)) saved_ = text;
    }
}
void ui::draw() { draw(driver_.snapshot()); }
void ui::draw(const Snapshot& state) {
    if (state.connected && connection_revision_ != state.connection_revision) {
        connection_revision_ = state.connection_revision;
        settings_.simulation = state.simulation;
        settings_.serial = state.serial;
    }
    ImGui::SetNextWindowSize(ImVec2(730, 670), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(580, 420), ImVec2(FLT_MAX, FLT_MAX));
    if (!ImGui::Begin("Main UI - Camera Trigger", &open_)) {
        ImGui::End();
        persist();
        return;
    }
    ImGui::TextUnformatted("Camera Trigger");
    ImGui::SameLine();
    ImGui::TextDisabled("LVCMOS33 | Clock 50 MHz");
    ImGui::Separator();
    ImGui::BeginDisabled(state.connected || state.busy);
    int mode = settings_.simulation ? 1 : 0;
    ImGui::SetNextItemWidth(230);
    if (ImGui::Combo("Mode", &mode, "USB 2.0 / FT232H\0Simulation\0")) {
        settings_.simulation = mode == 1;
        settings_.serial.clear();
        driver_.search(settings_.simulation);
    }
    if (ImGui::Button("Search USB / devices")) driver_.search(settings_.simulation);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(280);
    const auto preview = settings_.serial.empty() ? "Select device" : settings_.serial.c_str();
    if (ImGui::BeginCombo("Device", preview)) {
        for (const auto& device : state.devices) {
            const auto label = device.serial + (device.in_use ? " (in use)" : "");
            ImGui::BeginDisabled(device.in_use);
            if (ImGui::Selectable(label.c_str(), settings_.serial == device.serial)) settings_.serial = device.serial;
            ImGui::EndDisabled();
        }
        ImGui::EndCombo();
    }
    ImGui::BeginDisabled(settings_.serial.empty());
    if (ImGui::Button("Connect")) driver_.connect(settings_.simulation, settings_.serial);
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!state.connected || state.busy);
    if (ImGui::Button("Disconnect")) driver_.disconnect();
    ImGui::EndDisabled();
    if (state.simulation && state.connected)
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1), "SIMULATION - no hardware output");
    ImGui::Text("Software version: %s", PD_APP_VERSION);
    if (state.connected)
        ImGui::Text("Firmware version: %u.%u.%u%s", (state.firmware >> 16) & 255,
            (state.firmware >> 8) & 255, state.firmware & 255, state.simulation ? " (simulated)" : "");
    else
        ImGui::TextUnformatted("Firmware version: Not connected");
    ImGui::Spacing();
    ImGui::SeparatorText("Trigger settings");
    ImGui::BeginDisabled(state.running || state.busy);
    ImGui::SetNextItemWidth(230);
    int frequency = static_cast<int>(settings_.parameters.frequency);
    if (ImGui::InputInt("Frequency (Hz)", &frequency, 1, 100))
        settings_.parameters.frequency = frequency;
    ImGui::SetNextItemWidth(230);
    ImGui::InputDouble("Duty (%)", &settings_.parameters.duty, 0.1, 1, "%.3f");
    ImGui::Checkbox("Continuous", &settings_.parameters.continuous);
    ImGui::BeginDisabled(settings_.parameters.continuous);
    ImGui::SetNextItemWidth(230);
    ImGui::InputText("Pulse count", count_text_, sizeof(count_text_), ImGuiInputTextFlags_CharsDecimal);
    ImGui::EndDisabled();
    int direction = settings_.parameters.reverse ? 1 : 0;
    ImGui::SetNextItemWidth(230);
    if (ImGui::Combo("Scan direction", &direction, "Forward (low)\0Reverse (high)\0"))
        settings_.parameters.reverse = direction == 1;
    ImGui::EndDisabled();
    std::string validation;
    Configuration config;
    try {
        std::uint64_t count = 0;
        const auto end = count_text_ + std::strlen(count_text_);
        const auto parsed = std::from_chars(count_text_, end, count);
        if (!settings_.parameters.continuous && (parsed.ec != std::errc{} || parsed.ptr != end || count < 1 || count > UINT32_MAX))
            throw std::invalid_argument("Pulse count must be 1 to 4294967295.");
        if (parsed.ec == std::errc{} && parsed.ptr == end && count >= 1 && count <= UINT32_MAX)
            settings_.parameters.count = static_cast<std::uint32_t>(count);
        config = quantize(settings_.parameters);
    } catch (const std::exception& error) { validation = error.what(); }
    if (validation.empty()) {
        ImGui::Text("Actual frequency: %.0f Hz", 50000000.0 / config.period);
        ImGui::Text("Actual duty: %.3f%% | High: %.3f us | Low: %.3f us",
            100.0 * config.high / config.period, config.high * 0.02, (config.period - config.high) * 0.02);
        ImGui::TextDisabled("Frequency error: %+.6f%% | Resolution: 20 ns",
            (50000000.0 / config.period / settings_.parameters.frequency - 1) * 100);
    } else {
        ImGui::TextWrapped("%s", validation.c_str());
    }
    ImGui::BeginDisabled(!state.connected || state.running || state.busy || !validation.empty());
    if (ImGui::Button("Start", ImVec2(100, 0))) driver_.start(settings_.parameters);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!state.connected || !state.running || state.busy);
    if (ImGui::Button("Stop", ImVec2(100, 0))) driver_.stop();
    ImGui::EndDisabled();
    ImGui::TextDisabled("Disconnecting or closing this app keeps FPGA execution running.");
    ImGui::Spacing();
    ImGui::SeparatorText("Device status");
    ImGui::Text("Status: %s%s", state.message.c_str(), state.busy ? " (communicating...)" : "");
    if (state.connected) {
        ImGui::Text("Completed pulses: %u", state.emitted);
        ImGui::Text("Device readback: %.0f Hz / %.3f%% / %s",
            50000000.0 / state.config.period, 100.0 * state.config.high / state.config.period,
            (state.config.mode & 2) ? "Reverse" : "Forward");
        if (!(state.config.mode & 1) && state.config.count) {
            const float progress = std::min(1.0f, static_cast<float>(state.emitted) / state.config.count);
            ImGui::ProgressBar(progress, ImVec2(-1, 0));
        } else {
            ImGui::TextDisabled("Continuous mode | completed count wraps at 2^32");
        }
    }
    if (!state.error.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.45f, 0.4f, 1));
        ImGui::TextWrapped("%s", state.error.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::TextWrapped("%s", settings_status_.c_str());
    ImGui::Separator();
    const auto& io = ImGui::GetIO();
    ImGui::TextDisabled("%.1f FPS | %.2f ms/frame", io.Framerate, io.Framerate > 0 ? 1000.0 / io.Framerate : 0);
    ImGui::End();
    persist();
}
}
