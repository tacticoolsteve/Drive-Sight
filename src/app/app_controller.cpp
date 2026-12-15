#include "app_controller.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <array>
#include <thread>
#include <QFile>
#include <QStandardPaths>
#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#endif
#include <QSettings>
#include <QStringList>
#include <QUrl>

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>
#include <string>

namespace {

QString listenerStatus(int port) {
#ifdef _WIN32
    DWORD size = 0;
    if (GetExtendedUdpTable(nullptr, &size, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0)
        != ERROR_INSUFFICIENT_BUFFER) return QString("Check OpenTrack preview manually • UDP %1").arg(port);
    std::vector<unsigned char> buffer(size);
    if (GetExtendedUdpTable(buffer.data(), &size, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0)
        != NO_ERROR) return QString("Check OpenTrack preview manually • UDP %1").arg(port);
    const auto table = reinterpret_cast<const MIB_UDPTABLE_OWNER_PID*>(buffer.data());
    bool found = false;
    for (DWORD i = 0; i < table->dwNumEntries; ++i) {
        const auto& row = table->table[i];
        if (ntohs(static_cast<u_short>(row.dwLocalPort)) != port ||
            (row.dwLocalAddr != INADDR_ANY && row.dwLocalAddr != htonl(INADDR_LOOPBACK))) continue;
        found = true;
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, row.dwOwningPid);
        if (!process) continue;
        WCHAR path[1024];
        DWORD length = 1024;
        const bool match = QueryFullProcessImageNameW(process, 0, path, &length) &&
            QString::fromWCharArray(path).endsWith("\\opentrack.exe", Qt::CaseInsensitive);
        CloseHandle(process);
        if (match) return QString("OpenTrack listening on UDP %1").arg(port);
    }
    return QString(found ? "UDP %1 in use • OpenTrack unconfirmed" : "No listener on UDP %1 • Start OpenTrack").arg(port);
#else
    return QString("Check OpenTrack UDP input on %1").arg(port);
#endif
}

constexpr int kPreviewMaxWidth = 960;

QString formatNumber(double value, int precision = 2) {
    return QString::number(value, 'f', precision);
}

}  // namespace

AppController::AppController(QObject* parent) : QObject(parent) {
    engine_ = std::make_shared<drivesight::vision::TrackingEngine>();
    loadSettings();
    refreshCamerasInternal();

    pollTimer_.setInterval(33);
    connect(&pollTimer_, &QTimer::timeout, this, &AppController::pollEngine);
    pollTimer_.start();
}

AppController::~AppController() {
    tracking_ = false;
    pollTimer_.stop();
    if (transition_.valid()) {
        abandoned_->store(true);
        transition_.wait_for(std::chrono::milliseconds(500));
    } else if (engine_->isRunning()) {
        auto stop = std::packaged_task<void()>([engine = engine_] { engine->stop(); });
        auto done = stop.get_future();
        std::thread(std::move(stop)).detach();
        done.wait_for(std::chrono::milliseconds(800));
    }
}

QString AppController::version() const {
    return QCoreApplication::applicationVersion();
}

QStringList AppController::resolutionLabels() const {
    return {QStringLiteral("1280 x 720  (720p)"), QStringLiteral("1920 x 1080  (1080p)")};
}

QStringList AppController::fpsLabels() const {
    return {QStringLiteral("30 FPS"), QStringLiteral("60 FPS")};
}

bool AppController::hasCamera() const {
    return !cameraDevices_.empty() && cameraSelection_ >= 0 &&
           cameraSelection_ < static_cast<int>(cameraDevices_.size());
}

int AppController::cameraIndex() const {
    if (!hasCamera()) {
        return -1;
    }
    return cameraDevices_[static_cast<std::size_t>(cameraSelection_)].index;
}

drivesight::CameraFormat AppController::requestedFormat() const {
    drivesight::CameraFormat format;
    static constexpr int widths[] = {1280, 1920};
    static constexpr int heights[] = {720, 1080};
    static constexpr double fpsValues[] = {30.0, 60.0};
    const int resolution = std::clamp(resolutionIndex_, 0, 1);
    const int fps = std::clamp(fpsIndex_, 0, 1);
    format.width = widths[resolution];
    format.height = heights[resolution];
    format.fps = fpsValues[fps];
    return format;
}

