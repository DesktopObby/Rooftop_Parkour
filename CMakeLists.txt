cmake_minimum_required(VERSION 3.25)
project(RooftopParkour LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "현재 Windows 64비트 빌드를 지원합니다.")
endif()

set(DEPS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.deps")
if(MSVC)
    set(SDL_PACKAGE_DIR "${DEPS_DIR}/SDL3-3.4.22/cmake")
elseif(MINGW)
    set(SDL_PACKAGE_DIR "${DEPS_DIR}/SDL3-3.4.22/x86_64-w64-mingw32/lib/cmake/SDL3")
else()
    message(FATAL_ERROR "MSVC 또는 LLVM-MinGW를 사용하세요.")
endif()

if(NOT EXISTS "${SDL_PACKAGE_DIR}/SDL3Config.cmake"
   OR NOT EXISTS "${DEPS_DIR}/angle/libGLESv2.dll"
   OR NOT EXISTS "${DEPS_DIR}/angle/libEGL.dll"
   OR NOT EXISTS "${DEPS_DIR}/angle/d3dcompiler_47.dll"
   OR NOT EXISTS "${DEPS_DIR}/include/GLES3/gl3.h")
    message(FATAL_ERROR "먼저 tools/prepare-deps.ps1을 실행하세요.")
endif()

find_package(SDL3 3.4.22 EXACT CONFIG REQUIRED PATHS "${SDL_PACKAGE_DIR}" NO_DEFAULT_PATH)
add_executable(rooftop_parkour src/main.cpp src/renderer.cpp)
target_compile_features(rooftop_parkour PRIVATE cxx_std_20)
target_include_directories(rooftop_parkour PRIVATE "${DEPS_DIR}/include")
target_link_libraries(rooftop_parkour PRIVATE SDL3::SDL3-shared)

if(MSVC)
    target_compile_options(rooftop_parkour PRIVATE /W4 /utf-8)
else()
    target_compile_options(rooftop_parkour PRIVATE -Wall -Wextra -Wpedantic)
    target_link_options(rooftop_parkour PRIVATE -static)
endif()

add_custom_command(TARGET rooftop_parkour POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "$<TARGET_FILE:SDL3::SDL3-shared>"
        "${DEPS_DIR}/angle/libEGL.dll"
        "${DEPS_DIR}/angle/libGLESv2.dll"
        "${DEPS_DIR}/angle/d3dcompiler_47.dll"
        "$<TARGET_FILE_DIR:rooftop_parkour>"
)
