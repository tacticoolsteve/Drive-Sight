#pragma once

#include <cstdint>
#include <string>

namespace drivesight {

struct GazeAngles {
    double yawDeg = 0.0;
    double pitchDeg = 0.0;
};

struct GazeSettings {
    double horizontal = 14.0;
    double vertical = 8.0;
    double smoothing = 0.65;
    double deadzone = 0.22;
    bool invertHorizontal = false;
    bool invertVertical = false;
};

struct TrackingMetrics {
    double captureFps = 0.0;
    double processingFps = 0.0;
    double inferenceMs = 0.0;
    double processingMs = 0.0;
    double endToEndLatencyMs = 0.0;
    std::uint64_t capturedFrames = 0;
    std::uint64_t processedFrames = 0;
    std::uint64_t droppedFrames = 0;
};

struct CameraFormat {
    int width = 1280;
    int height = 720;
    double fps = 30.0;
    bool operator==(const CameraFormat&) const = default;
};

struct CameraDeviceInfo {
    int index = 0;
    std::string name;
    std::wstring deviceId{};  // In memory only. Never persist or log camera identifiers.
};

}  // namespace drivesight
