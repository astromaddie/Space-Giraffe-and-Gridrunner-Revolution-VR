cmake_minimum_required(VERSION 3.21)
project(SteamVRMods LANGUAGES C CXX)
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
set(deps "${CMAKE_CURRENT_BINARY_DIR}/sources")
file(GLOB adapters CONFIGURE_DEPENDS tools/*.py shared/*)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${adapters})
execute_process(COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare.py" "${deps}"
                COMMAND_ERROR_IS_FATAL ANY)

enable_testing()
add_executable(camera_check SpaceGiraffe/camera_check.cpp)
add_executable(gridrunner_controls tests/gridrunner_controls.cpp)
foreach(check camera_check gridrunner_controls)
    target_compile_features(${check} PRIVATE cxx_std_17)
    target_include_directories(${check} PRIVATE shared Gridrunner)
    if(MSVC)
        target_compile_options(${check} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${check} PRIVATE -UNDEBUG)
    endif()
    add_test(NAME ${check} COMMAND ${check})
endforeach()
option(HOST_TESTS_ONLY "Build just the portable checks" OFF)
if(HOST_TESTS_ONLY)
    return()
endif()
if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "Select the MSVC Win32 generator for the 32-bit Steam game.")
endif()

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
include(FetchContent)
set(BUILD_TESTING OFF CACHE BOOL "SDK tests")
set(DYNAMIC_LOADER OFF CACHE BOOL "Use the static OpenXR loader")
FetchContent_Declare(openxr_sdk
    URL https://codeload.github.com/KhronosGroup/OpenXR-SDK/tar.gz/24a1f2b92d212501a2b1b8d30ffd53abf55fcfa8
    URL_HASH SHA256=492967376e28a01337874ffdef11c06e5e6aaa9d50d00efad4767f46939a48fd)
FetchContent_MakeAvailable(openxr_sdk)
set_target_properties(openxr_loader PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(SG_VULKAN_INCLUDE "" CACHE PATH "Directory containing vulkan/vulkan_core.h and vk_video")
if(NOT SG_VULKAN_INCLUDE)
    FetchContent_Declare(vulkan_headers
        URL https://codeload.github.com/KhronosGroup/Vulkan-Headers/tar.gz/acfab6aba75fef5a054ad0e30e4a73081ad38492
        URL_HASH SHA256=6f89109aa6f040871a8c47544ab254d27b22a9050f1687dcd9f9d7132b34495d
        SOURCE_SUBDIR headers_only)
    FetchContent_MakeAvailable(vulkan_headers)
    set(SG_VULKAN_INCLUDE "${vulkan_headers_SOURCE_DIR}/include")
endif()

find_program(FXC fxc HINTS
    "$ENV{ProgramFiles\(x86\)}/Windows Kits/10/bin/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}/x64"
    REQUIRED)

add_subdirectory(SpaceGiraffe)
add_subdirectory(Gridrunner)
