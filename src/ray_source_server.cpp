// ray_source_server.cpp
#include "ray_caf_common.h"
#include "ray_controller_ex.h"
#include "command_builder.h"
#include "ray_command.h"
#include "mock_serial_ext.h"
#include "xray_simulator.h"
#include <caf/all.hpp>
#include <caf/actor_cast.hpp>
#include <caf/io/all.hpp>
#include <caf/init_global_meta_objects.hpp>
#include <spdlog/spdlog.h>
#include <iostream>
#include <fstream>
#include <unordered_map>
#include <memory>
#include <mutex>
#include <thread>
#include <nlohmann/json.hpp> // optional; if not available use simple parser

using namespace caf;

// helper to load device map from json file (requires nlohmann/json)
static std::unordered_map<std::string,std::string> load_device_map(const std::string& path) {
    std::unordered_map<std::string,std::string> m;
    try {
        std::ifstream ifs(path);
        if (!ifs) return m;
        nlohmann::json j; ifs >> j;
        for (auto it = j.begin(); it != j.end(); ++it) {
            m[it.key()] = it.value().get<std::string>();
        }
    } catch(...) {}
    return m;
}

// device entry
struct DeviceEntry {
    std::string deviceId;
    std::unique_ptr<ISerial> serial; // owns serial adapter
    std::unique_ptr<RaySourceControllerEx> controller;
    std::mutex subsMutex;
    std::vector<caf::actor> subscribers; // list of client actors
};

