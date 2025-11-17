# X-Ray Source Control System

A Qt-based GUI application for controlling X-ray sources via CAF (C++ Actor Framework) client-server architecture.

## Features

- Real-time monitoring of X-ray source parameters (voltage, current, temperature)
- Remote control via network connection
- Device fault detection and reset
- Support for multiple device types (mock/simulator, serial)
- Tabbed interface with comprehensive control panels

## Architecture

- **Server** (`ray_server`): CAF-based server managing device connections
- **GUI Client** (`ray_client_gui`): Qt/QML-based graphical interface
- **Device Controllers**: Support for both simulated and real serial devices

## Building

### Prerequisites

- CMake 3.15+
- Qt 5.15+
- C++17 compiler (MSVC/GCC/Clang)
- CAF (C++ Actor Framework) 1.0+

### Build Instructions

```bash
mkdir build
cd build
cmake .. -DCMAKE_BUILD_TYPE=Debug
cmake --build . --config Debug
```

## Running

1. Start the server from project root:
```bash
cd d:\work\xray_service
.\build\src\Debug\ray_server.exe
```

2. Launch the GUI:
```bash
.\build\src\gui\Debug\ray_client_gui.exe
```

3. In the GUI:
   - Select device (dev0/dev1) from dropdown
   - Click "Connect"
   - Monitor readbacks and control X-ray parameters

## Configuration

 Edit `config/serial_devices.json` to configure devices:

```json
{
  "dev0": "mock",
  "dev1": "mock",
  "dev2": "COM1"
}
```

## Project Structure

- `src/` - Source code
  - `gui/` - Qt/QML GUI client
  - `ray_server.cpp` - CAF server implementation
  - `ray_controller_ex.cpp` - Device controller logic
  - `xray_simulator.h` - Mock device implementation
- `config/` - Configuration files
- `3rd_party/` - Third-party libraries (serial)
- `docs/` - Documentation

## License

[Your License Here]
