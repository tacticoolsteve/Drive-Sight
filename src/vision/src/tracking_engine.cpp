#include "drivesight/vision/tracking_engine.hpp"

#include "drivesight/vision/head_pose_solver.hpp"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>

namespace drivesight::vision {

namespace {

using Clock = std::chrono::steady_clock;

double millisecondsSince(const Clock::time_point& epoch) {
    return std::chrono::duration<double, std::milli>(Clock::now() - epoch).count();
}

int resolveCamera(const EngineOptions& options) {
    if (options.cameraId.empty()) return options.cameraIndex;
    for (const auto& device : Camera::enumerate()) {
        if (device.deviceId == options.cameraId) return device.index;
    }
    return -1;
}

void drawTrackingOverlay(cv::Mat& image, const FaceDetection& detection) {
    if (!detection.found || image.empty()) {
        return;
    }
    const cv::Scalar accent(255, 163, 54);  // Electric blue in BGR.
    const cv::Scalar muted(190, 200, 210);
    const cv::Scalar green(120, 220, 140);

    const cv::Rect box(static_cast<int>(detection.box.x), static_cast<int>(detection.box.y),
                       static_cast<int>(detection.box.width), static_cast<int>(detection.box.height));
    cv::rectangle(image, box, accent, 1, cv::LINE_AA);

    // Corner brackets give a telemetry look without hiding the face.
    const int corner = std::max(10, std::min(box.width, box.height) / 8);
    const int thickness = 2;
    const cv::Rect safe = box & cv::Rect(0, 0, image.cols, image.rows);
    if (safe.width > 2 * corner && safe.height > 2 * corner) {
        const cv::Point tl(safe.x, safe.y);
        const cv::Point tr(safe.x + safe.width - 1, safe.y);
        const cv::Point bl(safe.x, safe.y + safe.height - 1);
        const cv::Point br(safe.x + safe.width - 1, safe.y + safe.height - 1);
        cv::line(image, tl, tl + cv::Point(corner, 0), accent, thickness, cv::LINE_AA);
        cv::line(image, tl, tl + cv::Point(0, corner), accent, thickness, cv::LINE_AA);
        cv::line(image, tr, tr - cv::Point(corner, 0), accent, thickness, cv::LINE_AA);
        cv::line(image, tr, tr + cv::Point(0, corner), accent, thickness, cv::LINE_AA);
        cv::line(image, bl, bl + cv::Point(corner, 0), accent, thickness, cv::LINE_AA);
        cv::line(image, bl, bl - cv::Point(0, corner), accent, thickness, cv::LINE_AA);
        cv::line(image, br, br - cv::Point(corner, 0), accent, thickness, cv::LINE_AA);
        cv::line(image, br, br - cv::Point(0, corner), accent, thickness, cv::LINE_AA);
    }

    const auto& lm = detection.landmarks;
    const cv::Point rightEye(static_cast<int>(std::lround(lm[0].x)), static_cast<int>(std::lround(lm[0].y)));
    const cv::Point leftEye(static_cast<int>(std::lround(lm[1].x)), static_cast<int>(std::lround(lm[1].y)));
    const cv::Point nose(static_cast<int>(std::lround(lm[2].x)), static_cast<int>(std::lround(lm[2].y)));
    const cv::Point rightMouth(static_cast<int>(std::lround(lm[3].x)), static_cast<int>(std::lround(lm[3].y)));
    const cv::Point leftMouth(static_cast<int>(std::lround(lm[4].x)), static_cast<int>(std::lround(lm[4].y)));

    cv::line(image, rightEye, nose, muted, 1, cv::LINE_AA);
    cv::line(image, leftEye, nose, muted, 1, cv::LINE_AA);
    cv::line(image, nose, rightMouth, muted, 1, cv::LINE_AA);
    cv::line(image, nose, leftMouth, muted, 1, cv::LINE_AA);
    cv::circle(image, rightEye, 4, green, -1, cv::LINE_AA);
    cv::circle(image, leftEye, 4, green, -1, cv::LINE_AA);
    cv::circle(image, nose, 4, accent, -1, cv::LINE_AA);
    cv::circle(image, rightMouth, 3, muted, -1, cv::LINE_AA);
    cv::circle(image, leftMouth, 3, muted, -1, cv::LINE_AA);
}

}  // namespace

struct TrackingEngine::Impl {
    // -1 selects shared memory, zero disables output, positive values are UDP ports.
    std::atomic<int> destination{0};
    std::atomic<int> eyeCommand{0};
    std::atomic<bool> paused{false};
    std::atomic<int> eyeMode{0};
    std::atomic<bool> running{false};
    std::atomic<bool> stopRequested{false};
    std::atomic<bool> captureHealthy{true};
    std::atomic<bool> drawLandmarks{true};
    std::atomic<bool> mirrorPreview{true};
    std::atomic<bool> recenterRequested{false};
    std::atomic<std::uint64_t> capturedFrames{0};
    std::atomic<std::uint64_t> droppedFrames{0};
    std::atomic<double> captureFps{0.0};

