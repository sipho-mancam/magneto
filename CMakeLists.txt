cmake_minimum_required(VERSION 3.16)


set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" CACHE STRING "Vcpkg toolchain file")

project(Magneto LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)


# Find Qt6 and required modules
find_package(Qt6 COMPONENTS Core Gui Quick Test Network REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(Eigen3 REQUIRED)

# Find miniaudio
find_path(MINIAUDIO_INCLUDE_DIRS "miniaudio.h")

# Add main executable
add_executable(Magneto 
    main.cpp 
    include/AudioDeviceManager.h
    include/AudioCapture.h
    include/Playback.h
    include/RecordingManager.h
    include/VADManager.h
    include/SignalUtils.h
    include/OllamaClient.h
    include/MagnetoEngine.h
    src/AudioDeviceManager.cpp 
    src/AudioCapture.cpp
    src/Playback.cpp
    src/RecordingManager.cpp
    src/VADManager.cpp
    src/SignalUtils.cpp
    src/OllamaClient.cpp
    src/MagnetoEngine.cpp
)

target_link_libraries(Magneto PRIVATE 
    Qt6::Core 
    Qt6::Gui 
    Qt6::Quick 
    Qt6::Network
    spdlog::spdlog
    Eigen3::Eigen
)

target_include_directories(Magneto PRIVATE 
    include 
    ${MINIAUDIO_INCLUDE_DIRS}
)

# Add test suite
include(CTest)
option(BUILD_TESTING "Build unit tests with GoogleTest" ON)

if(BUILD_TESTING)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    enable_testing()
    include(GoogleTest)

    add_executable(unit_tests
        tests/AudioDeviceManager_test.cpp
        tests/Playback_test.cpp
        tests/RecordingManager_test.cpp
        tests/VADManager_test.cpp
        include/AudioDeviceManager.h
        include/AudioCapture.h
        include/Playback.h
        include/RecordingManager.h
        include/VADManager.h
        include/SignalUtils.h
        include/OllamaClient.h
        include/MagnetoEngine.h
        src/AudioDeviceManager.cpp 
        src/AudioCapture.cpp
        src/Playback.cpp
        src/RecordingManager.cpp
        src/VADManager.cpp
        src/SignalUtils.cpp
        src/OllamaClient.cpp
        src/MagnetoEngine.cpp
    )

    target_link_libraries(unit_tests PRIVATE
        GTest::gtest_main
        Qt6::Core
        Qt6::Test
        Qt6::Network
        spdlog::spdlog
        Eigen3::Eigen
    )

    target_include_directories(unit_tests 
    PRIVATE 
        include
        ${MINIAUDIO_INCLUDE_DIRS}
    )

    gtest_discover_tests(unit_tests)
endif()
