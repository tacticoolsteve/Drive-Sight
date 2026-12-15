#include "drivesight/vision/tracking_engine.hpp"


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

void drawTrackingOverlay(cv::Mat& image, const FaceDetection& detection, EyeSource source) {
    if (!detection.found || image.empty()) return;
    const auto& eyes = detection.landmarks;
    const double span = std::hypot(eyes[0].x - eyes[1].x, eyes[0].y - eyes[1].y);
    for (int i = 0; i < 2; ++i) {
        if (!useEye(source, i)) continue;
        const cv::Point center(cvRound(eyes[i].x), cvRound(eyes[i].y));
        cv::ellipse(image, center, {cvRound(span * .23), cvRound(span * .12)},
                    0, 0, 360, cv::Scalar(209, 230, 90), 2, cv::LINE_AA);
    }
}

}  // namespace

struct TrackingEngine::Impl {
    // Zero disables output while camera startup is pending.
    std::atomic<int> destination{0};
    std::atomic<int> eyeCommand{0};
    std::atomic<bool> paused{false};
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
    GazeSettings desiredSettings;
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

    auto& impl = *impl_;
    updateOutput(options.outputPort);
    impl.epoch = Clock::now();
    impl.eyeCommand = 0;
    impl.paused = false;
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
        impl.desiredSettings = options.gazeSettings;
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
        impl.snapshot.outputStatus = "Waiting for camera";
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
                        rawImpl->snapshot.pose = {};
                        rawImpl->snapshot.outputStatus = "Camera unavailable";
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
             options]() mutable {
                UdpOutput udp;
                int activePort = 0;
                std::uint64_t sentPackets = 0;
                GazeTracker tracker;
                tracker.settings = options.gazeSettings;
                auto& eyes = tracker.calibration;
                EyeTargets saved = options.calibration;
                eyes.restore(saved);
                bool calibrating = false;
                double resumeAfter = 0;
                std::uint64_t processedFrames = 0;
                auto fpsWindowStart = Clock::now();
                int fpsWindowFrames = 0;
                double processingFps = 0.0;
                double averageInferenceMs = 0.0;
                double averageProcessingMs = 0.0;
                double averageLatencyMs = 0.0;
                bool everSentOutput = false;


                while (true) {
                    cv::Mat frame;
                    double captureMs = 0.0;
                    {
                        std::unique_lock<std::mutex> lock(rawImpl->pendingMutex);
                        rawImpl->pendingCondition.wait_for(lock, std::chrono::milliseconds(400), [&rawImpl]() {
                            return rawImpl->stopRequested.load() || rawImpl->hasPendingFrame;
                        });
                        if (rawImpl->stopRequested.load()) break;
                        if (!rawImpl->hasPendingFrame) {
                            lock.unlock();
                            if (everSentOutput && udp.isOpen()) udp.send({});
                            everSentOutput = false;
                            const bool wasCentering = tracker.centering();
                            tracker.resetMotion();
                            if (wasCentering) tracker.requestCenter();
                            std::lock_guard<std::mutex> guard(rawImpl->snapshotMutex);
                            rawImpl->snapshot.pose = {};
                            rawImpl->snapshot.tracking = false;
                            rawImpl->snapshot.metrics.processingFps = 0;
                            rawImpl->snapshot.metrics.captureFps = 0;
                            rawImpl->snapshot.eyesVisible = false;
                            rawImpl->snapshot.faceFound = false;
                            rawImpl->snapshot.cameraConnected = false;
                            rawImpl->snapshot.outputStatus = "Waiting for frames";
                            rawImpl->snapshot.status = "Waiting for camera";
                            continue;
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
                            tracker.settings = rawImpl->desiredSettings;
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
                    const auto sample = measureEyes(frame, detection, options.source);
                    if (!rawImpl->captureHealthy.load()) continue;
                    const int command = rawImpl->eyeCommand.exchange(0);
                    switch (command) {
                        case 1: if (calibrating) eyes.capture(); break;
                        case 2: // Begin a draft without overwriting the last successful calibration.
                        case 3: // Cancel and reinstate the saved targets.
                            tracker.resetMotion();
                            eyes.reset();
                            calibrating = command == 2;
                            if (!calibrating) eyes.restore(saved);
                            break;
                    }
                    if (rawImpl->recenterRequested.exchange(false)) tracker.requestCenter();
                    auto output = tracker.process(sample, captureMs);
                    if (calibrating && eyes.step() == 5) {
                        saved = eyes.targets();
                        calibrating = false;
                        resumeAfter = captureMs + 850;
                    }
                    const int port = rawImpl->destination.load();
                    const bool paused = rawImpl->paused.load();
                    if (port != activePort) {
                        if (everSentOutput && udp.isOpen()) udp.send({});
                        udp.close();
                        activePort = port;
                        everSentOutput = false;
                        sentPackets = 0;
                        if (port) udp.open(options.outputHost, static_cast<std::uint16_t>(port));
                    }
                    const bool ready = eyes.step() == 5 && captureMs >= resumeAfter;
                    if (!ready || paused) {
                        output = {};
                        if (everSentOutput && udp.isOpen()) udp.send({});
                        everSentOutput = false;
                    } else if (udp.isOpen() && udp.send(output)) {
                        everSentOutput = true;
                        ++sentPackets;
                    }

                    cv::Mat preview = std::move(frame);
                    if (rawImpl->drawLandmarks.load()) {
                        drawTrackingOverlay(preview, detection, options.source);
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
                    const std::string status = !detection.found ? "No face in view" :
                        !sample ? "Waiting for eye signal" : calibrating ? "Calibrating" :
                        !ready ? (eyes.step() == 5 ? "Return to center" : "Ready to calibrate") :
                        tracker.centering() ? "Centering" : paused ? "Output paused" : "Tracking gaze";
                    const std::string outputStatus = !udp.lastError().empty() ? udp.lastError() :
                        paused ? "Paused" : !ready ? "Waiting for calibration" :
                        everSentOutput ? "Sending UDP" : "Waiting for output";

                    {
                        std::lock_guard<std::mutex> lock(rawImpl->snapshotMutex);
                        EngineSnapshot& snapshot = rawImpl->snapshot;
                        if (!rawImpl->captureHealthy.load()) continue;
                        snapshot.eyesVisible = sample.has_value();
                        snapshot.calibrating = calibrating;
                        snapshot.calibration = eyes.targets();
                        snapshot.collectingEyes = eyes.collecting();
                        snapshot.eyeStep = eyes.step();
                        snapshot.sentPackets = sentPackets;
                        snapshot.eyeProgress = eyes.progress();
                        snapshot.eyeRejected = eyes.rejected();
                        snapshot.running = rawImpl->running.load();
                        snapshot.cameraConnected = cameraHealthy;
                        snapshot.faceFound = detection.found;
                        snapshot.tracking = ready && sample.has_value();
                        snapshot.status = status;
                        if (cameraHealthy) {
                            snapshot.lastError.clear();
                        }
                        snapshot.outputStatus = outputStatus;
                        snapshot.detection = detection;
                        snapshot.pose = output;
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
                        snapshot.recenterCount = tracker.centerCount();
                    }
                }
                if (everSentOutput && udp.isOpen()) udp.send({});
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

void TrackingEngine::updateOutput(std::uint16_t port) {
    impl_->destination = port;
}

void TrackingEngine::updateSettings(const GazeSettings& settings) {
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
void TrackingEngine::beginCalibration() { impl_->eyeCommand = 2; }
void TrackingEngine::cancelCalibration() { impl_->eyeCommand = 3; }
void TrackingEngine::setPaused(bool paused) { impl_->paused = paused; }

void TrackingEngine::requestRecenter() {
    if (impl_) {
        impl_->recenterRequested = true;
    }
}

}  // namespace drivesight::vision
