#include "ui/settings.h"
#include <windows.h>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <cmath>
#include <map>
#include <locale>

namespace Trigger {
std::string serialize(const Settings& value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "[Trigger]\n" << std::setprecision(17)
        << "frequency_hz=" << value.parameters.frequency << '\n'
        << "duty_percent=" << value.parameters.duty << '\n'
        << "pulse_count=" << value.parameters.count << '\n'
        << "continuous=" << value.parameters.continuous << '\n'
        << "reverse=" << value.parameters.reverse << '\n'
        << "\n[Connection]\n"
        << "simulation=" << value.simulation << '\n'
        << "serial=" << std::quoted(value.serial) << '\n';
    return out.str();
}
bool load_settings(const std::filesystem::path& path, Settings& value, std::string& message) {
    if (!std::filesystem::exists(path)) return true;
    std::ifstream input(path, std::ios::binary);
    input.imbue(std::locale::classic());
    std::string header;
    Settings parsed;
    std::uint64_t count = 0;
    unsigned continuous = 0, reverse = 0, simulation = 0;
    std::getline(input, header);
    if (!header.empty() && header.back() == '\r') header.pop_back();
    bool okay = false;
    if (header == "CAMERA_TRIGGER_SETTINGS_V1") {
        okay = static_cast<bool>(input >> parsed.parameters.frequency >> parsed.parameters.duty >> count >> continuous >> reverse >> simulation >> std::quoted(parsed.serial));
        input >> std::ws;
        okay = okay && input.eof();
    } else {
        input.clear();
        input.seekg(0);
        std::map<std::string, std::string> entries;
        std::string section, line;
        okay = true;
        auto trim = [](const std::string& text) {
            const auto first = text.find_first_not_of(" \t\r");
            return first == std::string::npos ? std::string{} :
                text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
        };
        while (std::getline(input, line)) {
            line = trim(line);
            if (line.empty() || line[0] == ';' || line[0] == '#') continue;
            if (line.front() == '[' && line.back() == ']') {
                section = line.substr(1, line.size() - 2);
                continue;
            }
            const auto equal = line.find('=');
            if (equal == std::string::npos || section.empty()) { okay = false; break; }
            if (!entries.emplace(section + "." + trim(line.substr(0, equal)), trim(line.substr(equal + 1))).second) {
                okay = false; break;
            }
        }
        auto read = [&](const char* key, auto& target) {
            const auto found = entries.find(key);
            if (found == entries.end()) { okay = false; return; }
            std::istringstream field(found->second);
            field.imbue(std::locale::classic());
            if (!(field >> target)) okay = false;
            field >> std::ws;
            if (!field.eof()) okay = false;
        };
        read("Trigger.frequency_hz", parsed.parameters.frequency);
        read("Trigger.duty_percent", parsed.parameters.duty);
        read("Trigger.pulse_count", count);
        read("Trigger.continuous", continuous);
        read("Trigger.reverse", reverse);
        read("Connection.simulation", simulation);
        auto serial = std::quoted(parsed.serial);
        read("Connection.serial", serial);
    }
    okay = okay && count >= 1 && count <= UINT32_MAX &&
        continuous <= 1 && reverse <= 1 && simulation <= 1 && parsed.serial.size() <= 63;
    parsed.parameters.count = static_cast<std::uint32_t>(count);
    parsed.parameters.continuous = continuous != 0;
    parsed.parameters.reverse = reverse != 0;
    parsed.simulation = simulation != 0;
    try { (void)quantize(parsed.parameters); } catch (...) { okay = false; }
    if (okay) {
        parsed.parameters.frequency = std::round(parsed.parameters.frequency);
        value = parsed;
        message = "Previous settings restored";
        return true;
    }
    input.close();
    const auto backup = std::filesystem::path(path.wstring() + L".invalid." + std::to_wstring(GetTickCount64()));
    std::error_code error;
    if (std::filesystem::copy_file(path, backup, std::filesystem::copy_options::none, error)) {
        message = "Invalid settings backed up; defaults restored";
        return true;
    }
    message = "Cannot back up invalid settings; saving is blocked to preserve the file";
    return false;
}
bool save_settings(const std::filesystem::path& path, const Settings& value, std::string& message) {
    try {
        std::filesystem::create_directories(path.parent_path());
        const auto temporary = std::filesystem::path(path.wstring() + L".tmp");
        {
            std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
            output << serialize(value);
            output.flush();
            if (!output) throw std::runtime_error("Could not write settings");
        }
        if (!MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Could not replace settings file");
        message = "Settings saved automatically";
        return true;
    } catch (const std::exception& error) {
        message = error.what();
        return false;
    }
}
}
