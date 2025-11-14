#pragma once
#include "iserial.h"
#include <spdlog/spdlog.h>
#include <vector>
#include <cstring>
#include <cstdint>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <random>

// X-ray device simulator - simulates responses to serial commands
struct XraySimulator : public ISerial {
    double simulated_kV = 0.0;
    double simulated_mA = 0.0;
    double simulated_tempC = 25.0;
    bool simulated_enabled = false;
    int simulated_fault = 0;

    mutable std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<double> temp_noise{-2.0, 2.0};
    std::uniform_real_distribution<double> reading_noise{-0.5, 0.5};

    XraySimulator() {
        spdlog::info("XraySimulator initialized");
    }

    ~XraySimulator() override = default;

    size_t write(const uint8_t* data, size_t len) override {
        // Log outgoing command
        std::ostringstream oss;
        oss << "XraySimulator TX [" << len << " bytes]: ";
        for (size_t i = 0; i < len; ++i) {
            oss << std::hex << std::setw(2) << std::setfill('0') << (int)data[i] << " ";
        }
        spdlog::debug(oss.str());

        // Parse and handle commands (simple text-based protocol)
        std::string cmd(reinterpret_cast<const char*>(data), len);
        
        // Remove common frame markers
        if (cmd.size() > 0 && cmd.front() == 0x02) cmd = cmd.substr(1);
        if (cmd.size() > 0 && cmd.back() == 0x03) cmd = cmd.substr(0, cmd.size() - 1);

        spdlog::debug("XraySimulator processing command: {}", cmd);

        // Handle specific commands
        if (cmd.find("ENBL") != std::string::npos) {
            if (cmd.find("1") != std::string::npos) {
                simulated_enabled = true;
                spdlog::info("XraySimulator: X-ray enabled");
            } else {
                simulated_enabled = false;
                spdlog::info("XraySimulator: X-ray disabled");
            }
        } else if (cmd.find("VSET") != std::string::npos) {
            // VSET 1200 - set to 120.0 kV
            size_t pos = cmd.find("VSET");
            if (pos != std::string::npos) {
                std::string val_str = cmd.substr(pos + 4);
                simulated_kV = std::stod(val_str) / 10.0;
                spdlog::info("XraySimulator: Voltage set to {} kV", simulated_kV);
            }
        } else if (cmd.find("ISET") != std::string::npos) {
            // ISET 1500 - set to 150.0 mA
            size_t pos = cmd.find("ISET");
            if (pos != std::string::npos) {
                std::string val_str = cmd.substr(pos + 4);
                simulated_mA = std::stod(val_str) / 10.0;
                spdlog::info("XraySimulator: Current set to {} mA", simulated_mA);
            }
        } else if (cmd.find("FLT") != std::string::npos) {
            simulated_fault = 0;
            spdlog::info("XraySimulator: Fault cleared");
        }

        return len;
    }

    size_t read(uint8_t* buf, size_t len, unsigned int timeout_ms) override {
        // Simulate a response
        std::string response;

        // The command was just written, determine response based on last command context
        // For simplicity, return status values
        double kV_read = simulated_kV + reading_noise(rng);
        double mA_read = simulated_mA + reading_noise(rng);
        double temp_read = simulated_tempC + temp_noise(rng);

        // Format: "VMON 1200;" (voltage monitor in 0.1kV units)
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(0);
        int kV_val = static_cast<int>(kV_read * 10);
        int mA_val = static_cast<int>(mA_read * 10);
        int temp_val = static_cast<int>(temp_read * 10);

        // Return a simple status packet
        response = "STAT OK;";  // or any expected response format

        // Log RX
        std::ostringstream log_oss;
        log_oss << "XraySimulator RX [" << response.size() << " bytes]: ";
        for (size_t i = 0; i < response.size(); ++i) {
            log_oss << std::hex << std::setw(2) << std::setfill('0') << (int)(uint8_t)response[i] << " ";
        }
        spdlog::debug(log_oss.str());

        size_t copy_len = std::min(len, response.size());
        memcpy(buf, response.data(), copy_len);
        return copy_len;
    }

    void reopen() override {
        spdlog::debug("XraySimulator: reopen called");
    }

    // Get simulated status
    struct SimulatedStatus {
        double kV;
        double mA;
        double tempC;
        bool enabled;
        int fault;
    };

    SimulatedStatus getStatus() const {
        double kV_noise = const_cast<std::uniform_real_distribution<double>&>(reading_noise)(const_cast<std::mt19937&>(rng));
        double mA_noise = const_cast<std::uniform_real_distribution<double>&>(reading_noise)(const_cast<std::mt19937&>(rng));
        double temp_noise_val = const_cast<std::uniform_real_distribution<double>&>(temp_noise)(const_cast<std::mt19937&>(rng));

        return {
            simulated_kV + kV_noise,
            simulated_mA + mA_noise,
            simulated_tempC + temp_noise_val,
            simulated_enabled,
            simulated_fault
        };
    }
};