QString AppController::resolveModelPath() const {
    return QDir(QCoreApplication::applicationDirPath()).filePath(
        QStringLiteral("assets/models/face_detection_yunet_2023mar.onnx"));
}

void AppController::loadSettings() {
    QSettings settings;
    eyeSource_ = std::clamp(settings.value("eyes/source", 0).toInt(), 0, 2);
    savedCameraIndex_ = std::max(0, settings.value(QStringLiteral("camera/deviceIndex"), 0).toInt());
    resolutionIndex_ = std::clamp(settings.value(QStringLiteral("camera/resolutionIndex"), 0).toInt(), 0, 1);
    fpsIndex_ = std::clamp(settings.value(QStringLiteral("camera/fpsIndex"), 0).toInt(), 0, 1);
    landmarksVisible_ = settings.value(QStringLiteral("preview/landmarks"), true).toBool();
    mirrorPreview_ = settings.value(QStringLiteral("preview/mirror"), true).toBool();

    outputPort_ = std::clamp(settings.value(QStringLiteral("output/port"), 4242).toInt(), 1, 65535);

    gaze_.horizontal = std::clamp(settings.value("gaze/horizontal", gaze_.horizontal).toDouble(), 2.0, 40.0);
    gaze_.vertical = std::clamp(settings.value("gaze/vertical", gaze_.vertical).toDouble(), 1.0, 25.0);
    gaze_.smoothing = std::clamp(settings.value("gaze/smoothing", gaze_.smoothing).toDouble(), 0.0, 1.0);
    gaze_.deadzone = std::clamp(settings.value("gaze/deadzone", gaze_.deadzone).toDouble(), 0.0, 0.5);
    gaze_.invertHorizontal = settings.value("gaze/invertHorizontal", gaze_.invertHorizontal).toBool();
    gaze_.invertVertical = settings.value("gaze/invertVertical", gaze_.invertVertical).toBool();
}

void AppController::configureTruck() {
    const auto documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QDir dest(documents + "/opentrack-2.3");
    const auto path = dest.filePath("Drive-Sight Eyes.ini");
    const QByteArray profile = "[opentrack-ui]\ncenter-at-startup=false\ncentering-mode=0\nauto-center=false\n"
                               "[modules]\ntracker-dll=udp\nprotocol-dll=freetrack\n"
                               "[udp-tracker]\nport=4242\n[proto-freetrack]\nused-interfaces=0\n";
    QFile file(path);
    if (file.exists()) {
        setupMessage_ = "Existing profile kept. Confirm its UDP input matches the port above.";
    } else if (documents.isEmpty() || !dest.mkpath(".") || !file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        setupMessage_ = "Cannot create profile. Check the OpenTrack setup steps above.";
    } else if (auto data = QByteArray(profile).replace("port=4242", "port=" + QByteArray::number(outputPort_));
               file.write(data) != data.size() || !file.flush()) {
        file.remove();
        setupMessage_ = "Could not save the profile. Configure OpenTrack manually.";
    } else {
        setupMessage_ = "Profile created. Reopen OpenTrack and select Drive-Sight Eyes.ini.";
    }
    listenerClock_.invalidate();
    emit stateChanged();
}

void AppController::tune(const QString& field, double value) {
    if (!std::isfinite(value)) return;
    if (field == "horizontal") gaze_.horizontal = value = std::clamp(value, 2.0, 40.0);
    else if (field == "vertical") gaze_.vertical = value = std::clamp(value, 1.0, 25.0);
    else if (field == "smoothing") gaze_.smoothing = value = std::clamp(value, 0.0, 1.0);
    else if (field == "deadzone") gaze_.deadzone = value = std::clamp(value, 0.0, 0.5);
    else if (field == "invertHorizontal") gaze_.invertHorizontal = value != 0;
    else if (field == "invertVertical") gaze_.invertVertical = value != 0;
    else return;
    QSettings().setValue("gaze/" + field, value);
    engine_->updateSettings(gaze_);
    emit settingsChanged();
}

void AppController::resetTuning() {
    QSettings().remove("gaze");
    gaze_ = {};
    engine_->updateSettings(gaze_);
    emit settingsChanged();
}

