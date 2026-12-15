#pragma once

#include "drivesight/vision/tracking_engine.hpp"

#include <QImage>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <atomic>
#include <future>
#include <QElapsedTimer>
#include <memory>
#include <mutex>

class AppController : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString clientStatus MEMBER clientStatus_ NOTIFY stateChanged)
    Q_PROPERTY(bool clientConflict MEMBER clientConflict_ NOTIFY stateChanged)
    Q_PROPERTY(int eyeMode MEMBER eyeMode_ NOTIFY settingsChanged)
    Q_PROPERTY(int eyeStep MEMBER eyeStep_ NOTIFY snapshotChanged)
    Q_PROPERTY(bool collectingEyes MEMBER collectingEyes_ NOTIFY snapshotChanged)
    Q_PROPERTY(bool eyesVisible MEMBER eyesVisible_ NOTIFY snapshotChanged)
    Q_PROPERTY(bool eyeRejected MEMBER eyeRejected_ NOTIFY snapshotChanged)
    Q_PROPERTY(int eyeProgress MEMBER eyeProgress_ NOTIFY snapshotChanged)
    Q_PROPERTY(QString bridgeMessage MEMBER bridgeMessage_ NOTIFY stateChanged)
    Q_PROPERTY(QString setupMessage MEMBER setupMessage_ NOTIFY stateChanged)
    Q_PROPERTY(double sentPackets MEMBER sentPackets_ NOTIFY snapshotChanged)
    Q_PROPERTY(QString profile MEMBER profile_ NOTIFY settingsChanged)
    Q_PROPERTY(bool paused MEMBER paused_ NOTIFY stateChanged)
    Q_PROPERTY(bool invertX READ invertX WRITE setInvertX NOTIFY settingsChanged)
    Q_PROPERTY(bool invertY READ invertY WRITE setInvertY NOTIFY settingsChanged)
    Q_PROPERTY(bool invertZ READ invertZ WRITE setInvertZ NOTIFY settingsChanged)
    Q_PROPERTY(bool tracking READ tracking NOTIFY stateChanged)
    Q_PROPERTY(bool hasCamera READ hasCamera NOTIFY stateChanged)
    Q_PROPERTY(bool cameraConnected READ cameraConnected NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY stateChanged)
    Q_PROPERTY(QString calibrationMessage READ calibrationMessage NOTIFY stateChanged)
    Q_PROPERTY(bool recenterPending READ recenterPending NOTIFY stateChanged)
    Q_PROPERTY(QStringList cameras READ cameras NOTIFY stateChanged)
    Q_PROPERTY(int cameraSelection READ cameraSelection WRITE setCameraSelection NOTIFY settingsChanged)
    Q_PROPERTY(int resolutionIndex READ resolutionIndex WRITE setResolutionIndex NOTIFY settingsChanged)
    Q_PROPERTY(int fpsIndex READ fpsIndex WRITE setFpsIndex NOTIFY settingsChanged)
    Q_PROPERTY(QStringList resolutionLabels READ resolutionLabels CONSTANT)
    Q_PROPERTY(QStringList fpsLabels READ fpsLabels CONSTANT)
    Q_PROPERTY(bool landmarksVisible READ landmarksVisible WRITE setLandmarksVisible NOTIFY settingsChanged)
    Q_PROPERTY(bool mirrorPreview READ mirrorPreview WRITE setMirrorPreview NOTIFY settingsChanged)
    Q_PROPERTY(QString outputMode READ outputMode WRITE setOutputMode NOTIFY settingsChanged)
    Q_PROPERTY(QStringList outputModes READ outputModes CONSTANT)
    Q_PROPERTY(int outputPort READ outputPort WRITE setOutputPort NOTIFY settingsChanged)

    Q_PROPERTY(double smoothing READ smoothing WRITE setSmoothing NOTIFY settingsChanged)
    Q_PROPERTY(double yawSensitivity READ yawSensitivity WRITE setYawSensitivity NOTIFY settingsChanged)
    Q_PROPERTY(double pitchSensitivity READ pitchSensitivity WRITE setPitchSensitivity NOTIFY settingsChanged)
    Q_PROPERTY(double rollSensitivity READ rollSensitivity WRITE setRollSensitivity NOTIFY settingsChanged)
    Q_PROPERTY(double yawDeadzone READ yawDeadzone WRITE setYawDeadzone NOTIFY settingsChanged)
    Q_PROPERTY(double pitchDeadzone READ pitchDeadzone WRITE setPitchDeadzone NOTIFY settingsChanged)
    Q_PROPERTY(double rollDeadzone READ rollDeadzone WRITE setRollDeadzone NOTIFY settingsChanged)
    Q_PROPERTY(bool invertYaw READ invertYaw WRITE setInvertYaw NOTIFY settingsChanged)
    Q_PROPERTY(bool invertPitch READ invertPitch WRITE setInvertPitch NOTIFY settingsChanged)
    Q_PROPERTY(bool invertRoll READ invertRoll WRITE setInvertRoll NOTIFY settingsChanged)

    Q_PROPERTY(bool faceFound READ faceFound NOTIFY snapshotChanged)
    Q_PROPERTY(bool headCalibrated READ headCalibrated NOTIFY snapshotChanged)
    Q_PROPERTY(bool reacquiring READ reacquiring NOTIFY snapshotChanged)
    Q_PROPERTY(bool everTracked READ everTracked NOTIFY snapshotChanged)
    Q_PROPERTY(bool hasPreview READ hasPreview NOTIFY snapshotChanged)
    Q_PROPERTY(double confidence READ confidence NOTIFY snapshotChanged)
    Q_PROPERTY(double yawDeg READ yawDeg NOTIFY snapshotChanged)
    Q_PROPERTY(double pitchDeg READ pitchDeg NOTIFY snapshotChanged)
    Q_PROPERTY(double rollDeg READ rollDeg NOTIFY snapshotChanged)
    Q_PROPERTY(double xMm READ xMm NOTIFY snapshotChanged)
    Q_PROPERTY(double yMm READ yMm NOTIFY snapshotChanged)
    Q_PROPERTY(double zMm READ zMm NOTIFY snapshotChanged)
    Q_PROPERTY(double rawYawDeg READ rawYawDeg NOTIFY snapshotChanged)
    Q_PROPERTY(double rawPitchDeg READ rawPitchDeg NOTIFY snapshotChanged)
    Q_PROPERTY(double rawRollDeg READ rawRollDeg NOTIFY snapshotChanged)
    Q_PROPERTY(double rawXMm READ rawXMm NOTIFY snapshotChanged)
    Q_PROPERTY(double rawYMm READ rawYMm NOTIFY snapshotChanged)
    Q_PROPERTY(double rawZMm READ rawZMm NOTIFY snapshotChanged)
    Q_PROPERTY(double reprojectionErrorPx READ reprojectionErrorPx NOTIFY snapshotChanged)
    Q_PROPERTY(double captureFps READ captureFps NOTIFY snapshotChanged)
    Q_PROPERTY(double processingFps READ processingFps NOTIFY snapshotChanged)
    Q_PROPERTY(double inferenceMs READ inferenceMs NOTIFY snapshotChanged)
    Q_PROPERTY(double processingMs READ processingMs NOTIFY snapshotChanged)
    Q_PROPERTY(double latencyMs READ latencyMs NOTIFY snapshotChanged)
    Q_PROPERTY(double droppedFrames READ droppedFrames NOTIFY snapshotChanged)
    Q_PROPERTY(double capturedFrames READ capturedFrames NOTIFY snapshotChanged)
    Q_PROPERTY(double processedFrames READ processedFrames NOTIFY snapshotChanged)
    Q_PROPERTY(int previewRevision READ previewRevision NOTIFY previewChanged)

    Q_PROPERTY(QString actualFormatText READ actualFormatText NOTIFY stateChanged)
    Q_PROPERTY(QString cameraBackend READ cameraBackend NOTIFY stateChanged)
    Q_PROPERTY(QString backendInfo READ backendInfo NOTIFY stateChanged)
    Q_PROPERTY(QString outputStatus READ outputStatus NOTIFY stateChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString modelName READ modelName CONSTANT)

