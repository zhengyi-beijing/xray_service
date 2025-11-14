// ray_controller_ex.cpp
#include "ray_controller_ex.h"
#include <queue>
#include <condition_variable>
#include <chrono>
#include <stdexcept>
#include <vector>
#include <cstring>
#include <iostream>

using namespace std::chrono_literals;

struct RaySourceControllerEx::Impl {
    ISerial& serial;
    ICommandBuilder& builder;
    IRaySourceCommands& cmds;
    Config cfg;
    ReconnectFn reconnectFn;

    std::atomic<bool> running{false};
    std::thread ioThread;

    std::mutex queueMutex;
    std::condition_variable queueCv;
    struct Task {
        std::string body;
        bool expectFullStatus = false;
        bool isInternal = false;
        std::promise<std::string> promise;
    };
    std::queue<Task> queue;

    std::mutex cbMutex;
    std::function<void(const StatusInfo&)> statusCb;
    std::function<void(const ErrorEvent&)> errorCb;
    LogCallback logCb;
    Dispatcher dispatcher;

    std::atomic<bool> pollEnabled{false};
    std::atomic<unsigned int> pollIntervalMs{1000};

    std::mutex statusMutex;
    StatusInfo cachedStatus;

    std::atomic<unsigned int> consecutiveIoErrors{0};
    std::atomic<bool> connected{true};

    Impl(ISerial& s, ICommandBuilder& b, IRaySourceCommands& c, const Config& cfg_, ReconnectFn rfn)
    : serial(s), builder(b), cmds(c), cfg(cfg_), reconnectFn(rfn) {
        pollIntervalMs.store(cfg.pollIntervalMs);
    }

    void log(const std::string& level, const std::string& msg) {
        if (logCb) logCb(level, msg);
    }

    void dispatch(std::function<void()> fn) {
        if (dispatcher) dispatcher(std::move(fn));
        else fn();
    }
};

static std::string doTransactLowLevel(ISerial& serial, ICommandBuilder& builder, const std::string& body, unsigned int timeoutMs) {
    auto req = builder.buildRequest(body);
    size_t n = serial.write(req.data(), req.size());
    if (n != req.size()) throw std::runtime_error("serial write incomplete");
    std::vector<uint8_t> buf;
    buf.reserve(256);
    auto start = std::chrono::steady_clock::now();
    while (true) {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        if (elapsed >= timeoutMs) throw std::runtime_error("timeout waiting for response");
        unsigned int remain = static_cast<unsigned int>(timeoutMs - elapsed);
        uint8_t tmp[128];
        size_t r = serial.read(tmp, sizeof(tmp), remain);
        if (r > 0) {
            buf.insert(buf.end(), tmp, tmp + r);
            if (!buf.empty() && buf.back() == 0x0A) break;
        } else {
            std::this_thread::sleep_for(1ms);
        }
    }
    auto opt = builder.parseResponse(buf);
    if (!opt) throw std::runtime_error("frame parse/CS failed");
    return *opt;
}

static StatusInfo doFullStatus(ISerial& serial, ICommandBuilder& builder, IRaySourceCommands& cmds, unsigned int timeoutMs) {
    std::vector<std::string> bodies = {
        cmds.cmdRequest("VMON"),
        cmds.cmdRequest("IMON"),
        cmds.cmdRequest("TMON"),
        cmds.cmdRequest("STAT"),
        cmds.cmdRequest("FLT")
    };
    std::vector<std::string> replies;
    for (const auto &b : bodies) {
        replies.push_back(doTransactLowLevel(serial, builder, b, timeoutMs));
    }
    StatusInfo s;
    if (replies.size() >= 1) {
        try { s.kV = std::stoi(replies[0]) / 10.0; } catch(...) {}
    }
    if (replies.size() >= 2) {
        try { s.mA = std::stoi(replies[1]) / 1000.0; } catch(...) {}
    }
    if (replies.size() >= 3) {
        try { s.tempC = std::stoi(replies[2]) / 10.0; } catch(...) {}
    }
    if (replies.size() >= 4) {
        try { s.xrayOn = (!replies[3].empty() && replies[3][0] == '1'); } catch(...) {}
    }
    if (replies.size() >= 5) {
        try { s.faultCode = std::stoi(replies[4]); } catch(...) { s.faultCode = 0; }
    }
    return s;
}

