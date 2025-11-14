cmake_minimum_required(VERSION 3.16)

# GUI executable using Qt Quick
find_package(Qt5 REQUIRED COMPONENTS Core Gui Qml Quick)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

add_executable(ray_client_gui
    main.cpp
    RayClientBackend.h
    RayClientBackend.cpp
    qml.qrc
)

# Add UTF-8 support for MSVC
if(MSVC)
    target_compile_options(ray_client_gui PRIVATE /utf-8)
endif()

target_link_libraries(ray_client_gui PRIVATE
    Qt5::Core
    Qt5::Gui
    Qt5::Qml
    Qt5::Quick
    CAF::core
    CAF::io
    spdlog::spdlog
)

# Include parent directory for ray_caf_common.h
target_include_directories(ray_client_gui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
