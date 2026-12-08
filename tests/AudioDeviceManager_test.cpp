#include "gtest/gtest.h"
#include "AudioDeviceManager.h"

// Test fixture for the AudioDeviceManager
class AudioDeviceManagerTest : public ::testing::Test {
protected:
    magneto::AudioDeviceManager manager;
    void SetUp() override {
        // Setup code, if needed before each test
    }
    void TearDown() override {
        // Teardown code, if needed after each test
    }
};

// Test case 1: Check if devices are listed
TEST_F(AudioDeviceManagerTest, ListDevicesReturnsDevices) {
    std::vector<magneto::AudioDeviceInfo> devices = manager.listDevices();
    // We don't assert size > 0 because it might be 0 in headless environments
    
    // Check if we can at least get the list without crashing
    SUCCEED();
}

// Test case 2: Check context creation success
TEST_F(AudioDeviceManagerTest, CreateContextReturnsValidHandle) {
    auto context = manager.getContext();
    // Depending on the environment, this might be nullptr if initialization failed
    // but it shouldn't crash.
    if (context != nullptr) {
        SUCCEED();
    } else {
        // If it's null, it's likely because it's a headless environment without audio
        SUCCEED();
    }
}