public:
    explicit AppController(QObject* parent = nullptr);
    ~AppController() override;

    QImage previewImage() const;

    bool tracking() const { return tracking_; }
    bool hasCamera() const;
    bool cameraConnected() const { return cameraConnected_; }
    QString status() const { return status_; }
    QString lastError() const { return lastError_; }
    QString calibrationMessage() const { return calibrationMessage_; }
    bool recenterPending() const { return recenterPending_; }
    QStringList cameras() const { return cameras_; }
    int cameraSelection() const { return cameraSelection_; }
    int resolutionIndex() const { return resolutionIndex_; }
    int fpsIndex() const { return fpsIndex_; }
    QStringList resolutionLabels() const;
    QStringList fpsLabels() const;
    bool landmarksVisible() const { return landmarksVisible_; }
    bool mirrorPreview() const { return mirrorPreview_; }
    QString outputMode() const { return outputMode_; }
    QStringList outputModes() const;
    int outputPort() const { return outputPort_; }

    double smoothing() const { return headSettings_.smoothing; }
    double yawSensitivity() const { return headSettings_.yaw.sensitivity; }
    double pitchSensitivity() const { return headSettings_.pitch.sensitivity; }
    double rollSensitivity() const { return headSettings_.roll.sensitivity; }
    double yawDeadzone() const { return headSettings_.yaw.deadzone; }
    double pitchDeadzone() const { return headSettings_.pitch.deadzone; }
    double rollDeadzone() const { return headSettings_.roll.deadzone; }
    bool invertYaw() const { return headSettings_.yaw.invert; }
    bool invertPitch() const { return headSettings_.pitch.invert; }
    bool invertRoll() const { return headSettings_.roll.invert; }

    bool faceFound() const { return faceFound_; }
    bool headCalibrated() const { return headCalibrated_; }
    bool reacquiring() const { return reacquiring_; }
    bool everTracked() const { return everTracked_; }
    bool hasPreview() const { return hasPreview_; }
    double confidence() const { return confidence_; }
    double yawDeg() const { return yawDeg_; }
    double pitchDeg() const { return pitchDeg_; }
    double rollDeg() const { return rollDeg_; }
    double xMm() const { return xMm_; }
    double yMm() const { return yMm_; }
    double zMm() const { return zMm_; }
    double rawYawDeg() const { return rawYawDeg_; }
    double rawPitchDeg() const { return rawPitchDeg_; }
    double rawRollDeg() const { return rawRollDeg_; }
    double rawXMm() const { return rawXMm_; }
    double rawYMm() const { return rawYMm_; }
    double rawZMm() const { return rawZMm_; }
    double reprojectionErrorPx() const { return reprojectionErrorPx_; }
    double captureFps() const { return captureFps_; }
    double processingFps() const { return processingFps_; }
    double inferenceMs() const { return inferenceMs_; }
    double processingMs() const { return processingMs_; }
    double latencyMs() const { return latencyMs_; }
    double droppedFrames() const { return droppedFrames_; }
    double capturedFrames() const { return capturedFrames_; }
    double processedFrames() const { return processedFrames_; }
    int previewRevision() const { return previewRevision_; }

    QString actualFormatText() const { return actualFormatText_; }
    QString cameraBackend() const { return cameraBackend_; }
    QString backendInfo() const { return backendInfo_; }
    QString outputStatus() const { return outputStatus_; }
    QString version() const;
    QString modelName() const;

    void setCameraSelection(int selection);
    void setResolutionIndex(int index);
    void setFpsIndex(int index);
    void setLandmarksVisible(bool visible);
    void setMirrorPreview(bool mirror);
    void setOutputMode(const QString& mode);
    void setOutputPort(int port);

    void setSmoothing(double value);
    void setYawSensitivity(double value);
    void setPitchSensitivity(double value);
    void setRollSensitivity(double value);
    void setYawDeadzone(double value);
    void setPitchDeadzone(double value);
    void setRollDeadzone(double value);
    void setInvertYaw(bool invert);
    void setInvertPitch(bool invert);
    Q_INVOKABLE void shortcut(int action);
    bool invertX() const { return headSettings_.x.invert; }
    void setInvertX(bool value);
    bool invertY() const { return headSettings_.y.invert; }
    void setInvertY(bool value);
    bool invertZ() const { return headSettings_.z.invert; }
    void setInvertZ(bool value);
    void setInvertRoll(bool invert);

    Q_INVOKABLE void applyPreset(int preset);
    Q_INVOKABLE void changeEyeMode(int mode);
    Q_INVOKABLE void configureTruck();
    Q_INVOKABLE void captureEyes();
    Q_INVOKABLE void resetEyes();
    Q_INVOKABLE void startTracking();
    Q_INVOKABLE void stopTracking();
    Q_INVOKABLE void refreshCameras();
    Q_INVOKABLE void recenter();
    Q_INVOKABLE void useSessionClient();
    Q_INVOKABLE void resetHeadSettings();

