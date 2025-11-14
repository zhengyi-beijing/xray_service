#pragma once
#include <cstdint>
#include <cstddef>

// Minimal serial abstraction interface
struct ISerial {
    virtual ~ISerial() = default;
    virtual size_t write(const uint8_t* data, size_t len) = 0;
    virtual size_t read(uint8_t* buf, size_t len, unsigned int timeout_ms) = 0;
    virtual void flush() {}
    virtual void close() {}
    virtual void reopen() {}
};