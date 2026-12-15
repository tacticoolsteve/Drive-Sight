#pragma once

#include "drivesight/core/types.hpp"

#include <opencv2/videoio.hpp>

#include <memory>
#include <string>
#include <vector>

namespace drivesight::vision {

// Owns one OpenCV capture device. The capture object is used from the
// tracking engine's capture thread while the camera is open.
class Camera {
public:
    Camera() = default;
    ~Camera();

    Camera(const Camera&) = delete;
    Camera& operator=(const Camera&) = delete;

    // Opens the requested device and applies resolution/FPS requests. The
    // camera driver may negotiate a different format; actualFormat() reports it.
    bool open(int index, const CameraFormat& requested, std::string* error = nullptr);
    void close();
    bool isOpen() const { return capture_ && capture_->isOpened(); }
    bool read(cv::Mat& frame);

    int index() const { return index_; }
    const std::string& backendName() const { return backendName_; }
    CameraFormat actualFormat() const { return actual_; }
    CameraFormat requestedFormat() const { return requested_; }

    // Discovers available cameras without opening them where the OS exposes
    // device names. Returns an empty list when no cameras are found.
    static std::vector<CameraDeviceInfo> enumerate();

private:
    std::unique_ptr<cv::VideoCapture> capture_;
    int index_ = -1;
    CameraFormat requested_;
    CameraFormat actual_;
    std::string backendName_;
};

}  // namespace drivesight::vision
