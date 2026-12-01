#include "driver/driver.h"
#include <stdexcept>
#ifndef TRIGGER_NO_USB
#pragma warning(push)
#pragma warning(disable: 4828)
#include "ftd2xx.h"
#pragma warning(pop)
#include <algorithm>
#endif

namespace Trigger {
#ifdef TRIGGER_NO_USB
std::unique_ptr<Transport> make_usb_transport() {
    throw std::runtime_error("Hardware USB is disabled in this test executable.");
}
#else
namespace {
void check(FT_STATUS status, const char* operation) {
    if (status != FT_OK)
        throw std::runtime_error(std::string(operation) + " failed (D2XX " + std::to_string(status) + "). Check the USB cable and driver.");
}
class USB final : public Transport {
public:
    ~USB() override { close(); }
    std::vector<DeviceInfo> search() override {
        DWORD total = 0;
        check(FT_CreateDeviceInfoList(&total), "Search USB");
        std::vector<DeviceInfo> found;
        for (DWORD i = 0; i < total; ++i) {
            DWORD flags = 0, type = 0, id = 0, location = 0;
            char serial[64]{}, description[128]{};
            FT_HANDLE unused = nullptr;
            check(FT_GetDeviceInfoDetail(i, &flags, &type, &id, &location, serial, description, &unused), "Read device information");
            if (type == FT_DEVICE_232H && serial[0])
                found.push_back({serial, description, (flags & FT_FLAGS_OPENED) != 0});
        }
        return found;
    }
    void open(const std::string& serial) override {
        close();
        const auto devices = search();
        const auto selected = std::find_if(devices.begin(), devices.end(), [&](const DeviceInfo& value) { return value.serial == serial; });
        if (selected == devices.end() || selected->in_use)
            throw std::runtime_error("Selected FT232H is unavailable or in use.");
        check(FT_OpenEx(const_cast<char*>(serial.c_str()), FT_OPEN_BY_SERIAL_NUMBER, &handle_), "Open FT232H");
        try {
            check(FT_ResetDevice(handle_), "Reset transport");
            check(FT_SetTimeouts(handle_, 20, 1000), "Set timeouts");
            check(FT_SetUSBParameters(handle_, 65536, 65536), "Set USB buffers");
            check(FT_SetLatencyTimer(handle_, 2), "Set latency");
            check(FT_SetFlowControl(handle_, FT_FLOW_RTS_CTS, 0, 0), "Set flow control");
            check(FT_SetBitMode(handle_, 0xff, 0), "Reset FIFO mode");
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            check(FT_SetBitMode(handle_, 0xff, 0x40), "Enable synchronous FIFO");
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            check(FT_Purge(handle_, FT_PURGE_RX | FT_PURGE_TX), "Purge transport");
        } catch (...) { close(); throw; }
    }
    void close() noexcept override {
        if (handle_) FT_Close(handle_);
        handle_ = nullptr;
    }
    void write(std::uint8_t address, std::uint32_t value) override {
        send(command(1, address, value));
    }
    std::uint32_t read(std::uint8_t address) override {
        send(command(2, address));
        std::array<std::uint8_t, 8> bytes{};
        std::size_t offset = 0;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
        while (offset < bytes.size() && std::chrono::steady_clock::now() < deadline) {
            DWORD available = 0;
            check(FT_GetQueueStatus(handle_, &available), "Read USB queue");
            if (available) {
                DWORD received = 0;
                const auto wanted = std::min<DWORD>(available, static_cast<DWORD>(bytes.size() - offset));
                check(FT_Read(handle_, bytes.data()+offset, wanted, &received), "Read register");
                if (received > wanted) throw std::runtime_error("Invalid USB read length.");
                offset += received;
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        if (offset != bytes.size())
            throw std::runtime_error("Register response timed out. Reconnect the device.");
        return decode_reply(bytes);
    }
private:
    void send(const std::array<std::uint8_t, 8>& bytes) {
        if (!handle_) throw std::runtime_error("USB is not connected.");
        DWORD written = 0;
        check(FT_Write(handle_, const_cast<std::uint8_t*>(bytes.data()), static_cast<DWORD>(bytes.size()), &written), "Write command");
        if (written != bytes.size())
            throw std::runtime_error("Partial USB command. Reset the FPGA before reconnecting; command bytes were not retried.");
    }
    FT_HANDLE handle_ = nullptr;
};
}
std::unique_ptr<Transport> make_usb_transport() { return std::make_unique<USB>(); }
#endif
}
