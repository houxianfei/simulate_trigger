#pragma once
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace Trigger {
struct Parameters {
    double frequency = 1000;
    double duty = 50;
    std::uint32_t count = 1000;
    bool continuous = false;
    bool reverse = false;
};
struct Configuration {
    std::uint32_t period = 50000;
    std::uint32_t high = 25000;
    std::uint32_t count = 1000;
    std::uint32_t mode = 0;
};
Configuration quantize(const Parameters& value);
bool valid(const Configuration& value);
std::array<std::uint8_t, 8> command(std::uint8_t op, std::uint8_t address, std::uint32_t value = 0);
std::uint32_t decode_reply(const std::array<std::uint8_t, 8>& bytes);
double monotonic_seconds();

struct DeviceInfo {
    std::string serial;
    std::string description;
    bool in_use = false;
};
// Register-level interface shared by the real D2XX transport and simulator.
// Every call, including enumeration and destruction, runs on the worker.
class Transport {
public:
    virtual ~Transport() = default;
    virtual std::vector<DeviceInfo> search() = 0;
    virtual void open(const std::string& serial) = 0;
    virtual void close() noexcept = 0;
    virtual std::uint32_t read(std::uint8_t address) = 0;
    virtual void write(std::uint8_t address, std::uint32_t value) = 0;
};
std::unique_ptr<Transport> make_usb_transport();
class Simulation final : public Transport {
public:
    explicit Simulation(std::function<double()> clock = monotonic_seconds);
    std::vector<DeviceInfo> search() override;
    void open(const std::string& serial) override;
    void close() noexcept override;
    std::uint32_t read(std::uint8_t address) override;
    void write(std::uint8_t address, std::uint32_t value) override;
private:
    void update();
    std::function<double()> clock_;
    Configuration staged_;
    Configuration active_;
    bool connected_ = false;
    bool running_ = false;
    bool stopping_ = false;
    double started_ = 0;
    double stop_time_ = 0;
    std::uint64_t completed_ = 0;
};

struct Snapshot {
    bool connected = false;
    bool running = false;
    bool busy = false;
    bool simulation = false;
    std::string serial;
    std::string message = "Not connected";
    std::string error;
    std::vector<DeviceInfo> devices;
    Configuration config;
    std::uint32_t emitted = 0;
    std::uint32_t firmware = 0;
    std::uint64_t connection_revision = 0;
};
class Driver {
public:
    using Factory = std::function<std::unique_ptr<Transport>()>;
    explicit Driver(Factory usb_factory = make_usb_transport);
    ~Driver();
    Driver(const Driver&) = delete;
    Driver& operator=(const Driver&) = delete;
    void search(bool simulation);
    void connect(bool simulation, const std::string& serial);
    void disconnect();
    void start(const Parameters& parameters);
    void stop();
    Snapshot snapshot() const;
private:
    enum class Operation { Search, Connect, Disconnect, Start, Stop };
    struct Request {
        Operation operation;
        bool simulation = false;
        std::string serial;
        Parameters parameters;
    };
    void enqueue(Request request);
    void run();
    Factory usb_factory_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Request> queue_;
    Snapshot snapshot_;
    bool quit_ = false;
    bool working_ = false;
    std::thread worker_;
};
}
