cmake_minimum_required(VERSION 3.24)
project(talky_cpp LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

find_package(ZLIB REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PORTAUDIO QUIET IMPORTED_TARGET portaudio-2.0)
if(NOT PORTAUDIO_FOUND)
    set(PA_BUILD_SHARED OFF CACHE BOOL "Build static PortAudio" FORCE)
    set(PA_BUILD_TESTS OFF CACHE BOOL "Disable PortAudio tests" FORCE)
    set(PA_BUILD_EXAMPLES OFF CACHE BOOL "Disable PortAudio examples" FORCE)
    FetchContent_Declare(
        portaudio
        GIT_REPOSITORY https://github.com/PortAudio/portaudio.git
        GIT_TAG v19.7.0
    )
    FetchContent_MakeAvailable(portaudio)
endif()

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
)
FetchContent_MakeAvailable(nlohmann_json)

FetchContent_Declare(
    CLI11
    GIT_REPOSITORY https://github.com/CLIUtils/CLI11.git
    GIT_TAG v2.5.0
)
FetchContent_MakeAvailable(CLI11)

set(USE_TLS ON CACHE BOOL "Enable TLS for IXWebSocket" FORCE)
set(USE_OPEN_SSL ON CACHE BOOL "Use OpenSSL for IXWebSocket" FORCE)
set(USE_ZLIB ON CACHE BOOL "Use zlib for IXWebSocket" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build static libraries" FORCE)
set(BUILD_DEMO OFF CACHE BOOL "Disable IXWebSocket demos" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "Disable dependency tests" FORCE)
FetchContent_Declare(
    ixwebsocket
    GIT_REPOSITORY https://github.com/machinezone/IXWebSocket.git
    GIT_TAG v11.4.6
)
FetchContent_MakeAvailable(ixwebsocket)

FetchContent_Declare(
    dr_libs
    GIT_REPOSITORY https://github.com/mackron/dr_libs.git
    GIT_TAG master
)
FetchContent_MakeAvailable(dr_libs)

add_executable(talky
    src/main.cpp
    src/env.cpp
    src/paths.cpp
    src/asr_protocol.cpp
    src/tts_protocol.cpp
    src/wav_reader.cpp
    src/audio_input.cpp
    src/asr_client.cpp
    src/tts_client.cpp
    src/ime_daemon.cpp
    src/text_injector.cpp
)

target_include_directories(talky PRIVATE src ${dr_libs_SOURCE_DIR})
target_link_libraries(talky PRIVATE
    ixwebsocket
    nlohmann_json::nlohmann_json
    CLI11::CLI11
    ZLIB::ZLIB
    OpenSSL::SSL
    OpenSSL::Crypto
)
if(PORTAUDIO_FOUND)
    target_link_libraries(talky PRIVATE PkgConfig::PORTAUDIO)
else()
    target_include_directories(talky PRIVATE ${portaudio_SOURCE_DIR}/include)
    target_link_libraries(talky PRIVATE portaudio_static)
endif()
