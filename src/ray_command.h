#pragma once
#include <string>

struct IRaySourceCommands {
    virtual ~IRaySourceCommands() = default;
    virtual std::string cmdSetVoltage(const std::string& arg) = 0;
    virtual std::string cmdSetCurrent(const std::string& arg) = 0;
    virtual std::string cmdEnable(bool on) = 0;
    virtual std::string cmdRequest(const std::string& name) = 0;
    virtual std::string cmdClearFault() = 0;
    virtual std::string cmdWatchdogTick() = 0;
    virtual std::string cmdWatchdogEnable(bool en) = 0;
};

struct SpellmanCommandSet : public IRaySourceCommands {
    std::string cmdSetVoltage(const std::string& arg) override { return "VREF " + arg + ";"; }
    std::string cmdSetCurrent(const std::string& arg) override { return "IREF " + arg + ";"; }
    std::string cmdEnable(bool on) override { return std::string("ENBL ") + (on ? "1" : "0") + ";"; }
    std::string cmdRequest(const std::string& name) override { return name + ";"; }
    std::string cmdClearFault() override { return "CLR;"; }
    std::string cmdWatchdogTick() override { return "WDTT;"; }
    std::string cmdWatchdogEnable(bool en) override { return std::string("WDTE ") + (en ? "1" : "0") + ";"; }
};
