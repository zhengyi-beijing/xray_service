#pragma once
#include "iserial.h"
#include "command_builder.h"
#include "ray_command.h"
#include "ray_caf_common.h"

#include <functional>
#include <thread>
#include <atomic>
#include <future>
#include <string>
#include <mutex>

using LogCallback = std::function<void(const std::string& level, const std::string& msg)>;
using Dispatcher = std::function<void(std::function<void()>)>;
using ReconnectFn = std::function<bool()>;

class RaySourceControllerEx {
public:
    struct Config {
        unsigned int cmdTimeoutMs = 500;
        unsigned int pollIntervalMs = 1000;
        unsigned int consecutiveErrorThreshold = 5;
        bool autoReconnect = true;
        unsigned int reconnectIntervalMs = 2000;
        double maxKV = 178.0;
        double maxMA = 8.5;
    };

    RaySourceControllerEx(ISerial& serial,
                         ICommandBuilder& builder,
                         IRaySourceCommands& cmds,
                         const Config& cfg = Config(),
                         ReconnectFn reconnectFn = nullptr);

    ~RaySourceControllerEx();

    void start();
    void stop();

    void setVoltageKV(double kv);
    void setCurrent_mA(double ma);
    bool setEnable(bool on);
    void clearFault();
    StatusInfo queryStatusNow(); // synchronous full multi-field

    StatusInfo getStatus();

    void registerStatusCallback(std::function<void(const StatusInfo&)> cb);
    void registerErrorCallback(std::function<void(const ErrorEvent&)> cb);
    void registerLogCallback(LogCallback cb);
    void registerDispatcher(Dispatcher d);

    void startPolling(unsigned int interval_ms);
    void stopPolling();

    bool isConnected() const;

    struct Impl;
private:
    Impl* impl_;
};