signals:
    void stateChanged();
    void snapshotChanged();
    void settingsChanged();
    void previewChanged();

private slots:
    void pollEngine();

private:
    void synchronizeEngine();
    QElapsedTimer startupClock_;
    QElapsedTimer operationClock_;
    std::shared_ptr<std::atomic_bool> abandoned_;
    std::future<QString> transition_;
    bool pendingTransition_ = false;
    void syncClient(bool consent = false);
    QString clientStatus_ = "Start tracking before launching the game";
    bool clientConflict_ = false;
    void* clientLease_ = nullptr;
    QString priorClient_;
    QString calibrationKey_;
    int eyeStep_ = 0;
    int eyeMode_ = 0;
    bool eyesVisible_ = false;
    bool eyeRejected_ = false;
    bool collectingEyes_ = false;
    int eyeProgress_ = 0;
    double sentPackets_ = 0;
    QString setupMessage_;
    QString bridgeMessage_;
    QElapsedTimer listenerClock_;
    QString profile_ = "Custom";
    void loadSettings();
    void refreshCamerasInternal();
    void updateEngineHeadSettings();
    void restartIfTracking();
    void saveHeadSettings();
    void resetLiveReadings();
    int cameraIndex() const;
    drivesight::CameraFormat requestedFormat() const;
    QString resolveModelPath() const;
    drivesight::vision::EngineOptions buildEngineOptions() const;

    std::shared_ptr<drivesight::vision::TrackingEngine> engine_;
    QTimer pollTimer_;

    bool paused_ = false;
    int disabledMode_ = -1;
    bool tracking_ = false;
    bool cameraConnected_ = false;
    QString status_ = "Stopped";
    QString lastError_;
    QString calibrationMessage_;
    bool recenterPending_ = false;
    std::uint64_t recenterBaseline_ = 0;

    QStringList cameras_;
    std::vector<drivesight::CameraDeviceInfo> cameraDevices_;
    int cameraSelection_ = -1;
    int savedCameraIndex_ = 0;
    int resolutionIndex_ = 0;
    int fpsIndex_ = 0;
    bool landmarksVisible_ = true;
    bool mirrorPreview_ = true;
    QString outputMode_ = "Off";
    int outputPort_ = 4242;
    drivesight::HeadTrackingSettings headSettings_;

    bool faceFound_ = false;
    bool headCalibrated_ = false;
    bool reacquiring_ = false;
    bool everTracked_ = false;
    bool hasPreview_ = false;
    double confidence_ = 0.0;
    double yawDeg_ = 0.0;
    double pitchDeg_ = 0.0;
    double rollDeg_ = 0.0;
    double xMm_ = 0.0;
    double yMm_ = 0.0;
    double zMm_ = 0.0;
    double rawYawDeg_ = 0.0;
    double rawPitchDeg_ = 0.0;
    double rawRollDeg_ = 0.0;
    double rawXMm_ = 0.0;
    double rawYMm_ = 0.0;
    double rawZMm_ = 0.0;
    double reprojectionErrorPx_ = 0.0;
    double captureFps_ = 0.0;
    double processingFps_ = 0.0;
    double inferenceMs_ = 0.0;
    double processingMs_ = 0.0;
    double latencyMs_ = 0.0;
    double droppedFrames_ = 0.0;
    double capturedFrames_ = 0.0;
    double processedFrames_ = 0.0;
    int previewRevision_ = 0;

    QString actualFormatText_ = "No camera";
    QString cameraBackend_ = "Not connected";
    QString backendInfo_ = "OpenCV DNN CPU (YuNet 2023mar)";
    QString outputStatus_ = "Off";

    mutable std::mutex previewMutex_;
    QImage previewImage_;
    std::uint64_t lastSnapshotSequence_ = 0;
};