static void ioLoopImpl(RaySourceControllerEx::Impl* I) {
    using namespace std::chrono;
    I->log("INFO", "IO thread started");
    auto nextReconnectAttempt = steady_clock::now();
    while (I->running.load()) {
        RaySourceControllerEx::Impl::Task task;
        bool haveTask = false;
        {
            std::unique_lock<std::mutex> lk(I->queueMutex);
            if (I->queue.empty()) {
                if (I->pollEnabled.load()) {
                    unsigned int interval = I->pollIntervalMs.load();
                    I->queueCv.wait_for(lk, milliseconds(interval), [&]{ return !I->queue.empty() || !I->running.load(); });
                } else {
                    I->queueCv.wait(lk, [&]{ return !I->queue.empty() || !I->running.load(); });
                }
            }
            if (!I->running.load()) break;
            if (!I->queue.empty()) {
                task = std::move(I->queue.front());
                I->queue.pop();
                haveTask = true;
            } else if (I->pollEnabled.load()) {
                task.isInternal = true;
                task.expectFullStatus = true;
                haveTask = true;
            }
        }

        if (!haveTask) continue;

        if (!I->connected.load()) {
            I->log("WARN", "Device disconnected - skipping tasks until reconnect");
            if (I->cfg.autoReconnect && I->reconnectFn) {
                auto now = steady_clock::now();
                if (now >= nextReconnectAttempt) {
                    I->log("INFO", "Attempting reconnect...");
                    bool ok = false;
                    try {
                        ok = I->reconnectFn();
                    } catch (const std::exception& ex) {
                        ok = false;
                        I->log("ERROR", std::string("reconnectFn threw: ") + ex.what());
                    }
                    if (ok) {
                        I->consecutiveIoErrors.store(0);
                        I->connected.store(true);
                        I->dispatch([I](){
                            if (I->errorCb) I->errorCb({0, "Reconnected"});
                        });
                        I->log("INFO", "Reconnect successful");
                    } else {
                        I->log("WARN", "Reconnect failed");
                        nextReconnectAttempt = now + milliseconds(I->cfg.reconnectIntervalMs);
                    }
                } else {
                    std::this_thread::sleep_for(50ms);
                }
            } else {
                if (!task.isInternal && !task.body.empty()) {
                    try { task.promise.set_exception(std::make_exception_ptr(std::runtime_error("device disconnected"))); } catch(...) {}
                }
                std::this_thread::sleep_for(50ms);
            }
            continue;
        }

        try {
            if (task.expectFullStatus) {
                StatusInfo s = doFullStatus(I->serial, I->builder, I->cmds, I->cfg.cmdTimeoutMs);
                I->consecutiveIoErrors.store(0);
                bool changed = false;
                {
                    std::lock_guard<std::mutex> lk(I->statusMutex);
                    if (!(s.kV == I->cachedStatus.kV && s.mA == I->cachedStatus.mA &&
                          s.tempC == I->cachedStatus.tempC && s.xrayOn == I->cachedStatus.xrayOn &&
                          s.faultCode == I->cachedStatus.faultCode)) {
                        I->cachedStatus = s;
                        changed = true;
                    }
                }
                if (changed) {
                    auto cb = I->statusCb;
                    if (cb) {
                        I->dispatch([I, cb, s](){
                            try { cb(s); } catch(...) { }
                        });
                    }
                }
            } else {
                std::string reply = doTransactLowLevel(I->serial, I->builder, task.body, I->cfg.cmdTimeoutMs);
                I->consecutiveIoErrors.store(0);
                if (!task.isInternal) {
                    try { task.promise.set_value(reply); } catch(...) {}
                }
            }
        } catch (const std::exception& ex) {
            unsigned int err = I->consecutiveIoErrors.fetch_add(1) + 1;
            std::string msg = std::string("I/O error: ") + ex.what();
            I->log("ERROR", msg);
            if (I->errorCb) {
                ErrorEvent ev{1, msg};
                I->dispatch([I, ev](){ try { if (I->errorCb) I->errorCb(ev); } catch(...) {} });
            }
            if (!task.isInternal && !task.body.empty()) {
                try { task.promise.set_exception(std::make_exception_ptr(std::runtime_error(ex.what()))); } catch(...) {}
            }
            if (err >= I->cfg.consecutiveErrorThreshold) {
                I->connected.store(false);
                I->log("FATAL", "Device marked DISCONNECTED due to consecutive IO failures");
                if (I->errorCb) {
                    ErrorEvent ev{2, "Device disconnected due to repeated IO errors"};
                    I->dispatch([I, ev](){ try { if (I->errorCb) I->errorCb(ev); } catch(...) {} });
                }
            }
            std::this_thread::sleep_for(50ms);
        }
    } // while
    I->log("INFO", "IO thread exiting");
}

RaySourceControllerEx::RaySourceControllerEx(ISerial& serial, ICommandBuilder& builder, IRaySourceCommands& cmds, const Config& cfg, ReconnectFn reconnectFn)
: impl_(new Impl(serial, builder, cmds, cfg, reconnectFn)) {}

RaySourceControllerEx::~RaySourceControllerEx() {
    stop();
    delete impl_;
}

void RaySourceControllerEx::start() {
    bool expected = false;
    if (!impl_->running.compare_exchange_strong(expected, true)) return;
    impl_->ioThread = std::thread(ioLoopImpl, impl_);
}