void AppController::refreshCamerasInternal() {
    cameraDevices_ = drivesight::vision::TrackingEngine::enumerateCameras();
    cameras_.clear();
    for (const auto& device : cameraDevices_) {
        cameras_.push_back(QStringLiteral("%1  [device %2]")
                               .arg(QString::fromStdString(device.name))
                               .arg(device.index));
    }

    if (cameraDevices_.empty()) {
        cameraSelection_ = -1;
        actualFormatText_ = "No camera";
        cameraBackend_ = "Not connected";
        return;
    }

    cameraSelection_ = 0;
    if (!QSettings().contains("camera/deviceIndex")) {
        for (const auto& device : cameraDevices_) {
            if (QString::fromStdString(device.name).contains("webcam", Qt::CaseInsensitive)) {
                savedCameraIndex_ = device.index;
                break;
            }
        }
    }
    for (std::size_t i = 0; i < cameraDevices_.size(); ++i) {
        if (cameraDevices_[i].index == savedCameraIndex_) {
            cameraSelection_ = static_cast<int>(i);
            break;
        }
    }
}

void AppController::refreshCameras() {
    if (tracking_) {
        stopTracking();
    }
    refreshCamerasInternal();
    emit stateChanged();
    emit settingsChanged();
}

void AppController::setEyeSource(int source) {
    if (source < 0 || source > 2 || source == eyeSource_ || calibrating_) return;
    eyeSource_ = source;
    QSettings().setValue("eyes/source", source);
    restartIfTracking();
    emit settingsChanged();
}

void AppController::setCameraSelection(int selection) {
    if (selection < 0 || selection >= static_cast<int>(cameraDevices_.size()) || selection == cameraSelection_) {
        return;
    }
    cameraSelection_ = selection;
    savedCameraIndex_ = cameraDevices_[static_cast<std::size_t>(selection)].index;
    QSettings settings;
    settings.setValue(QStringLiteral("camera/deviceIndex"), savedCameraIndex_);
    emit settingsChanged();
    restartIfTracking();
}

void AppController::setResolutionIndex(int index) {
    index = std::clamp(index, 0, 1);
    if (index == resolutionIndex_) {
        return;
    }
    resolutionIndex_ = index;
    QSettings().setValue(QStringLiteral("camera/resolutionIndex"), resolutionIndex_);
    emit settingsChanged();
    restartIfTracking();
}

void AppController::setFpsIndex(int index) {
    index = std::clamp(index, 0, 1);
    if (index == fpsIndex_) {
        return;
    }
    fpsIndex_ = index;
    QSettings().setValue(QStringLiteral("camera/fpsIndex"), fpsIndex_);
    emit settingsChanged();
    restartIfTracking();
}

void AppController::setLandmarksVisible(bool visible) {
    if (visible == landmarksVisible_) {
        return;
    }
    landmarksVisible_ = visible;
    QSettings().setValue(QStringLiteral("preview/landmarks"), landmarksVisible_);
    if (engine_) {
        engine_->updatePreviewOptions(landmarksVisible_, mirrorPreview_);
    }
    emit settingsChanged();
}

void AppController::setMirrorPreview(bool mirror) {
    if (mirror == mirrorPreview_) {
        return;
    }
    mirrorPreview_ = mirror;
    QSettings().setValue(QStringLiteral("preview/mirror"), mirrorPreview_);
    if (engine_) {
        engine_->updatePreviewOptions(landmarksVisible_, mirrorPreview_);
    }
    emit settingsChanged();
}

void AppController::setOutputPort(int port) {
    port = std::clamp(port, 1, 65535);
    if (port == outputPort_) {
        return;
    }
    outputPort_ = port;
    QSettings().setValue(QStringLiteral("output/port"), outputPort_);
    emit settingsChanged();
    listenerClock_.invalidate();
    setupMessage_.clear();
    engine_->updateOutput(static_cast<std::uint16_t>(outputPort_));
    emit stateChanged();
}

drivesight::vision::EngineOptions AppController::buildEngineOptions() const {
    drivesight::vision::EngineOptions options;
    options.source = static_cast<drivesight::vision::EyeSource>(eyeSource_);
    options.cameraIndex = cameraIndex();
    if (hasCamera()) options.cameraId = cameraDevices_[cameraSelection_].deviceId;
    options.format = requestedFormat();
    if (!calibrationKey_.isEmpty()) {
        const auto points = QSettings().value(calibrationKey_).toList();
        if (points.size() == 10) {
            for (int i = 0; i < 5; ++i)
                options.calibration[i] = {points[2*i].toDouble(), points[2*i+1].toDouble()};
        }
    }
    options.modelPath = resolveModelPath().toStdString();
    options.faceScoreThreshold = 0.6f;
    options.drawLandmarks = landmarksVisible_;
    options.mirrorPreview = mirrorPreview_;
    options.outputHost = "127.0.0.1";
    options.outputPort = static_cast<std::uint16_t>(outputPort_);
    options.gazeSettings = gaze_;
    return options;
}

