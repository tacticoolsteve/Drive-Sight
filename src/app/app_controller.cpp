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
    // Recover an interrupted temporary registration only if no other session owns it.
    if (QSettings().contains("client/backup")) syncClient();
    refreshCamerasInternal();

    pollTimer_.setInterval(33);
    connect(&pollTimer_, &QTimer::timeout, this, &AppController::pollEngine);
    pollTimer_.start();
}

void AppController::useSessionClient() {
    if (clientConflict_) syncClient(true);
}

void AppController::syncClient(bool consent) {
#ifdef _WIN32
    const bool wanted = tracking_ && outputMode_ == "Direct shared memory";
    const QString folder = QDir::toNativeSeparators(QCoreApplication::applicationDirPath() + "/");
    QSettings settings;
    if (!wanted && !clientLease_ && !settings.contains("client/backup")) {
        clientConflict_ = false;
        clientStatus_ = "Start tracking before launching the game";
        return;
    }
    QSettings registry(QStringLiteral("HKEY_CURRENT_USER\\Software\\NaturalPoint\\NATURALPOINT\\NPClient Location"),
                       QSettings::NativeFormat);
    registry.setFallbacksEnabled(false);
    const auto previous = registry.value("Path").toString();
    const auto report = [&](const QString& message, bool conflict = false) {
        clientStatus_ = message;
        clientConflict_ = conflict;
        emit stateChanged();
    };
    if (!wanted) {
        const auto installed = settings.value("client/sessionPath").toString();
        if (!clientLease_) {
            auto recovery = CreateMutexW(nullptr, FALSE, L"Local\\DriveSight.ClientRegistration");
            if (!recovery || GetLastError() == ERROR_ALREADY_EXISTS) {
                if (recovery) CloseHandle(recovery);
                return;
            }
            clientLease_ = recovery;
            priorClient_ = settings.value("client/backup").toString();
        }
        if (clientLease_) {
            if (!installed.isEmpty() && previous == installed) {
                if (priorClient_.isEmpty()) registry.remove("Path");
                else registry.setValue("Path", priorClient_);
                registry.sync();
            }
            if (registry.status() == QSettings::NoError) settings.remove("client");
            CloseHandle(clientLease_);
            clientLease_ = nullptr;
        }
        report(registry.status() == QSettings::NoError ? "Start tracking before launching the game"
                                                      : "Check Windows game client registration");
        return;
    }
    if (clientLease_) return;
    if (!QFile::exists(folder + "NPClient64.dll")) {
        report("NPClient64.dll missing. Reinstall Drive-Sight.");
        return;
    }
    if (!previous.isEmpty() && previous != folder && (!consent || priorClient_ != previous)) {
        priorClient_ = previous;
        report("Another client is registered", true);
        return;
    }
    auto lease = CreateMutexW(nullptr, FALSE, L"Local\\DriveSight.ClientRegistration");
    if (!lease || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (lease) CloseHandle(lease);
        report("Cannot reserve game client. Close other Drive-Sight sessions.");
        return;
    }
    priorClient_ = previous;
    settings.setValue("client/backup", previous);
    settings.setValue("client/sessionPath", folder);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        CloseHandle(lease);
        report("Cannot save the previous game client. Check settings permissions.");
        return;
    }
    registry.setValue("Path", folder);
    registry.sync();
    if (registry.status() != QSettings::NoError || registry.value("Path").toString() != folder) {
        CloseHandle(lease);
        report("Windows denied game client registration");
        return;
    }
    clientLease_ = lease;
    report("Client registered for this session");
#else
    Q_UNUSED(consent)
#endif
}

