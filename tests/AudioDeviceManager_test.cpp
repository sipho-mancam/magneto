#include "gtest/gtest.h"
#include "AudioDeviceManager.h"

// Test fixture for the AudioDeviceManager
class AudioDeviceManagerTest : public ::testing::Test {
protected:
    AudioDeviceManager manager;
    void SetUp() override {
        // Setup code, if needed before each test
    }
    void TearDown() override {
        // Teardown code, if needed after each test
    }
};

// Test case 1: Check if devices are listed
TEST_F(AudioDeviceManagerTest, ListDevicesReturnsDevices) {
    std::vector<AudioDeviceInfo> devices = manager.listDevices();
    // Based on the mock implementation, we expect at least 4 devices.
    ASSERT_GT(devices.size(), 0) << "Should find at least one audio device.";
    
    // Check for a specific known device type (Capture)
    bool foundCapture = false;
    for (const auto& device : devices) {
        if (device.type == DeviceType::Capture) {
            foundCapture = true;
            break;
        }
    }
    ASSERT_TRUE(foundCapture) << "Should contain at least one Capture device.";
}

// Test case 2: Check context creation success (mocked test)
TEST_F(AudioDeviceManagerTest, CreateContextReturnsValidHandle) {
    // Test context creation for a specific device (mock test)
    auto context = manager.createDeviceContext("mock_id_1", DeviceType::Playback);
    ASSERT_NE(context, nullptr) << "Context creation should return a non-null handle.";
    
    // Context cleanup is handled by unique_ptr destructor
}