void RaySourceControllerEx::stop() {
    bool expected = true;
    if (!impl_->running.compare_exchange_strong(expected, false)) return;
    {
        std::lock_guard<std::mutex> lk(impl_->queueMutex);
    }
    impl_->queueCv.notify_one();
    if (impl_->ioThread.joinable()) impl_->ioThread.join();
}

void RaySourceControllerEx::registerStatusCallback(std::function<void(const StatusInfo&)> cb) {
    std::lock_guard<std::mutex> lk(impl_->cbMutex);
    impl_->statusCb = std::move(cb);
}
void RaySourceControllerEx::registerErrorCallback(std::function<void(const ErrorEvent&)> cb) {
    std::lock_guard<std::mutex> lk(impl_->cbMutex);
    impl_->errorCb = std::move(cb);
}
void RaySourceControllerEx::registerLogCallback(LogCallback cb) {
    std::lock_guard<std::mutex> lk(impl_->cbMutex);
    impl_->logCb = std::move(cb);
}
void RaySourceControllerEx::registerDispatcher(Dispatcher d) {
    std::lock_guard<std::mutex> lk(impl_->cbMutex);
    impl_->dispatcher = std::move(d);
}

void RaySourceControllerEx::startPolling(unsigned int interval_ms) {
    if (interval_ms < 50) interval_ms = 50;
    impl_->pollIntervalMs.store(interval_ms);
    impl_->pollEnabled.store(true);
    impl_->queueCv.notify_one();
}
void RaySourceControllerEx::stopPolling() { impl_->pollEnabled.store(false); }

bool RaySourceControllerEx::isConnected() const { return impl_->connected.load(); }

StatusInfo RaySourceControllerEx::getStatus() {
    std::lock_guard<std::mutex> lk(impl_->statusMutex);
    return impl_->cachedStatus;
}

static std::string pushTaskAndWait(RaySourceControllerEx::Impl* I, const std::string& body) {
    if (!I->running.load()) throw std::runtime_error("controller not running");
    RaySourceControllerEx::Impl::Task t;
    t.body = body;
    t.isInternal = false;
    t.expectFullStatus = false;
    auto fut = t.promise.get_future();
    {
        std::lock_guard<std::mutex> lk(I->queueMutex);
        I->queue.push(std::move(t));
    }
    I->queueCv.notify_one();
    return fut.get();
}

void RaySourceControllerEx::setVoltageKV(double kv) {
    if (kv < 0) kv = 0;
    if (kv > impl_->cfg.maxKV) kv = impl_->cfg.maxKV;
    int arg = static_cast<int>(kv * 10.0 + 0.5);
    std::string body = impl_->cmds.cmdSetVoltage(std::to_string(arg));
    std::string resp = pushTaskAndWait(impl_, body);
    (void)resp;
}

void RaySourceControllerEx::setCurrent_mA(double ma) {
    if (ma < 0) ma = 0;
    if (ma > impl_->cfg.maxMA) ma = impl_->cfg.maxMA;
    int micro = static_cast<int>(ma * 1000.0 + 0.5);
    std::string body = impl_->cmds.cmdSetCurrent(std::to_string(micro));
    std::string resp = pushTaskAndWait(impl_, body);
    (void)resp;
}

bool RaySourceControllerEx::setEnable(bool on) {
    std::string body = impl_->cmds.cmdEnable(on);
    std::string resp = pushTaskAndWait(impl_, body);
    if (!resp.empty() && resp[0] == '1') return true;
    return false;
}

void RaySourceControllerEx::clearFault() {
    std::string body = impl_->cmds.cmdClearFault();
    std::string resp = pushTaskAndWait(impl_, body);
    (void)resp;
}

StatusInfo RaySourceControllerEx::queryStatusNow() {
    if (!impl_->running.load()) throw std::runtime_error("controller not running");
    std::vector<std::string> bodies = {
        impl_->cmds.cmdRequest("VMON"),
        impl_->cmds.cmdRequest("IMON"),
        impl_->cmds.cmdRequest("TMON"),
        impl_->cmds.cmdRequest("STAT"),
        impl_->cmds.cmdRequest("FLT")
    };
    std::vector<std::string> replies;
    for (const auto& b : bodies) {
        replies.push_back(pushTaskAndWait(impl_, b));
    }
    StatusInfo s;
    try { s.kV = std::stoi(replies[0]) / 10.0; } catch(...) {}
    try { s.mA = std::stoi(replies[1]) / 1000.0; } catch(...) {}
    try { s.tempC = std::stoi(replies[2]) / 10.0; } catch(...) {}
    try { s.xrayOn = (!replies[3].empty() && replies[3][0] == '1'); } catch(...) {}
    try { s.faultCode = std::stoi(replies[4]); } catch(...) {}
    {
        std::lock_guard<std::mutex> lk(impl_->statusMutex);
        impl_->cachedStatus = s;
    }
    return s;
}
