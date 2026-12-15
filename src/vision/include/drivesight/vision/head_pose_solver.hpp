#pragma once

#include "drivesight/core/types.hpp"
#include "drivesight/vision/face_detector.hpp"

#include <opencv2/core.hpp>

#include <string>

namespace drivesight::vision {

struct HeadPoseEstimate {
    bool valid = false;
    Pose6D pose;
    double reprojectionErrorPx = 0.0;
    std::string failureReason;
};

// Estimates 6-DoF head pose from five facial landmarks through PnP. The camera
// is modelled with a horizontal field of view; this is a practical default
// until per-camera intrinsic calibration is implemented.
class HeadPoseSolver {
public:
    explicit HeadPoseSolver(double horizontalFovDeg = 60.0);

    void setHorizontalFovDeg(double horizontalFovDeg);
    double horizontalFovDeg() const { return horizontalFovDeg_; }

    HeadPoseEstimate solve(const FaceDetection& detection, cv::Size imageSize) const;

private:
    double horizontalFovDeg_ = 60.0;
};

}  // namespace drivesight::vision
