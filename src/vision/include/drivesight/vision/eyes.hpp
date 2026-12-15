#pragma once

#include "drivesight/vision/face_detector.hpp"
#include <array>
#include "drivesight/core/types.hpp"
#include <optional>

namespace drivesight::vision {

// Image measurements in the eye-line coordinate system, relative to eye separation.
using EyeSample = std::optional<cv::Point2d>;
enum class EyeSource { Both, Left, Right };

// YuNet labels are anatomical. The preview flip happens after measurement.
constexpr bool useEye(EyeSource source, int landmark) {
    return source == EyeSource::Both || landmark == (source == EyeSource::Left ? 1 : 0);
}
EyeSample measureEyes(const cv::Mat& frame, const FaceDetection& face, EyeSource source = EyeSource::Both);

using EyeTargets = std::array<cv::Point2d, 5>;
class EyeCalibration {
public:
    void capture();
    bool restore(const EyeTargets& targets);
    const EyeTargets& targets() const { return targets_; }
    void clearFilter() { filtered_ = {}; recent_ = {}; resting_ = {}; }
    void center(cv::Point2d measurement) { origin_ = measurement; clearFilter(); }
    void reset();
    EyeSample update(EyeSample sample, double dtSeconds = 1.0 / 30.0, const GazeSettings& settings = {});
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
    std::array<cv::Point2d, 2> recent_{};
    cv::Point2d filtered_{};
    cv::Point2d resting_{};
    double slopeX_ = 0;
    double slopeY_ = 0;
    cv::Point2d independent(cv::Point2d point) const;
};

// Keep a short blink steady and smoothly return to neutral on sustained loss.
// Timings use capture timestamps so behavior is independent of the frame rate.
class GazeTracker {
public:
    EyeCalibration calibration;
    GazeSettings settings;
    void resetMotion();
    void requestCenter();
    GazeAngles process(EyeSample sample, double captureMs);
    bool centering() const { return centerCount_ >= 0; }
    std::uint64_t centerCount() const { return centers_; }
private:
    std::array<cv::Point2d, 7> centerSamples_{};
    int centerCount_ = -1;
    std::uint64_t centers_ = 0;
    double lastFrameMs_ = -1;
    double lastValidMs_ = -1000;
    cv::Point2d gaze_{};
};

}  // namespace drivesight::vision