AppController::~AppController() {
    tracking_ = false;
    syncClient();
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

QString AppController::modelName() const {
    return QStringLiteral("YuNet 2023mar (MIT)");
}

QStringList AppController::resolutionLabels() const {
    return {QStringLiteral("1280 x 720  (720p)"), QStringLiteral("1920 x 1080  (1080p)")};
}

QStringList AppController::fpsLabels() const {
    return {QStringLiteral("30 FPS"), QStringLiteral("60 FPS")};
}

QStringList AppController::outputModes() const {
    QStringList modes{"Off", "OpenTrack UDP"};
#ifdef _WIN32
    modes.append("Direct shared memory");
#endif
    return modes;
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
    profile_ = settings.value("head/profile", "Custom").toString();
    savedCameraIndex_ = std::max(0, settings.value(QStringLiteral("camera/deviceIndex"), 0).toInt());
    resolutionIndex_ = std::clamp(settings.value(QStringLiteral("camera/resolutionIndex"), 0).toInt(), 0, 1);
    fpsIndex_ = std::clamp(settings.value(QStringLiteral("camera/fpsIndex"), 0).toInt(), 0, 1);
    landmarksVisible_ = settings.value(QStringLiteral("preview/landmarks"), true).toBool();
    mirrorPreview_ = settings.value(QStringLiteral("preview/mirror"), true).toBool();

    outputMode_ = settings.value(QStringLiteral("output/mode"), QStringLiteral("Off")).toString();
    if (!outputModes().contains(outputMode_)) {
        outputMode_ = QStringLiteral("Off");
    }
    outputPort_ = std::clamp(settings.value(QStringLiteral("output/port"), 4242).toInt(), 1, 65535);

    headSettings_.smoothing = std::clamp(settings.value(QStringLiteral("head/smoothing"), 0.55).toDouble(), 0.0, 1.0);
    headSettings_.yaw.sensitivity = std::clamp(settings.value(QStringLiteral("head/yawSensitivity"), 1.0).toDouble(), 0.2, 3.0);
    headSettings_.pitch.sensitivity = std::clamp(settings.value(QStringLiteral("head/pitchSensitivity"), 1.0).toDouble(), 0.2, 3.0);
    headSettings_.roll.sensitivity = std::clamp(settings.value(QStringLiteral("head/rollSensitivity"), 1.0).toDouble(), 0.2, 3.0);
    headSettings_.yaw.deadzone = std::clamp(settings.value(QStringLiteral("head/yawDeadzone"), headSettings_.yaw.deadzone).toDouble(), 0.0, 5.0);
    headSettings_.pitch.deadzone = std::clamp(settings.value(QStringLiteral("head/pitchDeadzone"), headSettings_.pitch.deadzone).toDouble(), 0.0, 5.0);
    headSettings_.roll.deadzone = std::clamp(settings.value(QStringLiteral("head/rollDeadzone"), headSettings_.roll.deadzone).toDouble(), 0.0, 5.0);
    headSettings_.yaw.invert = settings.value(QStringLiteral("head/invertYaw"), false).toBool();
    headSettings_.pitch.invert = settings.value(QStringLiteral("head/invertPitch"), false).toBool();
    headSettings_.roll.invert = settings.value(QStringLiteral("head/invertRoll"), false).toBool();
    headSettings_.x.invert = settings.value(QStringLiteral("head/invertX"), false).toBool();
    headSettings_.y.invert = settings.value(QStringLiteral("head/invertY"), false).toBool();
    headSettings_.z.invert = settings.value(QStringLiteral("head/invertZ"), false).toBool();
}

void AppController::configureTruck() {
    setOutputPort(4242);
    setOutputMode("OpenTrack UDP");
    const auto documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QDir dest(documents + "/opentrack-2.3");
    const auto path = dest.filePath("Drive-Sight ATS 3.ini");
    const QByteArray profile = "[opentrack-ui]\ncenter-at-startup=false\ncentering-mode=0\nauto-center=false\n"
                               "[modules]\ntracker-dll=udp\nprotocol-dll=freetrack\n"
                               "[udp-tracker]\nport=4242\n[proto-freetrack]\nused-interfaces=0\n";
    QFile file(path);
    if (file.exists()) {
        setupMessage_ = "Existing Drive-Sight ATS profile kept. Check its UDP input and port.";
    } else if (documents.isEmpty() || !dest.mkpath(".") || !file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        setupMessage_ = "Profile creation failed. Set OpenTrack input to UDP 4242 and output to freetrack 2.0 Enhanced.";
    } else if (file.write(profile) != profile.size() || !file.flush()) {
        file.remove();
        setupMessage_ = "Could not save the profile. Configure OpenTrack manually.";
    } else {
        setupMessage_ = "Profile created. Reopen OpenTrack and select Drive-Sight ATS 3.ini.";
    }
    listenerClock_.invalidate();
    emit stateChanged();
}

void AppController::applyPreset(int preset) {
    if (preset < 0 || preset > 2) return;
    headSettings_ = {};
    headSettings_.yaw.sensitivity = std::array{1.5, 1.25, 1.8}[preset];
    headSettings_.pitch.sensitivity = std::array{0.75, 1.0, 1.3}[preset];
    headSettings_.smoothing = std::array{0.45, 0.65, 0.55}[preset];
    saveHeadSettings();
    profile_ = QStringList{"Racing", "Trucking", "Flight"}.at(preset);
    QSettings().setValue("head/profile", profile_);
    updateEngineHeadSettings();
    emit settingsChanged();
}

void AppController::saveHeadSettings() {
    profile_ = "Custom";
    QSettings().setValue("head/profile", profile_);
    QSettings settings;
    settings.setValue(QStringLiteral("head/smoothing"), headSettings_.smoothing);
    settings.setValue(QStringLiteral("head/yawSensitivity"), headSettings_.yaw.sensitivity);
    settings.setValue(QStringLiteral("head/pitchSensitivity"), headSettings_.pitch.sensitivity);
    settings.setValue(QStringLiteral("head/rollSensitivity"), headSettings_.roll.sensitivity);
    settings.setValue(QStringLiteral("head/yawDeadzone"), headSettings_.yaw.deadzone);
    settings.setValue(QStringLiteral("head/pitchDeadzone"), headSettings_.pitch.deadzone);
    settings.setValue(QStringLiteral("head/rollDeadzone"), headSettings_.roll.deadzone);
    settings.setValue(QStringLiteral("head/invertYaw"), headSettings_.yaw.invert);
    settings.setValue(QStringLiteral("head/invertPitch"), headSettings_.pitch.invert);
    settings.setValue(QStringLiteral("head/invertRoll"), headSettings_.roll.invert);
    settings.setValue(QStringLiteral("head/invertX"), headSettings_.x.invert);
    settings.setValue(QStringLiteral("head/invertY"), headSettings_.y.invert);
    settings.setValue(QStringLiteral("head/invertZ"), headSettings_.z.invert);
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

void AppController::setOutputMode(const QString& mode) {
    if (!outputModes().contains(mode) || mode == outputMode_) {
        return;
    }
    outputMode_ = mode;
    syncClient();
    QSettings().setValue(QStringLiteral("output/mode"), outputMode_);
    emit settingsChanged();
    const auto options = buildEngineOptions();
    engine_->updateOutput(options.outputProtocol, options.outputPort);
}

void AppController::setOutputPort(int port) {
    port = std::clamp(port, 1, 65535);
    if (port == outputPort_) {
        return;
    }
    outputPort_ = port;
    QSettings().setValue(QStringLiteral("output/port"), outputPort_);
    emit settingsChanged();
    const auto options = buildEngineOptions();
    engine_->updateOutput(options.outputProtocol, options.outputPort);
}

void AppController::setSmoothing(double value) {
    value = std::clamp(value, 0.0, 1.0);
    if (std::abs(value - headSettings_.smoothing) < 1e-9) {
        return;
    }
    headSettings_.smoothing = value;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}

void AppController::setYawSensitivity(double value) {
    value = std::clamp(value, 0.2, 3.0);
    if (std::abs(value - headSettings_.yaw.sensitivity) < 1e-9) {
        return;
    }
    headSettings_.yaw.sensitivity = value;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}

void AppController::setPitchSensitivity(double value) {
    value = std::clamp(value, 0.2, 3.0);
    if (std::abs(value - headSettings_.pitch.sensitivity) < 1e-9) {
        return;
    }
    headSettings_.pitch.sensitivity = value;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}

void AppController::setRollSensitivity(double value) {
    value = std::clamp(value, 0.2, 3.0);
    if (std::abs(value - headSettings_.roll.sensitivity) < 1e-9) {
        return;
    }
    headSettings_.roll.sensitivity = value;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}

void AppController::setYawDeadzone(double value) {
    value = std::clamp(value, 0.0, 5.0);
    if (std::abs(value - headSettings_.yaw.deadzone) < 1e-9) {
        return;
    }
    headSettings_.yaw.deadzone = value;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}

void AppController::setPitchDeadzone(double value) {
    value = std::clamp(value, 0.0, 5.0);
    if (std::abs(value - headSettings_.pitch.deadzone) < 1e-9) {
        return;
    }
    headSettings_.pitch.deadzone = value;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}

void AppController::setRollDeadzone(double value) {
    value = std::clamp(value, 0.0, 5.0);
    if (std::abs(value - headSettings_.roll.deadzone) < 1e-9) {
        return;
    }
    headSettings_.roll.deadzone = value;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}

void AppController::setInvertYaw(bool invert) {
    if (invert == headSettings_.yaw.invert) {
        return;
    }
    headSettings_.yaw.invert = invert;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}

void AppController::setInvertPitch(bool invert) {
    if (invert == headSettings_.pitch.invert) {
        return;
    }
    headSettings_.pitch.invert = invert;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}

void AppController::setInvertX(bool value) {
    headSettings_.x.invert = value;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}
void AppController::setInvertY(bool value) {
    headSettings_.y.invert = value;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}
void AppController::setInvertZ(bool value) {
    headSettings_.z.invert = value;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}

void AppController::setInvertRoll(bool invert) {
    if (invert == headSettings_.roll.invert) {
        return;
    }
    headSettings_.roll.invert = invert;
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}

void AppController::updateEngineHeadSettings() {
    if (tracking_ && engine_) {
        engine_->updateSettings(headSettings_);
    }
}

void AppController::resetHeadSettings() {
    headSettings_ = drivesight::HeadTrackingSettings{};
    saveHeadSettings();
    updateEngineHeadSettings();
    emit settingsChanged();
}

drivesight::vision::EngineOptions AppController::buildEngineOptions() const {
    drivesight::vision::EngineOptions options;
    options.cameraIndex = cameraIndex();
    if (hasCamera()) options.cameraId = cameraDevices_[cameraSelection_].deviceId;
    options.format = requestedFormat();
    if (!calibrationKey_.isEmpty()) {
        const auto points = QSettings().value(calibrationKey_).toList();
        if (points.size() == 10) {
            for (int i = 0; i < 5; ++i)
                options.calibration[i] = {points[2*i].toDouble(), points[2*i+1].toDouble()};
            options.eyeMode = std::clamp(QSettings().value("tracking/mode").toInt(), 0, 2);
        }
    }
    options.modelPath = resolveModelPath().toStdString();
    options.horizontalFovDeg = 60.0;
    options.faceScoreThreshold = 0.6f;
    options.drawLandmarks = landmarksVisible_;
    options.mirrorPreview = mirrorPreview_;
    options.outputProtocol = outputMode_ == "Direct shared memory" ? drivesight::OutputProtocol::SharedMemory :
                             outputMode_ == QStringLiteral("OpenTrack UDP")
                                 ? drivesight::OutputProtocol::OpenTrackUdp
                                 : drivesight::OutputProtocol::Off;
    options.outputHost = "127.0.0.1";
    options.outputPort = static_cast<std::uint16_t>(outputPort_);
    options.headSettings = headSettings_;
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

    const auto device = QString::fromStdWString(cameraDevices_[cameraSelection_].deviceId);
    calibrationKey_ = device.isEmpty() ? QString{} : QString("eyes/%1/%2")
        .arg(QString::fromLatin1(QCryptographicHash::hash(device.toUtf8(), QCryptographicHash::Sha256).toHex()))
        .arg(resolutionIndex_);
    tracking_ = true;
    syncClient();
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
                initial.outputProtocol = drivesight::OutputProtocol::Off;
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
        disabledMode_ = -1;
    } else if (action == 3 || action == 4) {
        const int component = action - 3;
        if (component == 1 && eyeStep_ != 5) {
            calibrationMessage_ = "Complete eye calibration before enabling gaze.";
            emit stateChanged();
            return;
        }
        if (disabledMode_ >= 0) {
            paused_ = false;
            disabledMode_ = -1;
            changeEyeMode(component);
        } else if (eyeMode_ == component) {
            disabledMode_ = component;
            paused_ = true;
        } else {
            changeEyeMode(eyeMode_ == 2 ? 1 - component : 2);
        }
    } else return;
    engine_->setPaused(paused_);
    emit stateChanged();
}

void AppController::changeEyeMode(int mode) {
    if (mode < 0 || mode > 2 || (mode && eyeStep_ != 5)) return;
    if (disabledMode_ >= 0) {
        paused_ = false;
        disabledMode_ = -1;
        engine_->setPaused(false);
        emit stateChanged();
    }
    eyeMode_ = mode;
    QSettings().setValue("tracking/mode", mode);
    engine_->setEyeMode(mode);
    emit settingsChanged();
}

void AppController::captureEyes() {
    if (tracking_ && eyesVisible_ && !collectingEyes_) engine_->captureEyes();
}

void AppController::resetEyes() {
    if (!calibrationKey_.isEmpty()) QSettings().remove(calibrationKey_);
    engine_->resetEyes();
    changeEyeMode(0);
}

void AppController::stopTracking() {
    if (!tracking_ && (!engine_ || !engine_->isRunning())) {
        return;
    }
    tracking_ = false;
    syncClient();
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
    outputStatus_ = outputMode_ == QStringLiteral("Off")
                        ? QStringLiteral("Off")
                        : QStringLiteral("Stopped");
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
    disabledMode_ = -1;
    eyeStep_ = eyeMode_ = 0;
    emit settingsChanged();
    collectingEyes_ = eyesVisible_ = eyeRejected_ = false;
    eyeProgress_ = 0;
    sentPackets_ = 0;
    emit settingsChanged();
    cameraConnected_ = false;
    faceFound_ = false;
    headCalibrated_ = false;
    reacquiring_ = false;
    everTracked_ = false;
    confidence_ = 0.0;
    yawDeg_ = pitchDeg_ = rollDeg_ = 0.0;
    xMm_ = yMm_ = zMm_ = 0.0;
    rawYawDeg_ = rawPitchDeg_ = rawRollDeg_ = 0.0;
    rawXMm_ = rawYMm_ = rawZMm_ = 0.0;
    reprojectionErrorPx_ = 0.0;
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
    if (!tracking_) {
        calibrationMessage_ = QStringLiteral("Start tracking before calibrating the neutral position.");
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
    calibrationMessage_ = QStringLiteral("Look straight ahead and hold still. Waiting for tracking...");
    emit stateChanged();
}

void AppController::pollEngine() {
    if (!listenerClock_.isValid() || listenerClock_.elapsed() >= 1500) {
        listenerClock_.start();
        const auto message = outputMode_ == "Off" ? QString("Output disabled") :
            outputMode_ == "Direct shared memory" ? outputStatus_ : listenerStatus(outputPort_);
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
        syncClient();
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
            syncClient();
            status_ = "Could not initialize tracking";
            lastError_ = error;
            emit stateChanged();
            return;
        }
        if (tracking_) {
            const auto current = buildEngineOptions();
            engine_->setPaused(paused_);
            engine_->updateOutput(current.outputProtocol, current.outputPort);
            engine_->updateSettings(headSettings_);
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
    if (!snapshot.detection.found && recenterPending_ && snapshot.status.find("lost") != std::string::npos) {
        calibrationMessage_ = QStringLiteral("Neutral pose not captured: no face is visible.");
    }

    eyesVisible_ = snapshot.eyesVisible;
    if (snapshot.eyeStep == 5 && eyeStep_ != 5) {
        if (!calibrationKey_.isEmpty()) {
            QVariantList points;
            for (auto p : snapshot.calibration) points << p.x << p.y;
            QSettings().setValue(calibrationKey_, points);
        }
        eyeMode_ = std::clamp(QSettings().value("tracking/mode").toInt(), 0, 2);
        engine_->setEyeMode(eyeMode_);
        emit settingsChanged();
    }
    eyeStep_ = snapshot.eyeStep;
    collectingEyes_ = snapshot.collectingEyes;
    eyeRejected_ = snapshot.eyeRejected;
    eyeProgress_ = snapshot.eyeProgress;
    sentPackets_ = static_cast<double>(snapshot.sentPackets);
    faceFound_ = snapshot.faceFound;
    headCalibrated_ = snapshot.headCalibrated;
    reacquiring_ = snapshot.reacquiring;
    everTracked_ = snapshot.everTracked;
    confidence_ = snapshot.pose.confidence;
    yawDeg_ = snapshot.pose.yawDeg;
    pitchDeg_ = snapshot.pose.pitchDeg;
    rollDeg_ = snapshot.pose.rollDeg;
    xMm_ = snapshot.pose.xMm;
    yMm_ = snapshot.pose.yMm;
    zMm_ = snapshot.pose.zMm;
    rawYawDeg_ = snapshot.rawPose.yawDeg;
    rawPitchDeg_ = snapshot.rawPose.pitchDeg;
    rawRollDeg_ = snapshot.rawPose.rollDeg;
    rawXMm_ = snapshot.rawPose.xMm;
    rawYMm_ = snapshot.rawPose.yMm;
    rawZMm_ = snapshot.rawPose.zMm;
    reprojectionErrorPx_ = snapshot.reprojectionErrorPx;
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
