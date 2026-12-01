#pragma once
#include "driver/driver.h"
#include "ui/settings.h"
#include <filesystem>

namespace Trigger {
class ui {
public:
    explicit ui(bool persist = true, const std::filesystem::path& directory = {});
    ~ui();
    void draw();
    void draw(const Snapshot& snapshot);
    bool is_open() const { return open_; }
private:
    void persist(bool force = false);
    Driver driver_;
    Settings settings_;
    bool open_ = true;
    bool persist_ = true;
    bool save_allowed_ = true;
    std::filesystem::path settings_path_;
    std::string settings_status_;
    std::string saved_;
    std::string pending_;
    double dirty_since_ = 0;
    double last_save_attempt_ = -1;
    std::uint64_t connection_revision_ = 0;
    char count_text_[24] = "1000";
};
}
