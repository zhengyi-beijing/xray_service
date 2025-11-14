#include "command_builder.h"
#include "ray_command.h"
#include "mock_serial_ext.h"
#include "ray_controller_ex.h"
#include <iostream>
#include <thread>

int main() {
    MockSerialExt mock;
    DefaultSpellmanBuilder builder;
    SpellmanCommandSet cmds;

    // enqueue demo responses
    mock.pushResponse(builder.buildRequest("ENBL 1;"));
    mock.pushResponse(builder.buildRequest("VMON 1200;"));
    mock.pushResponse(builder.buildRequest("IMON 1500;"));
    mock.pushResponse(builder.buildRequest("TMON 250;"));
    mock.pushResponse(builder.buildRequest("STAT 1;"));
    mock.pushResponse(builder.buildRequest("FLT 0;"));

    RaySourceControllerEx::Config cfg;
    cfg.cmdTimeoutMs = 400;
    cfg.pollIntervalMs = 500;
    cfg.consecutiveErrorThreshold = 3;
    cfg.autoReconnect = false;

    RaySourceControllerEx ctrl(mock, builder, cmds, cfg, [](){ return true; });

    ctrl.registerLogCallback([](const std::string& level, const std::string& msg){
        std::cout << "[" << level << "] " << msg << std::endl;
    });
    ctrl.registerStatusCallback([](const StatusInfo& s){
        std::cout << "[StatusCB] kV=" << s.kV << " mA=" << s.mA << " temp=" << s.tempC << "\n";
    });
    ctrl.registerErrorCallback([](const ErrorEvent& ev){
        std::cout << "[ErrorCB] severity=" << static_cast<int>(ev.severity) << " msg=" << ev.message << "\n";
    });

    ctrl.start();
    ctrl.startPolling(500);

    bool ok = ctrl.setEnable(true);
    std::cout << "setEnable returned: " << ok << std::endl;

    auto s = ctrl.queryStatusNow();
    std::cout << "sync query kV=" << s.kV << "\n";

    std::this_thread::sleep_for(std::chrono::seconds(2));
    ctrl.stopPolling();
    ctrl.stop();
    return 0;
}
