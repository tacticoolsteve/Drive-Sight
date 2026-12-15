#pragma once

#include "drivesight/core/protocol.hpp"
#include "drivesight/core/tracking_pipeline.hpp"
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
    EyeTargets calibration{};
    int eyeMode = 0;
    int cameraIndex = 0;
    std::wstring cameraId;
    CameraFormat format;
    std::string modelPath;
    double horizontalFovDeg = 60.0;
    float faceScoreThreshold = 0.6f;
    bool drawLandmarks = true;
    bool mirrorPreview = true;
    OutputProtocol outputProtocol = OutputProtocol::Off;
    std::string outputHost = "127.0.0.1";
    std::uint16_t outputPort = 4242;
    HeadTrackingSettings headSettings;
};

struct EngineSnapshot {
    bool running = false;
    bool cameraConnected = false;
    bool faceFound = false;
    bool tracking = false;
    bool everTracked = false;
    bool reacquiring = false;
    bool headCalibrated = false;

    std::string status = "Stopped";
    std::string lastError;
    std::string backend = "OpenCV DNN CPU (YuNet 2023mar)";
    std::string cameraBackend;
    std::string outputStatus = "Off";
    CameraFormat actualFormat;
    int cameraIndex = -1;

    EyeSample gaze;
    EyeTargets calibration{};
    bool eyesVisible = false;
    int eyeStep = 0;
    int eyeProgress = 0;
    std::uint64_t sentPackets = 0;
    bool collectingEyes = false;
    bool eyeRejected = false;
    FaceDetection detection;
    Pose6D rawPose;
    Pose6D pose;
    double reprojectionErrorPx = 0.0;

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
    void updateOutput(OutputProtocol protocol, std::uint16_t port);
    void updateSettings(const HeadTrackingSettings& settings);
    void updatePreviewOptions(bool drawLandmarks, bool mirrorPreview);
    void requestRecenter();
    void captureEyes();
    void resetEyes();
    void setPaused(bool paused);
    void setEyeMode(int mode);

    static std::vector<CameraDeviceInfo> enumerateCameras();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace drivesight::vision
