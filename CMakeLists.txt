cmake_minimum_required(VERSION 3.16)

project(Magneto LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Find Qt6 and required modules (Core, Gui, Quick for QML)
find_package(Qt6 COMPONENTS Core Gui Quick REQUIRED)


# Add audio classes
add_executable(Magneto 
main.cpp 
src/AudioDeviceManager.cpp 
src/CaptureClass.cpp
)
target_link_libraries(Magneto PRIVATE Qt6::Core Qt6::Gui Qt6::Quick)
target_include_directories(Magneto PRIVATE include)

# Add test suite for CTest
include(CTest)

# 3. Optional GoogleTest setup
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
        src/AudioDeviceManager.cpp
    )
    target_link_libraries(unit_tests PRIVATE
        GTest::gtest_main
    )

    target_include_directories(unit_tests 
    PRIVATE 
        include
    )

    gtest_discover_tests(unit_tests)
    
    add_test(NAME AudioDeviceManagerTest COMMAND unit_tests)
endif()