    std::thread captureThread;
    std::thread processThread;

    std::mutex pendingMutex;
    std::condition_variable pendingCondition;
    cv::Mat pendingFrame;
    double pendingCaptureMs = 0.0;
    bool hasPendingFrame = false;

    std::mutex settingsMutex;
    HeadTrackingSettings desiredSettings;
    bool settingsDirty = false;

    mutable std::mutex snapshotMutex;
    EngineSnapshot snapshot;

    Clock::time_point epoch = Clock::now();

    void clearPending() {
        std::lock_guard<std::mutex> lock(pendingMutex);
        pendingFrame.release();
        hasPendingFrame = false;
        pendingCaptureMs = 0.0;
    }
};

TrackingEngine::TrackingEngine() : impl_(std::make_unique<Impl>()) {}

TrackingEngine::~TrackingEngine() {
    stop();
}

std::vector<CameraDeviceInfo> TrackingEngine::enumerateCameras() {
    return Camera::enumerate();
}

bool TrackingEngine::start(const EngineOptions& options, std::string* error) {
    stop();
    if (options.cameraIndex < 0) {
        if (error) {
            *error = "Select a valid camera";
        }
        return false;
    }
    if (options.modelPath.empty() || !std::filesystem::is_regular_file(options.modelPath)) {
        if (error) {
            *error = "Face landmark model was not found: " + options.modelPath;
        }
        return false;
    }

    std::unique_ptr<FaceDetector> detector;
    try {
        detector = std::make_unique<FaceDetector>(options.modelPath, options.faceScoreThreshold);
    } catch (const std::exception& exception) {
        if (error) {
            *error = exception.what();
        }
        return false;
    }

    auto camera = std::make_unique<Camera>();
    std::string cameraError;
    const int selectedIndex = resolveCamera(options);
    if (selectedIndex < 0) {
        if (error) *error = "Selected camera disconnected. Refresh the camera list.";
        return false;
    }
    if (!camera->open(selectedIndex, options.format, &cameraError)) {
        if (error) {
            *error = cameraError;
        }
        return false;
    }

    std::unique_ptr<UdpOutput> udp;
    std::string initialOutputStatus = "Off";
    if (options.outputProtocol == OutputProtocol::OpenTrackUdp) {
        udp = std::make_unique<UdpOutput>();
        std::string udpError;
        if (!udp->open(options.outputHost, options.outputPort, &udpError)) {
            if (error) {
                *error = udpError;
            }
            return false;
        }
        initialOutputStatus = "OpenTrack UDP -> " + options.outputHost + ":" +
                              std::to_string(options.outputPort);
    }

    auto& impl = *impl_;
    updateOutput(options.outputProtocol, options.outputPort);
    impl.epoch = Clock::now();
    impl.eyeCommand = 0;
    impl.paused = false;
    impl.eyeMode = options.eyeMode;
    impl.running = true;
    impl.stopRequested = false;
    impl.drawLandmarks = options.drawLandmarks;
    impl.mirrorPreview = options.mirrorPreview;
    impl.recenterRequested = false;
    impl.capturedFrames = 0;
    impl.droppedFrames = 0;
    impl.captureFps = 0.0;
    impl.captureHealthy = true;
    impl.clearPending();
    {
        std::lock_guard<std::mutex> lock(impl.settingsMutex);
        impl.desiredSettings = options.headSettings;
        impl.settingsDirty = false;
    }
    {
        std::lock_guard<std::mutex> lock(impl.snapshotMutex);
        impl.snapshot = {};
        impl.snapshot.running = true;
        impl.snapshot.cameraConnected = true;
        impl.snapshot.cameraIndex = selectedIndex;
        impl.snapshot.actualFormat = camera->actualFormat();
        impl.snapshot.cameraBackend = camera->backendName();
        impl.snapshot.backend = "OpenCV DNN CPU (YuNet 2023mar)";
        impl.snapshot.outputStatus = initialOutputStatus;
        impl.snapshot.status = "Waiting for first frame";
    }

    auto* rawImpl = impl_.get();

    try {
        impl.captureThread = std::thread([rawImpl, cameraPtr = std::move(camera), options]() mutable {
            const CameraFormat requested = options.format;
            int failures = 0;
            auto fpsWindowStart = Clock::now();
            int fpsWindowFrames = 0;

            while (!rawImpl->stopRequested.load()) {
                cv::Mat frame;
                const bool gotFrame = cameraPtr->read(frame) && !frame.empty();
                if (gotFrame) {
                    rawImpl->captureHealthy.store(true);
                    if (failures > 0) {
                        std::lock_guard<std::mutex> lock(rawImpl->snapshotMutex);
                        rawImpl->snapshot.cameraConnected = true;
                        rawImpl->snapshot.actualFormat = cameraPtr->actualFormat();
                        rawImpl->snapshot.cameraBackend = cameraPtr->backendName();
                        rawImpl->snapshot.status = "Initializing tracking";
                        rawImpl->snapshot.lastError.clear();
                    }
                    failures = 0;
                    rawImpl->capturedFrames.fetch_add(1);
                    const double nowMs = millisecondsSince(rawImpl->epoch);
                    {
                        std::lock_guard<std::mutex> lock(rawImpl->pendingMutex);
                        if (rawImpl->hasPendingFrame) {
                            rawImpl->droppedFrames.fetch_add(1);
                        }
                        rawImpl->pendingFrame = frame;
                        rawImpl->pendingCaptureMs = nowMs;
                        rawImpl->hasPendingFrame = true;
                    }
                    rawImpl->pendingCondition.notify_one();
                    ++fpsWindowFrames;
                } else {
                    ++failures;
                    // A single late sample must not blank the preview or reopen the device.
                    if (failures < 3) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(35));
                        continue;
                    }
                    rawImpl->captureHealthy.store(false);
                    {
                        std::lock_guard<std::mutex> lock(rawImpl->snapshotMutex);
                        rawImpl->snapshot.cameraConnected = false;
                        rawImpl->snapshot.tracking = false;
                        rawImpl->snapshot.faceFound = false;
                        rawImpl->snapshot.gaze.reset();
                        rawImpl->snapshot.eyesVisible = false;
                        rawImpl->snapshot.metrics.captureFps = 0;
                        rawImpl->snapshot.metrics.processingFps = 0;
                        if (failures == 3) {
                            rawImpl->snapshot.status = "Camera unavailable";
                            rawImpl->snapshot.lastError =
                                "Camera read failed. Reconnecting automatically.";
                        }
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    if (failures == 10 || failures % 30 == 0) {
                        cameraPtr->close();
                        std::string ignoredError;
                        const int index = resolveCamera(options);
                        if (index >= 0 && !rawImpl->stopRequested.load()) {
                            cameraPtr->open(index, requested, &ignoredError);
                        }
                    }
                }

                const auto elapsed = std::chrono::duration<double>(
                                         Clock::now() - fpsWindowStart)
                                         .count();
                if (elapsed >= 1.0) {
                    rawImpl->captureFps = static_cast<double>(fpsWindowFrames) / elapsed;
                    fpsWindowFrames = 0;
                    fpsWindowStart = Clock::now();
                }
            }
            cameraPtr->close();
        });

        impl.processThread = std::thread(
            [rawImpl,
             detectorPtr = std::move(detector),
             udpPtr = std::move(udp),
             options,
             initialOutputStatus]() mutable {
                std::uint64_t sentPackets = 0;
                int activePort = udpPtr ? options.outputPort : 0;
                SharedPoseOutput shared;
                EyeCalibration eyes;
                if (!eyes.restore(options.calibration)) rawImpl->eyeMode = 0;
                EyeSample lastGaze;
                double lastSeen = -1000;
                bool autoCenter = true;
                bool centerNextGaze = false;
                Pose6D previous{};
                double previousMs = -1000;
                bool rejectedJump = false;
                double centeredUntil = -1;
                TrackingPipeline pipeline;
                pipeline.setSettings(options.headSettings);
                HeadPoseSolver solver(options.horizontalFovDeg);

                std::uint64_t processedFrames = 0;
                auto fpsWindowStart = Clock::now();
                int fpsWindowFrames = 0;
                double processingFps = 0.0;
                double averageInferenceMs = 0.0;
                double averageProcessingMs = 0.0;
                double averageLatencyMs = 0.0;
                bool everSentOutput = false;
                std::uint64_t recenterApplications = 0;

                while (true) {
                    cv::Mat frame;
                    double captureMs = 0.0;
                    {
                        std::unique_lock<std::mutex> lock(rawImpl->pendingMutex);
                        rawImpl->pendingCondition.wait(lock, [&rawImpl]() {
                            return rawImpl->stopRequested.load() || rawImpl->hasPendingFrame;
                        });
                        if (rawImpl->stopRequested.load() && !rawImpl->hasPendingFrame) {
                            break;
                        }
                        frame = std::move(rawImpl->pendingFrame);
                        captureMs = rawImpl->pendingCaptureMs;
                        rawImpl->hasPendingFrame = false;
                    }
                    if (frame.empty()) {
                        continue;
                    }

                    {
                        std::lock_guard<std::mutex> lock(rawImpl->settingsMutex);
                        if (rawImpl->settingsDirty) {
                            pipeline.setSettings(rawImpl->desiredSettings);
                            rawImpl->settingsDirty = false;
                        }
                    }

                    const auto processStarted = Clock::now();
                    // Limit inference cost, but always sample the original eye pixels.
                    cv::Mat input = frame;
                    if (frame.cols > 960) {
                        input.release();
                        cv::resize(frame, input, {960, cvRound(frame.rows * 960.0 / frame.cols)});
                    }
                    auto detection = detectorPtr->detect(input);
                    if (detection.found && input.cols != frame.cols) {
                        const float sx = static_cast<float>(frame.cols) / input.cols;
                        const float sy = static_cast<float>(frame.rows) / input.rows;
                        detection.box.x *= sx; detection.box.width *= sx;
                        detection.box.y *= sy; detection.box.height *= sy;
                        for (auto& point : detection.landmarks) {
                            point.x *= sx;
                            point.y *= sy;
                        }
                    }
                    HeadPoseEstimate estimate;
                    if (detection.found) {
                        estimate = solver.solve(detection, frame.size());
                    }

                    // Reject isolated PnP flips. A sustained change uses the recovery ramp.
                    if (estimate.valid) {
                        const auto& p = estimate.pose;
                        const bool flip = std::abs(p.rollDeg) > 85 || std::abs(p.yawDeg) > 95;
                        const bool jump = captureMs - previousMs < 100 &&
                            (std::abs(p.yawDeg - previous.yawDeg) > 30 ||
                             std::abs(p.pitchDeg - previous.pitchDeg) > 30 ||
                             std::abs(p.rollDeg - previous.rollDeg) > 30 ||
                             std::abs(p.zMm - previous.zMm) > 160);
                        estimate.valid = !flip && !(jump && !rejectedJump);
                        rejectedJump = !estimate.valid;
                        if (estimate.valid) {
                            previous = p;
                            previousMs = captureMs;
                        }
                    }
                    Pose6D rawPose = estimate.pose;
                    rawPose.valid = estimate.valid;
                    const double nowMs = millisecondsSince(rawImpl->epoch);
                    const int command = rawImpl->eyeCommand.exchange(0);
                    if (command == 1) eyes.capture();
                    if (command == 2) { eyes.reset(); lastGaze.reset(); centerNextGaze = false; }
                    const auto sample = measureEyes(frame, detection);
                    if (nowMs - lastSeen > 300) eyes.clearFilter();
                    auto gaze = eyes.update(sample);
                    if (centerNextGaze && gaze) {
                        eyes.center(*sample);
                        gaze = cv::Point2d{};
                        centerNextGaze = false;
                    }
                    const int mode = rawImpl->eyeMode.load();
                    if (autoCenter && estimate.valid) {
                        pipeline.captureNeutral(estimate.pose);
                        autoCenter = false;
                    }
                    if ((mode == 1 ? gaze.has_value() : estimate.valid) &&
                        rawImpl->recenterRequested.exchange(false)) {
                        if (estimate.valid) pipeline.captureNeutral(estimate.pose);
                        lastGaze.reset();
                        centerNextGaze = mode == 2 && !gaze;
                        if (gaze) {
                            eyes.center(*sample);
                            gaze = cv::Point2d{};
                        }
                        centeredUntil = nowMs + 120;
                        ++recenterApplications;
                    }
                    if (gaze) {
                        lastSeen = nowMs;
                        lastGaze = gaze;
                    } else if (lastGaze && nowMs - lastSeen > 125) {
                        *lastGaze *= 0.74;
                        if (cv::norm(*lastGaze) < 0.005) *lastGaze = {};
                    }
                    auto pipelineResult = pipeline.process(rawPose, nowMs);
                    auto& output = pipelineResult.pose;
                    const bool centering = nowMs <= centeredUntil;
                    output = composeOutput(output, mode, lastGaze, centering);
                    const int port = rawImpl->destination.load();
                    if (port != activePort) {
                        sentPackets = 0;
                        activePort = port;
                        everSentOutput = false;
                        shared.close();
                        if (udpPtr && udpPtr->isOpen()) udpPtr->send({});
                        udpPtr.reset();
                        initialOutputStatus = "Off";
                        if (port == -1) {
                            initialOutputStatus = shared.open() ? "Shared memory active" :
                                "Unavailable - close ATS and OpenTrack, then restart tracking";
                        } else if (port > 0) {
                            udpPtr = std::make_unique<UdpOutput>();
                            std::string error;
                            if (udpPtr->open(options.outputHost, static_cast<std::uint16_t>(port), &error)) {
                                initialOutputStatus = "OpenTrack UDP -> " + options.outputHost + ":" + std::to_string(port);
                            } else {
                                initialOutputStatus = error;
                            }
                        }
                    }
                    if (centering || !rawImpl->paused.load()) {
                        if (output.valid) everSentOutput = true;
                        if (everSentOutput) {
                            const bool sent = port == -1 ? shared.send(output, frame.cols, frame.rows)
                                : udpPtr && udpPtr->isOpen() && udpPtr->send(output);
                            if (sent) ++sentPackets;
                        }
                    }

                    cv::Mat preview = std::move(frame);
                    if (rawImpl->drawLandmarks.load()) {
                        drawTrackingOverlay(preview, detection);
                    }
                    if (rawImpl->mirrorPreview.load()) {
                        cv::flip(preview, preview, 1);
                    }

                    const auto processFinished = Clock::now();
                    const double processingMs =
                        std::chrono::duration<double, std::milli>(processFinished - processStarted).count();
                    const double inferenceMs = detectorPtr->lastInferenceMs();
                    const double endToEndMs = millisecondsSince(rawImpl->epoch) - captureMs;

                    constexpr double kAlpha = 0.12;
                    averageInferenceMs = processedFrames == 0
                                             ? inferenceMs
                                             : averageInferenceMs * (1.0 - kAlpha) + inferenceMs * kAlpha;
                    averageProcessingMs = processedFrames == 0
                                              ? processingMs
                                              : averageProcessingMs * (1.0 - kAlpha) + processingMs * kAlpha;
                    averageLatencyMs = processedFrames == 0
                                           ? std::max(0.0, endToEndMs)
                                           : averageLatencyMs * (1.0 - kAlpha) + std::max(0.0, endToEndMs) * kAlpha;

                    ++processedFrames;
                    ++fpsWindowFrames;
                    const double fpsElapsed =
                        std::chrono::duration<double>(Clock::now() - fpsWindowStart).count();
                    if (fpsElapsed >= 1.0) {
                        processingFps = static_cast<double>(fpsWindowFrames) / fpsElapsed;
                        fpsWindowFrames = 0;
                        fpsWindowStart = Clock::now();
                    }

                    const bool cameraHealthy = rawImpl->captureHealthy.load();
                    std::string status;
                    if (!cameraHealthy) {
                        status = "Camera unavailable";
                    } else if (pipelineResult.tracking) {
                        status = pipelineResult.reacquiring
                                     ? "Reacquiring"
                                     : (pipelineResult.headCalibrated
                                            ? "Tracking"
                                            : "Tracking - neutral not calibrated");
                    } else if (detection.found) {
                        status = "Face found - holding last pose";
                    } else if (pipelineResult.everTracked) {
                        status = "Tracking lost - holding last pose";
                    } else {
                        status = "Searching for face";
                    }

                    std::string outputStatus = initialOutputStatus;
                    if (port == -1 && shared.clientId()) outputStatus = "Client profile seen: " + std::to_string(shared.clientId());
                    if (mode == 1) status = gaze ? "Tracking eyes" : "Waiting for both eyes";
                    if (mode == 2 && !gaze && estimate.valid) status = "Head only - waiting for eyes";
                    if (rawImpl->paused.load()) status = "Output paused";
                    if (centering) status = "Centered";
                    if (udpPtr && udpPtr->isOpen() && !udpPtr->lastError().empty()) {
                        outputStatus += " (" + udpPtr->lastError() + ")";
                    }

                    {
                        std::lock_guard<std::mutex> lock(rawImpl->snapshotMutex);
                        EngineSnapshot& snapshot = rawImpl->snapshot;
                        if (!rawImpl->captureHealthy.load()) continue;
                        snapshot.eyesVisible = sample.has_value();
                        snapshot.gaze = gaze;
                        snapshot.calibration = eyes.targets();
                        snapshot.collectingEyes = eyes.collecting();
                        snapshot.eyeStep = eyes.step();
                        snapshot.sentPackets = sentPackets;
                        snapshot.eyeProgress = eyes.progress();
                        snapshot.eyeRejected = eyes.rejected();
                        snapshot.running = rawImpl->running.load();
                        snapshot.cameraConnected = cameraHealthy;
                        snapshot.faceFound = detection.found;
                        snapshot.tracking = mode == 1 ? gaze.has_value() : pipelineResult.tracking;
                        snapshot.everTracked = pipelineResult.everTracked;
                        snapshot.reacquiring = pipelineResult.reacquiring;
                        snapshot.headCalibrated = pipelineResult.headCalibrated;
                        snapshot.status = status;
                        if (cameraHealthy) {
                            snapshot.lastError.clear();
                        }
                        snapshot.outputStatus = outputStatus;
                        snapshot.detection = detection;
                        snapshot.rawPose = rawPose;
                        snapshot.pose = pipelineResult.pose;
                        snapshot.reprojectionErrorPx = estimate.reprojectionErrorPx;
                        snapshot.metrics.captureFps = rawImpl->captureFps.load();
                        snapshot.metrics.processingFps = processingFps;
                        snapshot.metrics.inferenceMs = averageInferenceMs;
                        snapshot.metrics.processingMs = averageProcessingMs;
                        snapshot.metrics.endToEndLatencyMs = averageLatencyMs;
                        snapshot.metrics.capturedFrames = rawImpl->capturedFrames.load();
                        snapshot.metrics.processedFrames = processedFrames;
                        snapshot.metrics.droppedFrames = rawImpl->droppedFrames.load();
                        snapshot.preview = std::move(preview);
                        snapshot.sequence = processedFrames;
                        snapshot.recenterCount = recenterApplications;
                    }
                }
                if (udpPtr) {
                    if (everSentOutput) udpPtr->send({});
                    udpPtr->close();
                }
            });
    } catch (const std::exception& exception) {
        impl.running = false;
        impl.stopRequested = true;
        impl.pendingCondition.notify_all();
        if (impl.captureThread.joinable()) {
            impl.captureThread.join();
        }
        if (impl.processThread.joinable()) {
            impl.processThread.join();
        }
        if (error) {
            *error = std::string("Could not start tracking threads: ") + exception.what();
        }
        return false;
    }

