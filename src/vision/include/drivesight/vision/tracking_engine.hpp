#pragma once

#include "drivesight/core/protocol.hpp"
#include "drivesight/core/types.hpp"
#include "drivesight/vision/camera.hpp"
#include "drivesight/vision/face_detector.hpp"

#include "drivesight/vision/eyes.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace drivesight::vision {

struct EngineOptions {
    EyeSource source = EyeSource::Both;
    EyeTargets calibration{};
    int cameraIndex = 0;
    std::wstring cameraId;
    CameraFormat format;
    std::string modelPath;
    float faceScoreThreshold = 0.6f;
    bool drawLandmarks = true;
    bool mirrorPreview = true;
    std::string outputHost = "127.0.0.1";
    std::uint16_t outputPort = 4242;
    GazeSettings gazeSettings;
};

struct EngineSnapshot {
    bool running = false;
    bool cameraConnected = false;
    bool faceFound = false;
    bool tracking = false;

    std::string status = "Stopped";
    std::string lastError;
    std::string backend = "OpenCV DNN CPU (YuNet 2023mar)";
    std::string cameraBackend;
    std::string outputStatus = "Off";
    CameraFormat actualFormat;
    int cameraIndex = -1;

    EyeTargets calibration{};
    bool eyesVisible = false;
    int eyeStep = 0;
    int eyeProgress = 0;
    std::uint64_t sentPackets = 0;
    bool collectingEyes = false;
    bool eyeRejected = false;
    FaceDetection detection;
    GazeAngles pose;
    bool calibrating = false;

    TrackingMetrics metrics;
    cv::Mat preview;
    std::uint64_t sequence = 0;
    std::uint64_t recenterCount = 0;
};

// Runs camera capture and vision processing on separate threads. The capture
// thread overwrites a single pending frame so inference always works on the
// newest frame instead of accumulating latency in a queue.
class TrackingEngine {
public:
    TrackingEngine();
    ~TrackingEngine();

    TrackingEngine(const TrackingEngine&) = delete;
    TrackingEngine& operator=(const TrackingEngine&) = delete;

    // Opens the camera and model, then starts capture and processing threads.
    bool start(const EngineOptions& options, std::string* error = nullptr);
    void stop();
    bool isRunning() const;

    EngineSnapshot snapshot() const;
    void updateOutput(std::uint16_t port);
    void updateSettings(const GazeSettings& settings);
    void updatePreviewOptions(bool drawLandmarks, bool mirrorPreview);
    void requestRecenter();
    void captureEyes();
    void beginCalibration();
    void cancelCalibration();
    void setPaused(bool paused);

    static std::vector<CameraDeviceInfo> enumerateCameras();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace drivesight::vision
