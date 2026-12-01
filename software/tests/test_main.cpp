#include "driver/driver.h"
#include "ui/settings.h"
#include <windows.h>
#include <atomic>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace Trigger;
void require(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
template<class Function> void rejects(Function function) {
    bool rejected = false;
    try { function(); } catch (const std::exception&) { rejected = true; }
    require(rejected, "Invalid input was accepted");
}
template<class Predicate> Snapshot wait_for(Driver& driver, Predicate predicate) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(4);
    do {
        auto state = driver.snapshot();
        if (!state.busy && predicate(state)) return state;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    } while (std::chrono::steady_clock::now() < deadline);
    throw std::runtime_error("Worker test timed out");
}
struct FakeState {
    std::atomic<bool> bad_identity{false};
    std::atomic<bool> corrupt_readback{false};
    std::atomic<bool> slow_failure{false};
    std::atomic<bool> entered_slow_read{false};
    std::atomic<unsigned> starts{0};
    std::atomic<unsigned> stops{0};
    std::atomic<unsigned> closes{0};
};
class Fake final : public Transport {
public:
    explicit Fake(std::shared_ptr<FakeState> state) : state_(state) {}
    std::vector<DeviceInfo> search() override { return {{"FAKE", "Hardware-free fixture", false}}; }
    void open(const std::string&) override { simulation_.open("SIM-TRIGGER"); }
    void close() noexcept override { ++state_->closes; simulation_.close(); }
    std::uint32_t read(std::uint8_t address) override {
        if (state_->slow_failure && address == 0x20) {
            state_->entered_slow_read = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(350));
            throw std::runtime_error("Injected USB timeout");
        }
        if (address == 0 && state_->bad_identity) return 0x50440000;
        auto value = simulation_.read(address);
        if (address == 0x11 && state_->corrupt_readback) ++value;
        return value;
    }
    void write(std::uint8_t address, std::uint32_t value) override {
        if (address == 0x15) ++state_->starts;
        if (address == 0x16) ++state_->stops;
        simulation_.write(address, value);
    }
private:
    std::shared_ptr<FakeState> state_;
    Simulation simulation_;
};

