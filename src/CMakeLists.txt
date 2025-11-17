# library
add_library(raycore
    command_builder.cpp
    serial_adapter_serialcpp.cpp
    ray_controller_ex.cpp
)

target_include_directories(raycore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(raycore PUBLIC CAF::core spdlog::spdlog) # CAF not required by lib but ok

# optional serial adapter
if (TARGET serial)
  target_link_libraries(raycore PRIVATE serial)
endif()

# executables
add_executable(ray_server ray_source_server.cpp)
target_link_libraries(ray_server PRIVATE raycore CAF::core CAF::io nlohmann_json::nlohmann_json spdlog::spdlog)

# gRPC server build
add_executable(ray_server_grpc src/grpc/grpc_server_main.cpp src/grpc/device_service_impl.cpp)
target_include_directories(ray_server_grpc PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ray_server_grpc PRIVATE raycore xray::proto protobuf::libprotobuf gRPC::grpc++ spdlog::spdlog nlohmann_json::nlohmann_json)

add_executable(ray_client ray_client.cpp)
target_link_libraries(ray_client PRIVATE CAF::core CAF::io spdlog::spdlog)

add_executable(ray_demo demo_main.cpp)
target_link_libraries(ray_demo PRIVATE raycore)

# GUI application (optional, built if Qt5 is available)
find_package(Qt5 QUIET COMPONENTS Core Gui Qml Quick)
if(Qt5_FOUND)
    add_subdirectory(gui)
    message(STATUS "Qt5 found, building GUI application")
else()
    message(STATUS "Qt5 not found, skipping GUI application")
endif()
