#pragma once
#include "iserial.h"
#include <spdlog/spdlog.h>
#include <mutex>
#include <queue>
#include <vector>
#include <cstring>
#include <stdexcept>
#include <chrono>
#include <thread>
#include <sstream>
#include <iomanip>

struct MockSerialExt : public ISerial {
    std::mutex m;
    std::vector<uint8_t> write_log;
    std::queue<std::vector<uint8_t>> responses;
    bool simulateDisconnect = false;
    unsigned int readDelayMs = 0;

    size_t write(const uint8_t* data, size_t len) override {
        std::lock_guard<std::mutex> lk(m);
        if (simulateDisconnect) throw std::runtime_error("mock serial disconnected on write");
        write_log.insert(write_log.end(), data, data + len);
        
        // Log mock serial TX
        std::ostringstream oss;
        oss << "MockSerial TX [" << len << " bytes]: ";
        for (size_t i = 0; i < len; ++i) {
            oss << std::hex << std::setw(2) << std::setfill('0') << (int)data[i] << " ";
        }
        spdlog::debug(oss.str());
        
        return len;
    }
    size_t read(uint8_t* buf, size_t len, unsigned int timeout_ms) override {
        std::lock_guard<std::mutex> lk(m);
        if (simulateDisconnect) throw std::runtime_error("mock serial disconnected on read");
        if (responses.empty()) {
            if (readDelayMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(readDelayMs));
            return 0;
        }
        auto v = responses.front(); responses.pop();
        size_t r = std::min(len, v.size());
        memcpy(buf, v.data(), r);
        
        // Log mock serial RX
        if (r > 0) {
            std::ostringstream oss;
            oss << "MockSerial RX [" << r << " bytes]: ";
            for (size_t i = 0; i < r; ++i) {
                oss << std::hex << std::setw(2) << std::setfill('0') << (int)buf[i] << " ";
            }
            spdlog::debug(oss.str());
        }
        
        return r;
    }
    void reopen() override {
        std::lock_guard<std::mutex> lk(m);
    }
    void pushResponse(const std::vector<uint8_t>& v) {
        std::lock_guard<std::mutex> lk(m);
        responses.push(v);
    }
    void setDisconnected(bool v) { std::lock_guard<std::mutex> lk(m); simulateDisconnect = v; }
    std::string lastWriteAsString() {
        std::lock_guard<std::mutex> lk(m);
        return std::string(reinterpret_cast<const char*>(write_log.data()), write_log.size());
    }
};
