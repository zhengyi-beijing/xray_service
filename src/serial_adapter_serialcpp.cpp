#include "serial_adapter_serialcpp.h"
#include <serial/serial.h>
#include <spdlog/spdlog.h>
#include <string>
#include <stdexcept>
#include <memory>
#include <cstring>
#include <sstream>
#include <iomanip>

// SerialCppAdapter wraps wjwwood/serial (serial/serial.h)
struct SerialCppAdapter : public ISerial {
    serial::Serial port;
    std::string device;
    unsigned int baud;

    SerialCppAdapter(const std::string& dev, unsigned int baudrate)
        : port(dev, baudrate, serial::Timeout::simpleTimeout(1000)),
          device(dev), baud(baudrate) {

        // configure parity/stopbits if needed
        port.setParity(serial::parity_even);
        port.setStopbits(serial::stopbits_one);
        port.setBytesize(serial::eightbits);
    }

    ~SerialCppAdapter() {
        if (port.isOpen())
            port.close();
    }

    size_t write(const uint8_t* data, size_t len) override {
        if (!port.isOpen())
            throw std::runtime_error("serial port closed");

        // Log outgoing data
        std::ostringstream oss;
        oss << "Serial TX [" << len << " bytes]: ";
        for (size_t i = 0; i < len; ++i) {
            oss << std::hex << std::setw(2) << std::setfill('0') << (int)data[i] << " ";
        }
        spdlog::debug(oss.str());

        std::string s(reinterpret_cast<const char*>(data), len);
        size_t r = port.write(s);
        return r;
    }

    size_t read(uint8_t* buf, size_t len, unsigned int timeout_ms) override {
        if (!port.isOpen())
            throw std::runtime_error("serial port closed");

        port.setTimeout(serial::Timeout::simpleTimeout(timeout_ms));
        std::string s = port.read(len);
        size_t r = std::min(len, s.size());
        memcpy(buf, s.data(), r);

        // Log incoming data
        if (r > 0) {
            std::ostringstream oss;
            oss << "Serial RX [" << r << " bytes]: ";
            for (size_t i = 0; i < r; ++i) {
                oss << std::hex << std::setw(2) << std::setfill('0') << (int)buf[i] << " ";
            }
            spdlog::debug(oss.str());
        }

        return r;
    }

    bool reopen() override {
        try {
            if (port.isOpen())
                port.close();
            port.open();
            port.setBaudrate(baud);
            port.setParity(serial::parity_even);
            port.setStopbits(serial::stopbits_one);
            port.setBytesize(serial::eightbits);
            return true;
        } catch(...) {
            return false;
        }
    }
};