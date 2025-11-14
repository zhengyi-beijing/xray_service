#include "ray_caf_common.h"
#include <caf/all.hpp>
#include <caf/io/all.hpp>
#include <caf/init_global_meta_objects.hpp>
#include <spdlog/spdlog.h>
#include <iostream>
#include <string>

using namespace caf;

// Define behavior for client actor
RayClientActor::behavior_type make_client_behavior() {
  return {
    [](const StatusUpdate& su) {
      spdlog::info("Client received StatusUpdate: device={}, kV={}, mA={}, tempC={}, xrayOn={}", 
                   su.deviceId, su.info.kV, su.info.mA, su.info.tempC, su.info.xrayOn);
      std::cout << "[CLIENT] StatusUpdate device=" << su.deviceId
                << " kV=" << su.info.kV << " mA=" << su.info.mA
                << " tempC=" << su.info.tempC << " xrayOn=" << su.info.xrayOn << "\n";
    },
    [](const ErrorReport& er) {
      spdlog::warn("Client received ErrorReport: device={}, severity={}, msg={}", 
                   er.deviceId, er.ev.severity, er.ev.message);
      std::cout << "[CLIENT] ErrorReport device=" << er.deviceId
                << " severity=" << er.ev.severity << " msg=" << er.ev.message << "\n";
    }
  };
}

int main(int argc, char** argv) {
  caf::init_global_meta_objects<caf::id_block::ray_types>();
  caf::core::init_global_meta_objects();
  caf::io::middleman::init_global_meta_objects();

  // Initialize spdlog
  spdlog::set_level(spdlog::level::debug);
  spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] %v");
  spdlog::info("Ray Client starting...");

  actor_system_config cfg;
  cfg.load<caf::io::middleman>();
  actor_system system{cfg};

  std::string host = "127.0.0.1";
  uint16_t port = 5555;
  std::string deviceId = "dev0";

  for (int i=1;i<argc;i++){
    std::string s = argv[i];
    if (s=="--host" && i+1<argc) host = argv[++i];
    else if (s=="--port" && i+1<argc) port = static_cast<uint16_t>(std::stoi(argv[++i]));
    else if (s=="--device" && i+1<argc) deviceId = argv[++i];
  }

  auto maybe_remote = io::remote_actor(system, host, port);
  if (!maybe_remote) {
    std::cerr << "Failed to connect to server: " << to_string(maybe_remote.error()) << "\n";
    return 1;
  }
  actor server = *maybe_remote;
  std::cout << "Connected to server actor.\n";
  spdlog::info("Connected to server at {}:{}", host, port);

  // spawn local client actor
  auto client = system.spawn(make_client_behavior);

  // subscribe using scoped actor and setting sender to client:
  scoped_actor self{system};
  // trick: send subscribe from client actor by using request from that actor - easiest by using forwarded message pattern:
  // Here we simply call subscribe via server with the current actor (self) as sender; server will use current_sender() to store it.
  // To ensure server sees client as sender, we use anon_send and then monitor; simpler approach:
  spdlog::info("Sending Subscribe request for device={}", deviceId);
  self->request(server, std::chrono::seconds(3), Subscribe{deviceId}).receive(
    [&](bool ok) { 
      std::cout << "Subscribe returned: " << ok << "\n"; 
      spdlog::info("Subscribe response: {}", ok);
    },
    [&](error& err) { 
      std::cerr << "Subscribe error: " << to_string(err) << "\n"; 
      spdlog::error("Subscribe error: {}", to_string(err));
    }
  );

  // Example: setVoltage
  {
    SetVoltage cmd; cmd.kv = 120.0; cmd.deviceId = deviceId;
    spdlog::info("Sending SetVoltage request: kV={}", cmd.kv);
    self->request(server, std::chrono::seconds(5), cmd).receive(
      [&](bool r) { 
        std::cout << "SetVoltage reply: " << r << "\n"; 
        spdlog::info("SetVoltage response: {}", r);
      },
      [&](error& err) { 
        std::cerr << "SetVoltage error: " << to_string(err) << "\n"; 
        spdlog::error("SetVoltage error: {}", to_string(err));
      }
    );
  }

  std::cout << "Client running; press Enter to quit\n";
  std::string line; std::getline(std::cin, line);

  // unsubscribe
  self->request(server, std::chrono::seconds(3), Unsubscribe{deviceId}).receive(
    [&](bool ok) { std::cout << "Unsubscribe returned: " << ok << "\n"; },
    [&](error& err) { std::cerr << "Unsubscribe error: " << to_string(err) << "\n"; }
  );

  return 0;
}