    return true;
}

void TrackingEngine::stop() {
    if (!impl_) {
        return;
    }
    auto& impl = *impl_;
    impl.running = false;
    impl.stopRequested = true;
    impl.pendingCondition.notify_all();
    if (impl.captureThread.joinable()) {
        impl.captureThread.join();
    }
    if (impl.processThread.joinable()) {
        impl.processThread.join();
    }
    impl.clearPending();
    {
        std::lock_guard<std::mutex> lock(impl.snapshotMutex);
        impl.snapshot.running = false;
        impl.snapshot.cameraConnected = false;
        impl.snapshot.faceFound = false;
        impl.snapshot.tracking = false;
        impl.snapshot.reacquiring = false;
        impl.snapshot.status = "Stopped";
        impl.snapshot.metrics.captureFps = 0.0;
        impl.snapshot.metrics.processingFps = 0.0;
        impl.snapshot.preview.release();
        ++impl.snapshot.sequence;
    }
}

bool TrackingEngine::isRunning() const {
    return impl_ && impl_->running.load();
}

EngineSnapshot TrackingEngine::snapshot() const {
    if (!impl_) {
        return {};
    }
    std::lock_guard<std::mutex> lock(impl_->snapshotMutex);
    return impl_->snapshot;
}

void TrackingEngine::updateOutput(OutputProtocol protocol, std::uint16_t port) {
    impl_->destination = protocol == OutputProtocol::SharedMemory ? -1 :
        (protocol == OutputProtocol::OpenTrackUdp ? port : 0);
}

void TrackingEngine::updateSettings(const HeadTrackingSettings& settings) {
    if (!impl_) {
        return;
    }
    std::lock_guard<std::mutex> lock(impl_->settingsMutex);
    impl_->desiredSettings = settings;
    impl_->settingsDirty = true;
}

void TrackingEngine::updatePreviewOptions(bool drawLandmarks, bool mirrorPreview) {
    if (!impl_) {
        return;
    }
    impl_->drawLandmarks = drawLandmarks;
    impl_->mirrorPreview = mirrorPreview;
}

void TrackingEngine::captureEyes() { impl_->eyeCommand = 1; }
void TrackingEngine::resetEyes() {
    impl_->eyeMode = 0;
    impl_->eyeCommand = 2;
}
void TrackingEngine::setPaused(bool paused) { impl_->paused = paused; }
void TrackingEngine::setEyeMode(int mode) { impl_->eyeMode = std::clamp(mode, 0, 2); }

void TrackingEngine::requestRecenter() {
    if (impl_) {
        impl_->recenterRequested = true;
    }
}

}  // namespace drivesight::vision