RayServerActor::behavior_type make_server_behavior(
    RayServerActor::pointer self,
    std::shared_ptr<std::unordered_map<std::string,std::shared_ptr<DeviceEntry>>> devicesPtr) {
    auto& devices = *devicesPtr;

    auto find_device = [&](const std::string& id)->std::shared_ptr<DeviceEntry> {
        auto it = devices.find(id);
        if (it == devices.end()) return nullptr;
        return it->second;
    };

    // monitor cleanup lambda
    auto remove_subscriber = [&](std::shared_ptr<DeviceEntry> entry, actor_addr sub) {
        std::lock_guard<std::mutex> lk(entry->subsMutex);
        entry->subscribers.erase(std::remove_if(entry->subscribers.begin(), entry->subscribers.end(),
            [&](const caf::actor& a){ return a.address() == sub; }), entry->subscribers.end());
    };

    // Register monitor handler via down messages by capturing self
    // Note: we'll also use an actor_monitoring routine in subscribe/unsubscribe

    return {
        [=](SetVoltage cmd) -> result<bool> {
            spdlog::info("Server received SetVoltage: device={}, kV={}", cmd.deviceId, cmd.kv);
            auto entry = find_device(cmd.deviceId);
            if (!entry || !entry->controller) return make_error(sec::invalid_argument, "device not found");
            auto rp = self->make_response_promise<bool>();
            std::thread([c = entry->controller.get(), kv = cmd.kv, rp]() mutable {
                try { c->setVoltageKV(kv); rp.deliver(true); } catch(...) { rp.deliver(false); }
            }).detach();
            return rp;
        },
        [=](SetCurrent cmd) -> result<bool> {
            spdlog::info("Server received SetCurrent: device={}, mA={}", cmd.deviceId, cmd.ma);
            auto entry = find_device(cmd.deviceId);
            if (!entry || !entry->controller) return make_error(sec::invalid_argument, "device not found");
            auto rp = self->make_response_promise<bool>();
            std::thread([c = entry->controller.get(), ma = cmd.ma, rp]() mutable {
                try { c->setCurrent_mA(ma); rp.deliver(true); } catch(...) { rp.deliver(false); }
            }).detach();
            return rp;
        },
        [=](SetEnable cmd) -> result<bool> {
            spdlog::info("Server received SetEnable: device={}, on={}", cmd.deviceId, cmd.on);
            auto entry = find_device(cmd.deviceId);
            if (!entry || !entry->controller) return make_error(sec::invalid_argument, "device not found");
            auto rp = self->make_response_promise<bool>();
            std::thread([c = entry->controller.get(), on = cmd.on, rp]() mutable {
                try { bool r = c->setEnable(on); rp.deliver(r); } catch(...) { rp.deliver(false); }
            }).detach();
            return rp;
        },
        [=](ClearFault cmd) -> result<bool> {
            spdlog::info("Server received ClearFault: device={}", cmd.deviceId);
            auto entry = find_device(cmd.deviceId);
            if (!entry || !entry->controller) return make_error(sec::invalid_argument, "device not found");
            auto rp = self->make_response_promise<bool>();
            std::thread([c = entry->controller.get(), rp]() mutable {
                try { c->clearFault(); rp.deliver(true); } catch(...) { rp.deliver(false); }
            }).detach();
            return rp;
        },
        [=](QueryStatus cmd) -> result<StatusInfo> {
            spdlog::info("Server received QueryStatus: device={}", cmd.deviceId);
            auto entry = find_device(cmd.deviceId);
            if (!entry || !entry->controller) return make_error(sec::invalid_argument, "device not found");
            auto rp = self->make_response_promise<StatusInfo>();
            std::thread([c = entry->controller.get(), rp]() mutable {
                try { StatusInfo s = c->queryStatusNow(); rp.deliver(s); } catch(...) { rp.deliver(make_error(sec::runtime_error, "query failed")); }
            }).detach();
            return rp;
        },
        [=](Subscribe sub) -> result<bool> {
            spdlog::info("Server received Subscribe: device={}", sub.deviceId);
            auto entry = find_device(sub.deviceId);
            if (!entry) return make_error(sec::invalid_argument, "device not found");
            
            // Use the client actor provided in the Subscribe message
            if (!sub.clientActor) return false;
            
            self->monitor(sub.clientActor);
            {
                std::lock_guard<std::mutex> lk(entry->subsMutex);
                entry->subscribers.push_back(sub.clientActor);
            }
            
            // Send initial status
            if (entry->controller) {
                try {
                    StatusInfo status = entry->controller->queryStatusNow();
                    anon_send(sub.clientActor, StatusUpdate{sub.deviceId, status});
                } catch (...) {}
            }
            
            return true;
        },
        [=](Unsubscribe un) -> result<bool> {
            spdlog::info("Server received Unsubscribe: device={}", un.deviceId);
            auto entry = find_device(un.deviceId);
            if (!entry) return make_error(sec::invalid_argument, "device not found");
            
            {
                std::lock_guard<std::mutex> lk(entry->subsMutex);
                auto& subs = entry->subscribers;
                subs.erase(std::remove_if(subs.begin(), subs.end(),
                    [&](const caf::actor& a){ return a.address() == un.clientActor.address(); }), subs.end());
            }
            return true;
        },
        [=](QueryDeviceList) -> result<DeviceListResult> {
            spdlog::info("Server received QueryDeviceList");
            DeviceListResult result;
            for (auto& kv : devices) {
                result.devices.push_back(kv.first);
            }
            spdlog::info("Returning {} devices", result.devices.size());
            return result;
        },
        // handling down messages to cleanup subscribers
        [=](const down_msg& dm) {
            // remove actor from all subscriber lists
            for (auto &kv : devices) {
                auto entry = kv.second;
                std::lock_guard<std::mutex> lk(entry->subsMutex);
                entry->subscribers.erase(std::remove_if(entry->subscribers.begin(), entry->subscribers.end(),
                    [&](const caf::actor& a){ return a.address() == dm.source; }), entry->subscribers.end());
            }
        }
    };
}

