cmake_minimum_required(VERSION 3.16)

# 设置 vcpkg 工具链文件路径
set(CMAKE_TOOLCHAIN_FILE "D:/zy/github/vcpkg/scripts/buildsystems/vcpkg.cmake" CACHE STRING "Vcpkg toolchain file")

if (NOT DEFINED VCPKG_ROOT)
	set(VCPKG_ROOT "D:/zy/github/vcpkg")
endif()

set(Protobuf_DIR "${VCPKG_ROOT}/installed/x64-windows/share/protobuf" CACHE PATH "" FORCE)
set(gRPC_DIR "${VCPKG_ROOT}/installed/x64-windows/share/grpc" CACHE PATH "" FORCE)

set(CMAKE_FIND_PACKAGE_PREFER_CONFIG TRUE)
set(CMAKE_PREFIX_PATH "${VCPKG_ROOT}/installed/x64-windows" CACHE STRING "" FORCE)
list(APPEND CMAKE_IGNORE_PREFIX_PATH "C:/ProgramData/anaconda3" "C:/ProgramData/anaconda3/Library")
set(CMAKE_SYSTEM_PREFIX_PATH "${VCPKG_ROOT}/installed/x64-windows" CACHE STRING "" FORCE)
set(CMAKE_FIND_USE_SYSTEM_ENVIRONMENT_PATH OFF)

project(ray_caf_raycontroller LANGUAGES CXX)

enable_testing()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 查找 CAF（vcpkg 安装时包名为 caf，且不区分大小写）
find_package(caf REQUIRED core io)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(Protobuf CONFIG REQUIRED)
find_package(gRPC CONFIG REQUIRED)

# 打印 CAF 找到的目标
message(STATUS "CAF version: ${caf_VERSION}")
message(STATUS "CAF found: ${caf_FOUND}")
message(STATUS "CAF targets: ${caf_LIBRARIES}")
message(STATUS "CAF include dirs: ${caf_INCLUDE_DIRS}")
message(STATUS "nlohmann_json version: ${nlohmann_json_VERSION}")

add_subdirectory(3rd_party/serial)
add_subdirectory(src)
add_subdirectory(test)
add_subdirectory(proto)
