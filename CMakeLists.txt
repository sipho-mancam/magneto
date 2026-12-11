cmake_minimum_required(VERSION 3.16)


set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" CACHE STRING "Vcpkg toolchain file")

project(Magneto LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)


# Find Qt6 and required modules
find_package(Qt6 6.5 COMPONENTS Core Gui Quick QuickEffects Test Network REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(Eigen3 REQUIRED)

# Find miniaudio
find_path(MINIAUDIO_INCLUDE_DIRS "miniaudio.h")

# Find an installed whisper.cpp or a separately built source checkout.
set(WHISPER_ROOT "${CMAKE_SOURCE_DIR}/../whisper.cpp" CACHE PATH "whisper.cpp installation or source root")
set(WHISPER_MODEL_PATH "${CMAKE_SOURCE_DIR}/models/ggml-small.en.bin" CACHE FILEPATH "Default Whisper model")
find_path(WHISPER_INCLUDE_DIRS NAMES whisper.h HINTS "${WHISPER_ROOT}/include" REQUIRED)
find_path(GGML_INCLUDE_DIR NAMES ggml.h HINTS "${WHISPER_ROOT}/include" "${WHISPER_ROOT}/ggml/include" REQUIRED)
find_library(WHISPER_LIB NAMES whisper HINTS "${WHISPER_ROOT}/lib" "${WHISPER_ROOT}/build/bin" REQUIRED)

# audio.cpp's C API is built separately, just like whisper.cpp.
set(AUDIOCPP_ROOT "${CMAKE_SOURCE_DIR}/dependencies/audio.cpp" CACHE PATH "audio.cpp installation or source root")
set(TTS_MODEL_PATH "${CMAKE_SOURCE_DIR}/models/kokoro-82m-q8_0.gguf" CACHE FILEPATH "Default local TTS model")
find_path(AUDIOCPP_INCLUDE_DIR NAMES audiocpp.h HINTS "${AUDIOCPP_ROOT}/include" REQUIRED)
find_library(AUDIOCPP_LIB NAMES audiocpp HINTS "${AUDIOCPP_ROOT}/lib" "${AUDIOCPP_ROOT}/libs" "${AUDIOCPP_ROOT}/build/bin" REQUIRED)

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
    include/SttEngine.hpp
    include/SttWorker.hpp
    include/SpeechSegmenter.h
    include/LiveTranscription.h
    include/CommandListModel.h
    include/CommandResponder.h
    include/ChatterboxClient.h
    include/SpeechSynthesizer.h
    include/LocalTtsClient.h
    include/StreamPlayer.h
    include/SpeechOutput.h
    include/SystemMonitor.h
    src/AudioDeviceManager.cpp 
    src/AudioCapture.cpp
    src/Playback.cpp
    src/RecordingManager.cpp
    src/VADManager.cpp
    src/SignalUtils.cpp
    src/OllamaClient.cpp
    src/MagnetoEngine.cpp
    src/SttEngine.cpp
    src/SttWorker.cpp
    src/SpeechSegmenter.cpp
    src/LiveTranscription.cpp
    src/CommandListModel.cpp
    src/CommandResponder.cpp
    src/ChatterboxClient.cpp
    src/LocalTtsClient.cpp
    src/StreamPlayer.cpp
    src/SpeechOutput.cpp
    src/SystemMonitor.cpp
)
target_compile_definitions(Magneto PRIVATE MAGNETO_DEFAULT_WHISPER_MODEL="${WHISPER_MODEL_PATH}" MAGNETO_DEFAULT_TTS_MODEL="${TTS_MODEL_PATH}")

target_link_libraries(Magneto PRIVATE 
    Qt6::Core 
    Qt6::Gui 
    Qt6::Quick 
    Qt6::QuickEffects
    Qt6::Network
    spdlog::spdlog
    Eigen3::Eigen
    ${WHISPER_LIB}
    ${AUDIOCPP_LIB}
)

target_include_directories(Magneto PRIVATE 
    include 
    ${MINIAUDIO_INCLUDE_DIRS}
    ${WHISPER_INCLUDE_DIRS}
    ${GGML_INCLUDE_DIR}
    ${AUDIOCPP_INCLUDE_DIR}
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
        tests/SttWorker_test.cpp
        tests/SpeechSegmenter_test.cpp
        tests/CommandListModel_test.cpp
        tests/CommandResponder_test.cpp
        tests/LocalTtsClient_test.cpp
        tests/SystemMonitor_test.cpp
        include/AudioDeviceManager.h
        include/AudioCapture.h
        include/Playback.h
        include/RecordingManager.h
        include/VADManager.h
        include/SignalUtils.h
        include/OllamaClient.h
        include/MagnetoEngine.h
        include/SttEngine.hpp
        include/SttWorker.hpp
        include/SpeechSegmenter.h
        include/LiveTranscription.h
        include/CommandListModel.h
        include/CommandResponder.h
        include/ChatterboxClient.h
        include/SpeechSynthesizer.h
        include/LocalTtsClient.h
        include/StreamPlayer.h
        include/SpeechOutput.h
        include/SystemMonitor.h
        src/AudioDeviceManager.cpp 
        src/AudioCapture.cpp
        src/Playback.cpp
        src/RecordingManager.cpp
        src/VADManager.cpp
        src/SignalUtils.cpp
        src/OllamaClient.cpp
        src/MagnetoEngine.cpp
        src/SttEngine.cpp
        src/SttWorker.cpp
        src/SpeechSegmenter.cpp
        src/LiveTranscription.cpp
        src/CommandListModel.cpp
        src/CommandResponder.cpp
        src/ChatterboxClient.cpp
        src/LocalTtsClient.cpp
        src/StreamPlayer.cpp
        src/SpeechOutput.cpp
        src/SystemMonitor.cpp
    )

    target_link_libraries(unit_tests PRIVATE
        GTest::gtest_main
        Qt6::Core
        Qt6::Test
        Qt6::Network
        spdlog::spdlog
        Eigen3::Eigen
        ${WHISPER_LIB}
        ${AUDIOCPP_LIB}
    )

    target_include_directories(unit_tests 
    PRIVATE 
        include
        ${MINIAUDIO_INCLUDE_DIRS}
        ${WHISPER_INCLUDE_DIRS}
        ${GGML_INCLUDE_DIR}
        ${AUDIOCPP_INCLUDE_DIR}
    )

    gtest_discover_tests(unit_tests)

    add_executable(gui_tests
        tests/TranscriptionGui_test.cpp
        include/SttEngine.hpp
        src/SttEngine.cpp
        src/SttWorker.cpp
        include/AudioDeviceManager.h
        src/AudioDeviceManager.cpp
        include/SpeechSegmenter.h
        include/LiveTranscription.h
        include/CommandListModel.h
        src/SpeechSegmenter.cpp
        src/LiveTranscription.cpp
        src/CommandListModel.cpp
        include/AudioCapture.h
        src/AudioCapture.cpp
        include/Playback.h
        src/Playback.cpp
        include/VADManager.h
        src/VADManager.cpp
    )
    target_include_directories(gui_tests PRIVATE include ${MINIAUDIO_INCLUDE_DIRS} ${WHISPER_INCLUDE_DIRS} ${GGML_INCLUDE_DIR})
    target_link_libraries(gui_tests PRIVATE Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickEffects Qt6::Test spdlog::spdlog ${WHISPER_LIB})
    target_compile_definitions(gui_tests PRIVATE MAGNETO_QML_FILE="${CMAKE_SOURCE_DIR}/qml/main.qml")
    add_test(NAME transcription_gui COMMAND gui_tests)
    set_tests_properties(transcription_gui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
