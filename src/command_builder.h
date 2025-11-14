#pragma once
#include <vector>
#include <string>
#include <optional>

struct ICommandBuilder {
    virtual ~ICommandBuilder() = default;
    virtual std::vector<uint8_t> buildRequest(const std::string& body) = 0;
    virtual std::optional<std::string> parseResponse(const std::vector<uint8_t>& raw) = 0;
};

struct DefaultSpellmanBuilder : public ICommandBuilder {
    std::vector<uint8_t> buildRequest(const std::string& body) override;
    std::optional<std::string> parseResponse(const std::vector<uint8_t>& raw) override;
};