int main(int argc, char** argv) {
    caf::init_global_meta_objects<caf::id_block::ray_types>();
    caf::core::init_global_meta_objects();
    caf::io::middleman::init_global_meta_objects();

    // Initialize spdlog
    spdlog::set_level(spdlog::level::debug);
    spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [thread %t] %v");
    spdlog::info("Ray Source Server starting...");

    actor_system_config cfg;
    cfg.load<caf::io::middleman>();
    actor_system system{cfg};

    // parse simple args: --port N --config path
    uint16_t port = 5555;
    std::string configPath = "config/example_devices.json";
    for (int i=1;i<argc;i++){
        std::string s = argv[i];
        if (s=="--port" && i+1<argc) { port = static_cast<uint16_t>(std::stoi(argv[++i])); }
        else if (s=="--config" && i+1<argc) { configPath = argv[++i]; }
    }

    spdlog::info("Configuration: port={}, config={}", port, configPath);

    auto deviceMap = load_device_map(configPath);

    // create devices structures
    auto devicesPtr = std::make_shared<std::unordered_map<std::string,std::shared_ptr<DeviceEntry>>>();
    for (auto &kv : deviceMap) {
        auto entry = std::make_shared<DeviceEntry>();
        entry->deviceId = kv.first;
        
        // Check if device type is "mock" or "simulator"
        bool use_simulator = (kv.second == "mock" || kv.second == "simulator");
        
        if (use_simulator) {
            // Use XraySimulator for mock devices
            spdlog::info("Device {}: using XraySimulator", kv.first);
            entry->serial = std::make_unique<XraySimulator>();
        } else {
#ifndef SERIAL_CPP_AVAILABLE
            // demo mode: use MockSerialExt and preload some responses using DefaultSpellmanBuilder
            auto mock = std::make_unique<MockSerialExt>();
            DefaultSpellmanBuilder builder;
            auto makeFrame = [&](const std::string& body){ return builder.buildRequest(body); };
            mock->pushResponse(makeFrame("ENBL 1;"));
            mock->pushResponse(makeFrame("VMON 1200;"));
            mock->pushResponse(makeFrame("IMON 1500;"));
            mock->pushResponse(makeFrame("TMON 250;"));
            mock->pushResponse(makeFrame("STAT 1;"));
            mock->pushResponse(makeFrame("FLT 0;"));
            entry->serial = std::move(mock);
#else
            // create real adapter here if available
            entry->serial.reset(new SerialCppAdapter(kv.second, 9600));
#endif
        }
        
        // create controller if serial exists
        if (entry->serial) {
            // controller needs builder and commandset
            auto builder = new DefaultSpellmanBuilder();
            auto cmds = new SpellmanCommandSet();
            // create reconnect fn to call adapter->reopen() if available
#ifdef SERIAL_CPP_AVAILABLE
            ReconnectFn rf = [s = entry->serial.get()](){
                // dynamic_cast to SerialCppAdapter if possible
                auto p = dynamic_cast<SerialCppAdapter*>(s);
                if (p) return p->reopen();
                return false;
            };
#else
            ReconnectFn rf = [s = entry->serial.get()](){
                // for mock, just return true
                return true;
            };
#endif
            entry->controller.reset(new RaySourceControllerEx(*entry->serial, *builder, *cmds, RaySourceControllerEx::Config(), rf));
            // register callbacks to broadcast to any subscribers
            entry->controller->registerStatusCallback([devicesPtr, id = entry->deviceId](const StatusInfo& st){
                auto devices = *devicesPtr;
                auto it = devices.find(id);
                if (it==devices.end()) return;
                auto e = it->second;
                std::lock_guard<std::mutex> lk(e->subsMutex);
                spdlog::debug("Broadcasting StatusUpdate for device={}, kV={}, mA={}, xrayOn={}", 
                             id, st.kV, st.mA, st.xrayOn);
                for (auto &sub : e->subscribers) {
                    if (sub) {
                        caf::anon_send(sub, StatusUpdate{id, st});
                    }
                }
            });
            entry->controller->registerErrorCallback([devicesPtr, id = entry->deviceId](const ErrorEvent& ev){
                auto devices = *devicesPtr;
                auto it = devices.find(id);
                if (it==devices.end()) return;
                auto e = it->second;
                std::lock_guard<std::mutex> lk(e->subsMutex);
                spdlog::warn("Broadcasting ErrorReport for device={}, severity={}, msg={}", 
                            id, ev.severity, ev.message);
                ErrorEvent evt{ev.severity, ev.message};
                for (auto &sub : e->subscribers) {
                    if (sub) {
                        caf::anon_send(sub, ErrorReport{id, evt});
                    }
                }
            });
            // start controller
            entry->controller->start();
            entry->controller->startPolling(1000);
        }
        (*devicesPtr)[kv.first] = entry;
    }

    // spawn server actor
    auto typed_server = system.spawn(make_server_behavior, devicesPtr);
    caf::actor server = caf::actor_cast<caf::actor>(typed_server);
    // publish
    auto mm = io::publish(server, port);
    if (!mm) {
        std::cerr << "Failed to publish server on port " << port << ": " << to_string(mm.error()) << "\n";
        return 1;
    }
    std::cout << "RaySourceServer published on port " << port << "\n";
    // keep running
    std::promise<void> p; p.get_future().wait();
    return 0;
}