void AppController::startTracking() {
    if (tracking_) {
        return;
    }
    if (!hasCamera()) {
        lastError_ = QStringLiteral("No camera detected. Connect a webcam and refresh the camera list.");
        status_ = QStringLiteral("No camera available");
        emit stateChanged();
        return;
    }

    lastError_.clear();
    calibrationMessage_.clear();
    recenterPending_ = false;
    lastSnapshotSequence_ = 0;
    resetLiveReadings();
    emit snapshotChanged();

    const auto device = QString::fromStdWString(cameraDevices_[cameraSelection_].deviceId);
    calibrationKey_ = device.isEmpty() ? QString{} : QString("eyes/%1/%2")
        .arg(QString::fromLatin1(QCryptographicHash::hash(device.toUtf8(), QCryptographicHash::Sha256).toHex()))
        .arg(resolutionIndex_);
    if (!calibrationKey_.isEmpty() && eyeSource_)
        calibrationKey_ += eyeSource_ == 1 ? "-left" : "-right";
    tracking_ = true;
    startupClock_.start();
    synchronizeEngine();
    status_ = QStringLiteral("Starting camera");
    emit stateChanged();
}

void AppController::synchronizeEngine() {
    // Serialize start, stop and camera changes. While a driver is busy,
    // coalesce requests and apply the latest desired state on completion.
    if (transition_.valid()) {
        pendingTransition_ = true;
        return;
    }
    pendingTransition_ = false;
    const auto options = buildEngineOptions();
    operationClock_.start();
    abandoned_ = std::make_shared<std::atomic_bool>(false);
    std::packaged_task<QString()> operation(
        [engine = engine_, start = tracking_, options, cancelled = abandoned_]() -> QString {
            try {
                if (!start) {
                    engine->stop();
                    return {};
                }
                std::string error;
                auto initial = options;
                initial.outputPort = 0;
                if (!engine->start(initial, &error)) return QString::fromStdString(error);
                if (cancelled->load()) engine->stop();
                return {};
            } catch (const std::exception& e) {
                return QString::fromUtf8(e.what());
            }
        });
    transition_ = operation.get_future();
    std::thread(std::move(operation)).detach();
}

void AppController::shortcut(int action) {
    if (action == 0) { tracking_ ? stopTracking() : startTracking(); return; }
    if (!tracking_) return;
    if (action == 2) { recenter(); return; }
    if (action == 1) {
        paused_ = !paused_;
        engine_->setPaused(paused_);
        emit stateChanged();
    }
}

void AppController::captureEyes() {
    if (tracking_ && calibrating_ && eyesVisible_ && !collectingEyes_) engine_->captureEyes();
}

void AppController::beginCalibration() {
    if (!tracking_ || !cameraConnected_ || calibrating_) return;
    recenterPending_ = false;
    calibrationMessage_.clear();
    engine_->beginCalibration();
    emit stateChanged();
}

void AppController::cancelCalibration() {
    if (tracking_) engine_->cancelCalibration();
}

void AppController::stopTracking() {
    if (!tracking_ && (!engine_ || !engine_->isRunning())) {
        return;
    }
    tracking_ = false;
    startupClock_.invalidate();
    if (transition_.valid()) abandoned_->store(true);
    synchronizeEngine();
    resetLiveReadings();
    status_ = QStringLiteral("Stopped");
    lastError_.clear();
    calibrationMessage_.clear();
    recenterPending_ = false;
    actualFormatText_ = QStringLiteral("No camera");
    cameraBackend_ = QStringLiteral("Not connected");
    outputStatus_ = "Stopped";
    {
        std::lock_guard<std::mutex> lock(previewMutex_);
        previewImage_ = {};
    }
    hasPreview_ = false;
    ++previewRevision_;
    emit previewChanged();
    emit snapshotChanged();
    emit stateChanged();
}

