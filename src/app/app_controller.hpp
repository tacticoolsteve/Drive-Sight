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

    Q_PROPERTY(bool calibrating MEMBER calibrating_ NOTIFY snapshotChanged)
    Q_PROPERTY(bool listener MEMBER listener_ NOTIFY stateChanged)
    Q_PROPERTY(double horizontal READ horizontal NOTIFY settingsChanged)
    Q_PROPERTY(double vertical READ vertical NOTIFY settingsChanged)
    Q_PROPERTY(double smoothing READ smoothing NOTIFY settingsChanged)
    Q_PROPERTY(double deadzone READ deadzone NOTIFY settingsChanged)
    Q_PROPERTY(bool invertHorizontal READ invertHorizontal NOTIFY settingsChanged)
    Q_PROPERTY(bool invertVertical READ invertVertical NOTIFY settingsChanged)
    Q_PROPERTY(int eyeSource READ eyeSource WRITE setEyeSource NOTIFY settingsChanged)
    Q_PROPERTY(int eyeStep MEMBER eyeStep_ NOTIFY snapshotChanged)
    Q_PROPERTY(bool collectingEyes MEMBER collectingEyes_ NOTIFY snapshotChanged)
    Q_PROPERTY(bool eyesVisible MEMBER eyesVisible_ NOTIFY snapshotChanged)
    Q_PROPERTY(bool eyeRejected MEMBER eyeRejected_ NOTIFY snapshotChanged)
    Q_PROPERTY(int eyeProgress MEMBER eyeProgress_ NOTIFY snapshotChanged)
    Q_PROPERTY(QString bridgeMessage MEMBER bridgeMessage_ NOTIFY stateChanged)
    Q_PROPERTY(QString setupMessage MEMBER setupMessage_ NOTIFY stateChanged)
    Q_PROPERTY(double sentPackets MEMBER sentPackets_ NOTIFY snapshotChanged)
    Q_PROPERTY(bool paused MEMBER paused_ NOTIFY stateChanged)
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
    Q_PROPERTY(int outputPort READ outputPort WRITE setOutputPort NOTIFY settingsChanged)

    Q_PROPERTY(bool faceFound READ faceFound NOTIFY snapshotChanged)
    Q_PROPERTY(bool hasPreview READ hasPreview NOTIFY snapshotChanged)
    Q_PROPERTY(double yawDeg READ yawDeg NOTIFY snapshotChanged)
    Q_PROPERTY(double pitchDeg READ pitchDeg NOTIFY snapshotChanged)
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
    int outputPort() const { return outputPort_; }

    bool faceFound() const { return faceFound_; }
    bool hasPreview() const { return hasPreview_; }
    double yawDeg() const { return yawDeg_; }
    double pitchDeg() const { return pitchDeg_; }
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

    int eyeSource() const { return eyeSource_; }
    void setEyeSource(int source);
    void setCameraSelection(int selection);
    void setResolutionIndex(int index);
    void setFpsIndex(int index);
    void setLandmarksVisible(bool visible);
    void setMirrorPreview(bool mirror);
    void setOutputPort(int port);

    double horizontal() const { return gaze_.horizontal; }
    double vertical() const { return gaze_.vertical; }
    double smoothing() const { return gaze_.smoothing; }
    double deadzone() const { return gaze_.deadzone; }
    bool invertHorizontal() const { return gaze_.invertHorizontal; }
    bool invertVertical() const { return gaze_.invertVertical; }
    Q_INVOKABLE void tune(const QString& field, double value);
    Q_INVOKABLE void resetTuning();
    Q_INVOKABLE void beginCalibration();
    Q_INVOKABLE void cancelCalibration();
    Q_INVOKABLE void shortcut(int action);

    Q_INVOKABLE void configureTruck();
    Q_INVOKABLE void captureEyes();
    Q_INVOKABLE void startTracking();
    Q_INVOKABLE void stopTracking();
    Q_INVOKABLE void refreshCameras();
    Q_INVOKABLE void recenter();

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
    QString calibrationKey_;
    drivesight::GazeSettings gaze_;
    bool calibrating_ = false;
    bool listener_ = false;
    int eyeSource_ = 0;
    int eyeStep_ = 0;
    bool eyesVisible_ = false;
    bool eyeRejected_ = false;
    bool collectingEyes_ = false;
    int eyeProgress_ = 0;
    double sentPackets_ = 0;
    QString setupMessage_;
    QString bridgeMessage_;
    QElapsedTimer listenerClock_;
    void loadSettings();
    void refreshCamerasInternal();
    void restartIfTracking();
    void resetLiveReadings();
    int cameraIndex() const;
    drivesight::CameraFormat requestedFormat() const;
    QString resolveModelPath() const;
    drivesight::vision::EngineOptions buildEngineOptions() const;

    std::shared_ptr<drivesight::vision::TrackingEngine> engine_;
    QTimer pollTimer_;

    bool paused_ = false;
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
    int outputPort_ = 4242;

    bool faceFound_ = false;
    bool hasPreview_ = false;
    double yawDeg_ = 0.0;
    double pitchDeg_ = 0.0;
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
