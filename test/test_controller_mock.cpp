#include "mock_serial_ext.h"
#include "command_builder.h"
#include "ray_command.h"
#include "ray_controller_ex.h"
#include <iostream>
#include <cassert>

int main() {
    MockSerialExt mock;
    DefaultSpellmanBuilder builder;
    SpellmanCommandSet cmds;

    mock.pushResponse(builder.buildRequest("VREF 1200;"));
    mock.pushResponse(builder.buildRequest("VMON 1200;"));
    mock.pushResponse(builder.buildRequest("IMON 1500;"));
    mock.pushResponse(builder.buildRequest("TMON 250;"));
    mock.pushResponse(builder.buildRequest("STAT 1;"));
    mock.pushResponse(builder.buildRequest("FLT 0;"));

    RaySourceControllerEx::Config cfg;
    RaySourceControllerEx ctrl(mock, builder, cmds, cfg, [](){ return true; });

    ctrl.start();
    ctrl.startPolling(200);

    ctrl.setVoltageKV(120.0);
    auto s = ctrl.queryStatusNow();

    std::cout << "kV=" << s.kV << " mA=" << s.mA << "\n";
    assert(s.kV > 0);
    ctrl.stop();
    return 0;
}