void AppController::resetLiveReadings() {
    paused_ = false;
    eyeStep_ = eyeProgress_ = 0;
    collectingEyes_ = eyesVisible_ = eyeRejected_ = calibrating_ = false;
    sentPackets_ = 0;
    cameraConnected_ = faceFound_ = false;
    yawDeg_ = pitchDeg_ = 0.0;
    captureFps_ = processingFps_ = 0.0;
    inferenceMs_ = processingMs_ = latencyMs_ = 0.0;
    droppedFrames_ = capturedFrames_ = processedFrames_ = 0.0;
}

void AppController::restartIfTracking() {
    if (!tracking_) {
        return;
    }
    stopTracking();
    startTracking();
}

void AppController::recenter() {
    if (!tracking_ || eyeStep_ != 5 || calibrating_) {
        calibrationMessage_ = "Calibrate your eyes first.";
        emit stateChanged();
        return;
    }
    recenterPending_ = true;
    recenterBaseline_ = 0;
    // Read the current baseline so the completion signal is unambiguous.
    if (engine_) {
        const auto snapshot = engine_->snapshot();
        recenterBaseline_ = snapshot.recenterCount;
        engine_->requestRecenter();
    }
    calibrationMessage_ = QStringLiteral("Look at the center and hold still.");
    emit stateChanged();
}

