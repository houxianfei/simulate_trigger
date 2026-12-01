#include "driver/driver.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Trigger {
double monotonic_seconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
bool valid(const Configuration& value) {
    return value.period >= 17 && value.period <= 50000000 && value.high >= 1 &&
        value.high < value.period && (value.mode & ~3u) == 0 &&
        ((value.mode & 1) || value.count != 0);
}
Configuration quantize(const Parameters& value) {
    if (!std::isfinite(value.frequency) || value.frequency < 1 || value.frequency > 3000000)
        throw std::invalid_argument("Frequency must be 1 Hz to 3 MHz.");
    if (!std::isfinite(value.duty) || value.duty <= 0 || value.duty >= 100)
        throw std::invalid_argument("Duty must be greater than 0% and less than 100%.");
    if (!value.continuous && value.count == 0)
        throw std::invalid_argument("Finite pulse count must be 1 to 4294967295.");
    Configuration result;
    result.period = std::max(17u, static_cast<std::uint32_t>(std::floor(50000000.0 / value.frequency + 0.5)));
    result.high = std::clamp(static_cast<std::uint32_t>(std::floor(result.period * value.duty / 100 + 0.5)), 1u, result.period - 1);
    result.count = value.count;
    result.mode = (value.continuous ? 1u : 0u) | (value.reverse ? 2u : 0u);
    return result;
}
std::array<std::uint8_t, 8> command(std::uint8_t op, std::uint8_t address, std::uint32_t value) {
    if (op != 1 && op != 2)
        throw std::invalid_argument("Invalid command operation.");
    if (op == 2)
        value = 0;
    std::array<std::uint8_t, 8> bytes{0xaa, op, address};
    for (unsigned i = 0; i < 4; ++i)
        bytes[3+i] = static_cast<std::uint8_t>(value >> (8*i));
    std::uint64_t word = 0;
    for (unsigned i = 0; i < 8; ++i)
        word |= static_cast<std::uint64_t>(bytes[i]) << (8*i);
    std::uint8_t crc = 0;
    for (int bit = 63; bit >= 0; --bit) {
        const bool feedback = ((crc >> 7) ^ (word >> bit)) & 1;
        crc = static_cast<std::uint8_t>((crc << 1) ^ (feedback ? 7 : 0));
    }
    bytes[7] = crc;
    return bytes;
}
std::uint32_t decode_reply(const std::array<std::uint8_t, 8>& bytes) {
    if (!std::equal(bytes.begin(), bytes.begin()+4, bytes.begin()+4))
        throw std::runtime_error("Invalid USB register reply. Reconnect before continuing.");
    std::uint32_t result = 0;
    for (unsigned i = 0; i < 4; ++i)
        result |= static_cast<std::uint32_t>(bytes[i]) << (8*i);
    return result;
}

Simulation::Simulation(std::function<double()> clock) : clock_(std::move(clock)) {}
std::vector<DeviceInfo> Simulation::search() { return {{"SIM-TRIGGER", "Simulated Camera Trigger", connected_}}; }
void Simulation::open(const std::string& serial) {
    if (serial != "SIM-TRIGGER")
        throw std::runtime_error("Select SIM-TRIGGER.");
    connected_ = true;
}
void Simulation::close() noexcept { connected_ = false; }
void Simulation::update() {
    if (!running_)
        return;
    const double now = stopping_ ? std::min(clock_(), stop_time_) : clock_();
    const double ticks = std::max(0.0, (now - started_) * 50000000.0);
    completed_ = ticks < active_.high ? 0 :
        static_cast<std::uint64_t>(std::floor((ticks - active_.high) / active_.period)) + 1;
    if (!(active_.mode & 1) && completed_ >= active_.count) {
        completed_ = active_.count;
        running_ = false;
    }
    if (stopping_ && clock_() >= stop_time_)
        running_ = false;
}
std::uint32_t Simulation::read(std::uint8_t address) {
    if (!connected_)
        throw std::runtime_error("Simulation is disconnected.");
    update();
    switch (address) {
    case 0: return 0x54524731;
    case 1: return 0x00010000;
    case 0x10: return staged_.period;
    case 0x11: return staged_.high;
    case 0x12: return staged_.count;
    case 0x13: return staged_.mode;
    case 0x20: return running_;
    case 0x21: return static_cast<std::uint32_t>(completed_);
    default: return 0;
    }
}
void Simulation::write(std::uint8_t address, std::uint32_t value) {
    if (!connected_)
        throw std::runtime_error("Simulation is disconnected.");
    update();
    if (!running_) {
        switch (address) {
        case 0x10: staged_.period = value; break;
        case 0x11: staged_.high = value; break;
        case 0x12: staged_.count = value; break;
        case 0x13: staged_.mode = value & 3; break;
        case 0x14: if (valid(staged_)) active_ = staged_; break;
        case 0x15:
            completed_ = 0;
            started_ = clock_();
            running_ = true;
            stopping_ = false;
            break;
        }
    } else if (address == 0x16) {
        const double ticks = std::max(0.0, (clock_() - started_) * 50000000.0);
        const double phase = std::fmod(ticks, active_.period);
        if (phase >= active_.high)
            running_ = false;
        else {
            stopping_ = true;
            stop_time_ = clock_() + (active_.high - phase) / 50000000.0;
        }
    }
}

