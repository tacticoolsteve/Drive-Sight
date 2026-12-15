#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace drivesight {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDegToRad = kPi / 180.0;
constexpr double kRadToDeg = 180.0 / kPi;

inline double clampValue(double value, double low, double high) {
    return value < low ? low : (value > high ? high : value);
}

// Number of independently processed tracking axes.
constexpr int kAxisCount = 6;

enum class Axis : int {
    Yaw = 0,
    Pitch = 1,
    Roll = 2,
    X = 3,
    Y = 4,
    Z = 5,
};

enum class TrackingMode {
    HeadOnly,
    EyeOnly,
    Combined,
};

enum class OutputProtocol {
    Off,
    OpenTrackUdp,
    SharedMemory,
};

struct EulerAnglesDeg {
    double yawDeg = 0.0;    // Positive: look to the driver's right.
    double pitchDeg = 0.0;  // Positive: look up.
    double rollDeg = 0.0;   // Positive: tilt the head toward the driver's right shoulder.
};

// Canonical Drive-Sight pose.
// Rotations are degrees. Translations are millimetres relative to neutral:
// +X right, +Y up, +Z toward the screen (forward from the driver).
struct Pose6D {
    double yawDeg = 0.0;
    double pitchDeg = 0.0;
    double rollDeg = 0.0;
    double xMm = 0.0;
    double yMm = 0.0;
    double zMm = 0.0;
    double confidence = 0.0;
    bool valid = false;
};

struct AxisProcessingConfig {
    bool enabled = true;
    bool invert = false;
    double sensitivity = 1.0;
    double deadzone = 0.0;
    double limit = 90.0;

    bool operator==(const AxisProcessingConfig&) const = default;
};

struct HeadTrackingSettings {
    AxisProcessingConfig yaw{true, false, 1.0, 0.35, 75.0};
    AxisProcessingConfig pitch{true, false, 1.0, 0.35, 60.0};
    AxisProcessingConfig roll{true, false, 1.0, 0.5, 45.0};
    AxisProcessingConfig x{true, false, 1.0, 1.0, 80.0};
    AxisProcessingConfig y{true, false, 1.0, 1.0, 60.0};
    AxisProcessingConfig z{true, false, 1.0, 1.5, 100.0};

    // 0 = responsive, 1 = heavily smoothed. Maps to the One Euro minimum cutoff.
    double smoothing = 0.55;
    double lossTimeoutMs = 250.0;
    double reacquireRampMs = 280.0;

    bool operator==(const HeadTrackingSettings&) const = default;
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
