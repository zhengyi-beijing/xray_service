#pragma once
#include <caf/all.hpp>
#include <string>

struct StatusInfo {
  double kV = 0.0;
  double mA = 0.0;
  double tempC = 0.0;
  bool xrayOn = false;
  int faultCode = 0;
};

struct ErrorEvent {
  int severity = 1;
  std::string message;
};

struct SetVoltage { double kv; std::string deviceId; };
struct SetCurrent { double ma; std::string deviceId; };
struct SetEnable { bool on; std::string deviceId; };
struct ClearFault { std::string deviceId; };
struct QueryStatus { std::string deviceId; };
struct Subscribe { std::string deviceId; caf::actor clientActor; };
struct Unsubscribe { std::string deviceId; caf::actor clientActor; };
struct QueryDeviceList { };  // Query list of available devices

struct StatusUpdate { std::string deviceId; StatusInfo info; };
struct ErrorReport { std::string deviceId; ErrorEvent ev; };
struct DeviceListUpdate { std::vector<std::string> deviceIds; };  // List of device IDs
struct DeviceListResult { std::vector<std::string> devices; };  // Result wrapper

template <class Inspector>
bool inspect(Inspector& f, DeviceListResult& x) {
  return f.object(x).fields(f.field("devices", x.devices));
}

template <class Inspector>
bool inspect(Inspector& f, StatusInfo& x) {
  return f.object(x).fields(
    f.field("kV", x.kV),
    f.field("mA", x.mA),
    f.field("tempC", x.tempC),
    f.field("xrayOn", x.xrayOn),
    f.field("faultCode", x.faultCode)
  );
}
template <class Inspector>
bool inspect(Inspector& f, ErrorEvent& x) {
  return f.object(x).fields(
    f.field("severity", x.severity),
    f.field("message", x.message)
  );
}
template <class Inspector>
bool inspect(Inspector& f, SetVoltage& x) {
  return f.object(x).fields(f.field("kv", x.kv), f.field("deviceId", x.deviceId));
}
template <class Inspector>
bool inspect(Inspector& f, SetCurrent& x) {
  return f.object(x).fields(f.field("ma", x.ma), f.field("deviceId", x.deviceId));
}
template <class Inspector>
bool inspect(Inspector& f, SetEnable& x) {
  return f.object(x).fields(f.field("on", x.on), f.field("deviceId", x.deviceId));
}
template <class Inspector>
bool inspect(Inspector& f, ClearFault& x) {
  return f.object(x).fields(f.field("deviceId", x.deviceId));
}
template <class Inspector>
bool inspect(Inspector& f, QueryStatus& x) {
  return f.object(x).fields(f.field("deviceId", x.deviceId));
}
template <class Inspector>
bool inspect(Inspector& f, Subscribe& x) {
  return f.object(x).fields(f.field("deviceId", x.deviceId), f.field("clientActor", x.clientActor));
}
template <class Inspector>
bool inspect(Inspector& f, Unsubscribe& x) {
  return f.object(x).fields(f.field("deviceId", x.deviceId), f.field("clientActor", x.clientActor));
}
template <class Inspector>
bool inspect(Inspector& f, StatusUpdate& x) {
  return f.object(x).fields(f.field("deviceId", x.deviceId), f.field("info", x.info));
}
template <class Inspector>
bool inspect(Inspector& f, ErrorReport& x) {
  return f.object(x).fields(f.field("deviceId", x.deviceId), f.field("ev", x.ev));
}
template <class Inspector>
bool inspect(Inspector& f, QueryDeviceList& x) {
  return f.object(x).fields();
}
template <class Inspector>
bool inspect(Inspector& f, DeviceListUpdate& x) {
  return f.object(x).fields(f.field("deviceIds", x.deviceIds));
}

using RayServerActor = caf::typed_actor<
  caf::result<bool>(SetVoltage),
  caf::result<bool>(SetCurrent),
  caf::result<bool>(SetEnable),
  caf::result<bool>(ClearFault),
  caf::result<StatusInfo>(QueryStatus),
  caf::result<bool>(Subscribe),
  caf::result<bool>(Unsubscribe),
  caf::result<DeviceListResult>(QueryDeviceList)
>;

using RayClientActor = caf::typed_actor<
  caf::result<void>(StatusUpdate),
  caf::result<void>(ErrorReport)
>;

// CAF type ID declarations for custom types
CAF_BEGIN_TYPE_ID_BLOCK(ray_types, caf::first_custom_type_id)
  CAF_ADD_TYPE_ID(ray_types, (StatusInfo))
  CAF_ADD_TYPE_ID(ray_types, (ErrorEvent))
  CAF_ADD_TYPE_ID(ray_types, (SetVoltage))
  CAF_ADD_TYPE_ID(ray_types, (SetCurrent))
  CAF_ADD_TYPE_ID(ray_types, (SetEnable))
  CAF_ADD_TYPE_ID(ray_types, (ClearFault))
  CAF_ADD_TYPE_ID(ray_types, (QueryStatus))
  CAF_ADD_TYPE_ID(ray_types, (Subscribe))
  CAF_ADD_TYPE_ID(ray_types, (Unsubscribe))
  CAF_ADD_TYPE_ID(ray_types, (QueryDeviceList))
  CAF_ADD_TYPE_ID(ray_types, (StatusUpdate))
  CAF_ADD_TYPE_ID(ray_types, (ErrorReport))
  CAF_ADD_TYPE_ID(ray_types, (DeviceListUpdate))
  CAF_ADD_TYPE_ID(ray_types, (DeviceListResult))
CAF_END_TYPE_ID_BLOCK(ray_types)
