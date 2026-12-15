#pragma once

#include "drivesight/vision/face_detector.hpp"
#include <array>
#include "drivesight/core/types.hpp"
#include <optional>

namespace drivesight::vision {

// Image measurements in the eye-line coordinate system, relative to eye separation.
using EyeSample = std::optional<cv::Point2d>;
EyeSample measureEyes(const cv::Mat& frame, const FaceDetection& face);

// Compose the final pose after head filtering. Centering applies to both
// sources and overrides even a temporarily missing eye sample.
Pose6D composeOutput(Pose6D head, int mode, EyeSample gaze, bool centering);

using EyeTargets = std::array<cv::Point2d, 5>;
class EyeCalibration {
public:
    void capture();
    bool restore(const EyeTargets& targets);
    const EyeTargets& targets() const { return targets_; }
    void clearFilter() { filtered_ = cv::Point2d{}; }
    void center(cv::Point2d measurement) { origin_ = measurement; filtered_ = cv::Point2d{}; }
    void reset();
    EyeSample update(EyeSample sample);
    int progress() const { return collecting_ ? count_ : 0; }
    int step() const { return step_; }
    bool collecting() const { return collecting_; }
    bool rejected() const { return rejected_; }
private:
    std::array<cv::Point2d, 5> targets_{};
    std::array<cv::Point2d, 12> samples_{};
    int step_ = 0;
    int count_ = 0;
    int attempts_ = 0;
    bool collecting_ = false;
    bool rejected_ = false;
    cv::Point2d origin_{};
    EyeSample filtered_;
};

}  // namespace drivesight::vision
