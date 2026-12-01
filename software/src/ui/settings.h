#pragma once
#include "driver/driver.h"
#include <filesystem>

namespace Trigger {
struct Settings {
    Parameters parameters;
    bool simulation = false;
    std::string serial;
};
std::string serialize(const Settings& value);
bool load_settings(const std::filesystem::path& path, Settings& value, std::string& message);
bool save_settings(const std::filesystem::path& path, const Settings& value, std::string& message);
}
