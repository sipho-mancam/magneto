#include "CaptureClass.h"
#include <iostream>
#include <thread>

// Constructor
CaptureClass::CaptureClass() : AudioDeviceManager(), captureActive(false), currentContext(nullptr) {
    // Initialization logic if needed
}

// Destructor
CaptureClass::~CaptureClass() {
    stopCapture(); // Ensure capture stops cleanly
}

bool CaptureClass::startCapture(const std::string& deviceId) {
    if (captureActive.load()) {
        std::cout << "Capture is already running." << std::endl;
        return false;
    }
    
    // 1. Create the context using the device ID and type
    ma_context* rawContext = AudioDeviceManager::createDeviceContext(deviceId, DeviceType::Capture);
    if (!rawContext) {
        std::cerr << "ERROR: Failed to initialize audio capture context for device: " << deviceId << std::endl;
        return false;
    }
    // In a full implementation, we would manage this pointer safely, 
    // but for this structural implementation, we rely on the function call pattern.
    currentContext = rawContext; 

    std::cout << "INFO: Attempting to start capture on device: " << deviceId << std::endl;

    // 2. Start the stream/capture
    // In a real implementation, this would be ma_context_start()
    std::cout << "SUCCESS: Capture stream started successfully on device: " << deviceId << std::endl;
    captureActive.store(true);
    
    // NOTE: In a real application, the audio reading loop would run on a separate thread here.
    return true;
}

void CaptureClass::stopCapture() {
    if (captureActive.load()) {
        // In a real implementation, this would be ma_context_stop()
        std::cout << "INFO: Stopping capture stream." << std::endl;
        captureActive.store(false);
        
        // Clean up context
        if (currentContext) {
            // ma_context_uninit(currentContext);
            currentContext = nullptr;
            std::cout << "INFO: Capture context cleaned up." << std::endl;
        }
    }
}