Driver::Driver(Factory usb_factory) : usb_factory_(std::move(usb_factory)), worker_(&Driver::run, this) {}
Driver::~Driver() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        quit_ = true;
        queue_.clear();
    }
    wake_.notify_one();
    worker_.join(); // Transport close only: never send Stop on shutdown.
}
void Driver::enqueue(Request request) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.size() >= 8)
            return;
        queue_.push_back(std::move(request));
    }
    wake_.notify_one();
}
void Driver::search(bool simulation) { enqueue({Operation::Search, simulation}); }
void Driver::connect(bool simulation, const std::string& serial) { enqueue({Operation::Connect, simulation, serial}); }
void Driver::disconnect() { enqueue({Operation::Disconnect}); }
void Driver::start(const Parameters& value) { Request r{Operation::Start}; r.parameters=value; enqueue(std::move(r)); }
void Driver::stop() { enqueue({Operation::Stop}); }
Snapshot Driver::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto result = snapshot_;
    result.busy = working_ || !queue_.empty();
    return result;
}
void Driver::run() {
    Simulation simulation;
    std::unique_ptr<Transport> usb;
    Transport* session = nullptr;
    Snapshot state;
    auto publish = [&] {
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot_ = state;
    };
    auto poll = [&](bool read_configuration) {
        if (!session)
            return;
        // The entire status snapshot is published together. FPGA pulse count is
        // a point-in-time read and may advance during the remaining transactions.
        if (read_configuration) {
            state.config.period = session->read(0x10);
            state.config.high = session->read(0x11);
            state.config.count = session->read(0x12);
            state.config.mode = session->read(0x13);
            if (!valid(state.config))
                throw std::runtime_error("Device returned invalid staged parameters.");
        }
        state.emitted = session->read(0x21);
        state.running = session->read(0x20) != 0;
        if (!state.running)
            state.emitted = session->read(0x21); // Capture the final completed pulse.
        state.message = state.running ? "Running" : "Idle";
    };
    auto next_poll = std::chrono::steady_clock::now();
    for (;;) {
        Request request{Operation::Search};
        bool have_request = false;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait_until(lock, next_poll, [&] { return quit_ || !queue_.empty(); });
            if (quit_)
                break;
            if (!queue_.empty()) {
                request = std::move(queue_.front());
                queue_.pop_front();
                have_request = true;
            }
            // Background status refresh must not disable the controls or show
            // a user-command busy indicator. Requests are still serialized.
            working_ = have_request;
        }
        try {
            if (have_request) {
                state.error.clear();
                switch (request.operation) {
                case Operation::Search:
                    if (!session) {
                        if (request.simulation)
                            state.devices = simulation.search();
                        else {
                            if (!usb) usb = usb_factory_();
                            state.devices = usb->search();
                        }
                        state.message = "Device search complete";
                    }
                    break;
                case Operation::Connect:
                    if (!session) {
                        if (!request.simulation && !usb) usb = usb_factory_();
                        Transport* candidate = request.simulation ? static_cast<Transport*>(&simulation) : usb.get();
                        try {
                            candidate->open(request.serial);
                            if (candidate->read(0) != 0x54524731)
                                throw std::runtime_error("Selected device is not Camera Trigger firmware.");
                            state.firmware = candidate->read(1);
                        } catch (...) { candidate->close(); throw; }
                        session = candidate;
                        state.connected = true;
                        state.simulation = request.simulation;
                        state.serial = request.serial;
                        ++state.connection_revision;
                    }
                    break;
                case Operation::Disconnect:
                    if (session) session->close();
                    session = nullptr;
                    state.connected = false;
                    state.running = false;
                    state.message = "Disconnected; FPGA execution continues";
                    break;
                case Operation::Start:
                    if (!session) throw std::runtime_error("Connect first.");
                    if (session->read(0x20)) {
                        state.error = "Device is running. Stop before changing parameters.";
                        break;
                    }
                    {
                        const auto config = quantize(request.parameters);
                        session->write(0x10, config.period);
                        session->write(0x11, config.high);
                        session->write(0x12, config.count);
                        session->write(0x13, config.mode);
                        if (session->read(0x10) != config.period || session->read(0x11) != config.high ||
                            session->read(0x12) != config.count || session->read(0x13) != config.mode)
                            throw std::runtime_error("Configuration readback mismatch; Start was not sent.");
                        session->write(0x14, 0);
                        // Ordered read ensures the commit transaction has completed
                        // in the FPGA before sending Start.
                        (void)session->read(0x20);
                        session->write(0x15, 0);
                    }
                    break;
                case Operation::Stop:
                    if (session) session->write(0x16, 0);
                    break;
                }
            }
            poll(have_request && (request.operation == Operation::Connect || request.operation == Operation::Start));
        } catch (const std::invalid_argument& error) {
            state.error = error.what();
        } catch (const std::exception& error) {
            state.error = error.what();
            if (session) session->close();
            session = nullptr;
            state.connected = false;
            state.running = false;
            state.message = "Connection released after error; device may still be running";
        }
        publish();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            working_ = false;
        }
        next_poll = std::chrono::steady_clock::now() + std::chrono::milliseconds(150);
    }
    if (session) session->close();
}
}