void AppController::pollEngine() {
    if (!listenerClock_.isValid() || listenerClock_.elapsed() >= 1500) {
        listenerClock_.start();
        const auto message = listenerStatus(outputPort_);
        listener_ = message.startsWith("OpenTrack listening");
        if (bridgeMessage_ != message) {
            bridgeMessage_ = message;
            emit stateChanged();
        }
    }
    const bool busy = transition_.valid() &&
        transition_.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
    if ((busy && operationClock_.elapsed() > 12000) ||
        (tracking_ && startupClock_.isValid() && startupClock_.elapsed() > 15000)) {
        if (transition_.valid()) {
            abandoned_->store(true);
            transition_ = {};
            pendingTransition_ = false;
            engine_ = std::make_shared<drivesight::vision::TrackingEngine>();
        } else {
            tracking_ = false;
            synchronizeEngine();
        }
        tracking_ = false;
        startupClock_.invalidate();
        resetLiveReadings();
        status_ = "Camera timed out";
        lastError_ = "Close other camera apps, check desktop camera access, then retry at 720p / 30 FPS.";
        emit stateChanged();
        emit snapshotChanged();
        return;
    }
    if (transition_.valid()) {
        if (transition_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        const auto error = transition_.get();
        if (pendingTransition_) {
            synchronizeEngine();
            return;
        }
        if (!error.isEmpty()) {
            tracking_ = false;
            status_ = "Could not initialize tracking";
            lastError_ = error;
            emit stateChanged();
            return;
        }
        if (tracking_) {
            const auto current = buildEngineOptions();
            engine_->setPaused(paused_);
            engine_->updateOutput(current.outputPort);
            engine_->updateSettings(gaze_);
            engine_->updatePreviewOptions(landmarksVisible_, mirrorPreview_);
            if (recenterPending_) {
                recenterBaseline_ = 0;
                engine_->requestRecenter();
            }
        }
    }
    if (!tracking_ || !engine_) {
        return;
    }
    const drivesight::vision::EngineSnapshot snapshot = engine_->snapshot();
    if (snapshot.sequence > 0) startupClock_.invalidate();
    bool stateChangedFlag = false;

    const QString nextStatus = QString::fromStdString(snapshot.status);
    if (nextStatus != status_) {
        status_ = nextStatus;
        stateChangedFlag = true;
    }
    const QString nextError = QString::fromStdString(snapshot.lastError);
    if (nextError != lastError_) {
        lastError_ = nextError;
        stateChangedFlag = true;
    }
    if (snapshot.cameraConnected != cameraConnected_) {
        cameraConnected_ = snapshot.cameraConnected;
        stateChangedFlag = true;
    }
    if (recenterPending_ && snapshot.recenterCount > recenterBaseline_) {
        recenterPending_ = false;
        calibrationMessage_ = QStringLiteral("Tracking centered.");
        stateChangedFlag = true;
    }
    calibrating_ = snapshot.calibrating;
    eyesVisible_ = snapshot.eyesVisible;
    if (snapshot.eyeStep == 5 && eyeStep_ != 5) {
        if (!calibrationKey_.isEmpty()) {
            QVariantList points;
            for (auto p : snapshot.calibration) points << p.x << p.y;
            QSettings().setValue(calibrationKey_, points);
        }
        calibrationMessage_ = "Calibration ready.";
        stateChangedFlag = true;
    }
    eyeStep_ = snapshot.eyeStep;
    collectingEyes_ = snapshot.collectingEyes;
    eyeRejected_ = snapshot.eyeRejected;
    eyeProgress_ = snapshot.eyeProgress;
    sentPackets_ = static_cast<double>(snapshot.sentPackets);
    faceFound_ = snapshot.faceFound;
    yawDeg_ = snapshot.pose.yawDeg;
    pitchDeg_ = snapshot.pose.pitchDeg;
    captureFps_ = snapshot.metrics.captureFps;
    processingFps_ = snapshot.metrics.processingFps;
    inferenceMs_ = snapshot.metrics.inferenceMs;
    processingMs_ = snapshot.metrics.processingMs;
    latencyMs_ = snapshot.metrics.endToEndLatencyMs;
    droppedFrames_ = static_cast<double>(snapshot.metrics.droppedFrames);
    capturedFrames_ = static_cast<double>(snapshot.metrics.capturedFrames);
    processedFrames_ = static_cast<double>(snapshot.metrics.processedFrames);

    const QString nextFormat = snapshot.actualFormat.width > 0
                                   ? QStringLiteral("%1 x %2 @ %3 FPS (requested %4 x %5 @ %6 FPS)")
                                         .arg(snapshot.actualFormat.width)
                                         .arg(snapshot.actualFormat.height)
                                         .arg(formatNumber(snapshot.actualFormat.fps, 0))
                                         .arg(requestedFormat().width)
                                         .arg(requestedFormat().height)
                                         .arg(formatNumber(requestedFormat().fps, 0))
                                   : QStringLiteral("Waiting for frames");
    if (nextFormat != actualFormatText_) {
        actualFormatText_ = nextFormat;
        stateChangedFlag = true;
    }
    const QString nextCameraBackend = QString::fromStdString(snapshot.cameraBackend);
    if (nextCameraBackend != cameraBackend_) {
        cameraBackend_ = nextCameraBackend;
        stateChangedFlag = true;
    }
    const QString nextBackend = QString::fromStdString(snapshot.backend);
    if (nextBackend != backendInfo_) {
        backendInfo_ = nextBackend;
        stateChangedFlag = true;
    }
    const QString nextOutputStatus = QString::fromStdString(snapshot.outputStatus);
    if (nextOutputStatus != outputStatus_) {
        outputStatus_ = nextOutputStatus;
        stateChangedFlag = true;
    }

    bool previewUpdated = false;
    if (!cameraConnected_ && hasPreview_) {
        std::lock_guard<std::mutex> lock(previewMutex_);
        previewImage_ = {};
        hasPreview_ = false;
        ++previewRevision_;
        previewUpdated = true;
    }
    if (cameraConnected_ && !snapshot.preview.empty() && snapshot.sequence != lastSnapshotSequence_) {
        cv::Mat frame = snapshot.preview;
        if (frame.cols > kPreviewMaxWidth) {
            const double scale = static_cast<double>(kPreviewMaxWidth) / static_cast<double>(frame.cols);
            cv::Mat resized;
            cv::resize(frame, resized, cv::Size(), scale, scale, cv::INTER_AREA);
            frame = resized;
        }
        const QImage borrowed(frame.data, frame.cols, frame.rows,
                              static_cast<int>(frame.step), QImage::Format_BGR888);
        const QImage owned = borrowed.copy();
        {
            std::lock_guard<std::mutex> lock(previewMutex_);
            previewImage_ = owned;
        }
        hasPreview_ = true;
        ++previewRevision_;
        previewUpdated = true;
    }

    if (stateChangedFlag || snapshot.sequence != lastSnapshotSequence_) {
        lastSnapshotSequence_ = snapshot.sequence;
        emit snapshotChanged();
    }
    if (previewUpdated) {
        emit previewChanged();
    }
    if (stateChangedFlag) {
        emit stateChanged();
    }
}

QImage AppController::previewImage() const {
    std::lock_guard<std::mutex> lock(previewMutex_);
    return previewImage_;
}