int main() {
    try {
        require(command(2,7) == std::array<std::uint8_t,8>{0xaa,2,7,0,0,0,0,0x63}, "PD read CRC vector");
        require(command(1,0xf0,1000) == std::array<std::uint8_t,8>{0xaa,1,0xf0,0xe8,3,0,0,0x54}, "PD write CRC vector");
        require(decode_reply({1,2,3,4,1,2,3,4}) == 0x04030201, "Little-endian reply");
        rejects([] { decode_reply({1,2,3,4,1,2,3,5}); });
        Parameters p;
        p.frequency = 3000000;
        auto c = quantize(p);
        require(c.period==17 && c.high==9, "3 MHz quantization");
        p.frequency=1;
        require(quantize(p).period==50000000, "1 Hz quantization");
        p.duty=0.000001;
        require(quantize(p).high==1, "minimum pulse width");
        p.duty=100;
        rejects([&] { quantize(p); });
        p=Parameters{};
        p.count=0;
        rejects([&] { quantize(p); });

        double now=0;
        Simulation sim([&] { return now; });
        sim.open("SIM-TRIGGER");
        sim.write(0x12,2);
        sim.write(0x14,0);
        sim.write(0x15,0);
        now=0.002;
        require(sim.read(0x20)==0 && sim.read(0x21)==2, "finite completion");
        sim.write(0x13,1);
        sim.write(0x14,0);
        sim.write(0x15,0);
        now+=0.0002;
        sim.write(0x16,0);
        require(sim.read(0x20)==1, "Stop truncated high pulse");
        now+=0.0004;
        require(sim.read(0x20)==0 && sim.read(0x21)==1, "Stop did not complete high pulse");
        sim.write(0x15,0);
        sim.close();
        now+=1;
        sim.open("SIM-TRIGGER");
        require(sim.read(0x20)==1 && sim.read(0x21)>=999, "Simulation disconnect stopped execution");
        sim.write(0x10,99);
        require(sim.read(0x10)==50000, "Running parameter edit accepted");

        {
            Driver driver;
            driver.search(true);
            wait_for(driver, [](const Snapshot& s) { return s.devices.size()==1; });
            driver.connect(true,"SIM-TRIGGER");
            wait_for(driver, [](const Snapshot& s) { return s.connected; });
            p=Parameters{};
            p.continuous=true;
            driver.start(p);
            wait_for(driver, [](const Snapshot& s) { return s.running; });
            driver.disconnect();
            wait_for(driver, [](const Snapshot& s) { return !s.connected; });
            driver.connect(true,"SIM-TRIGGER");
            auto s=wait_for(driver, [](const Snapshot& value) { return value.connected; });
            require(s.running && s.connection_revision==2, "Worker reconnect lost execution");
            driver.stop();
            wait_for(driver, [](const Snapshot& value) { return value.connected && !value.running; });
        }
        auto fake=std::make_shared<FakeState>();
        {
            Driver driver([=] { return std::make_unique<Fake>(fake); });
            fake->bad_identity=true;
            driver.connect(false,"FAKE");
            wait_for(driver, [](const Snapshot& s) { return !s.error.empty(); });
            require(fake->starts==0 && fake->stops==0, "Wrong firmware received a command");
            fake->bad_identity=false;
            driver.connect(false,"FAKE");
            wait_for(driver, [](const Snapshot& s) { return s.connected; });
            fake->corrupt_readback=true;
            driver.start(Parameters{});
            wait_for(driver, [](const Snapshot& s) { return !s.connected && !s.error.empty(); });
            require(fake->starts==0, "Start sent after readback mismatch");
            fake->corrupt_readback=false;
            driver.connect(false,"FAKE");
            wait_for(driver, [](const Snapshot& s) { return s.connected; });
            fake->slow_failure=true;
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
            while (!fake->entered_slow_read && std::chrono::steady_clock::now()<deadline)
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            require(fake->entered_slow_read, "Slow poll fixture not reached");
            require(!driver.snapshot().busy, "Background polling incorrectly marks user commands busy");
            const auto begin=std::chrono::steady_clock::now();
            for (int i=0;i<1000;++i) (void)driver.snapshot();
            require(std::chrono::steady_clock::now()-begin<std::chrono::milliseconds(100), "UI snapshot blocked on USB");
            wait_for(driver, [](const Snapshot& s) { return !s.connected && !s.error.empty(); });
        }
        require(fake->stops==0, "Shutdown or error sent Stop");
        {
            auto shutdown=std::make_shared<FakeState>();
            {
                Driver driver([=] { return std::make_unique<Fake>(shutdown); });
                driver.connect(false,"FAKE");
                wait_for(driver, [](const Snapshot& s) { return s.connected; });
                Parameters continuous;
                continuous.continuous=true;
                driver.start(continuous);
                wait_for(driver, [](const Snapshot& s) { return s.running; });
            }
            require(shutdown->starts==1 && shutdown->stops==0 && shutdown->closes>0, "Shutdown lifecycle");
        }
        wchar_t executable[32768]{};
        GetModuleFileNameW(nullptr, executable, static_cast<DWORD>(std::size(executable)));
        const auto path=std::filesystem::path(executable).parent_path()/L"test_config"/L"test.ini";
        std::filesystem::create_directories(path.parent_path());
        Settings settings;
        settings.simulation=true;
        settings.serial="SIM-TRIGGER";
        settings.parameters.frequency=3000000;
        settings.parameters.duty=37.5;
        settings.parameters.count=4294967295u;
        settings.parameters.continuous=true;
        settings.parameters.reverse=true;
        std::string message;
        require(save_settings(path,settings,message), "Save settings");
        Settings loaded;
        require(load_settings(path,loaded,message) && serialize(loaded)==serialize(settings), "Settings round trip");
        require(serialize(loaded).find("[Trigger]\nfrequency_hz=3000000\n") == 0, "INI format and integer frequency");
        { std::ofstream legacy(path); legacy << "CAMERA_TRIGGER_SETTINGS_V1\n1234.6 37.5 42 1 1 1\n\"SIM-TRIGGER\"\n"; }
        require(load_settings(path,loaded,message) && loaded.parameters.frequency==1235 &&
            loaded.parameters.count==42 && loaded.parameters.reverse, "Legacy settings migration and integer rounding");
        require(save_settings(path,loaded,message), "Write migrated INI");
        Settings migrated;
        require(load_settings(path,migrated,message) && serialize(migrated)==serialize(loaded), "Reload migrated INI");
        { std::ofstream bad(path); bad << "broken configuration"; }
        loaded=Settings{};
        require(load_settings(path,loaded,message) && loaded.parameters.frequency==1000 && message.find("backed up")!=std::string::npos,
            "Corrupt settings recovery");
        std::cout << "PASS: protocol, quantization, simulation, worker lifecycle, error handling, responsiveness, settings\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
