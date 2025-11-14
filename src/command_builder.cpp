#include "command_builder.h"
#include <algorithm>
#include <cstdint>

std::vector<uint8_t> DefaultSpellmanBuilder::buildRequest(const std::string& body) {
    std::vector<uint8_t> out;
    out.push_back(0x02);
    out.insert(out.end(), body.begin(), body.end());
    uint16_t s = 0;
    for (unsigned char c : body) s += static_cast<uint8_t>(c);
    int16_t neg = -static_cast<int16_t>(s);
    uint8_t cs = static_cast<uint8_t>(neg & 0xFF);
    cs &= 0x7F;
    cs |= 0x40;
    out.push_back(cs);
    out.push_back(0x0D);
    out.push_back(0x0A);
    return out;
}

std::optional<std::string> DefaultSpellmanBuilder::parseResponse(const std::vector<uint8_t>& raw) {
    if (raw.size() < 4) return std::nullopt;
    if (raw[0] != 0x02) return std::nullopt;
    auto it = std::find(raw.begin()+1, raw.end(), static_cast<uint8_t>(';'));
    if (it == raw.end()) return std::nullopt;
    size_t semipos = std::distance(raw.begin(), it);
    uint16_t s = 0;
    for (size_t i = 1; i <= semipos; ++i) s += raw[i];
    int16_t neg = -static_cast<int16_t>(s);
    uint8_t expected = static_cast<uint8_t>(neg & 0xFF);
    expected &= 0x7F;
    expected |= 0x40;
    if (semipos + 1 >= raw.size()) return std::nullopt;
    uint8_t rec = raw[semipos + 1];
    if (rec != expected) return std::nullopt;
    std::string payload(reinterpret_cast<const char*>(&raw[1]), semipos);
    auto p = payload.find_first_not_of(' ');
    if (p == std::string::npos) return std::string{};
    payload = payload.substr(p);
    auto pos = payload.rfind(' ');
    if (pos != std::string::npos) {
        std::string tail = payload.substr(pos+1);
        if (!tail.empty()) return tail;
    }
    return payload;
}
