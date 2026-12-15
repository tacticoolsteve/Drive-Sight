#pragma once

#include "drivesight/core/one_euro_filter.hpp"
#include "drivesight/core/response_curve.hpp"
#include "drivesight/core/rotation.hpp"
#include "drivesight/core/types.hpp"

#include <array>

namespace drivesight {

struct PipelineResult {
    Pose6D pose;
    Pose6D relativeRaw;
    bool tracking = false;
    bool reacquiring = false;
    bool headCalibrated = false;
    bool everTracked = false;
};

// Converts a raw head pose into the final output pose. The pipeline owns
// neutral calibration, per-axis shaping, smoothing, confidence, and loss
// handling. It has no dependency on cameras, OpenCV, or the user interface.
class TrackingPipeline {
public:
    TrackingPipeline();

    void setSettings(const HeadTrackingSettings& settings) { settings_ = settings; }
    const HeadTrackingSettings& settings() const { return settings_; }

    bool setCurve(Axis axis, const ResponseCurve& curve);
    const ResponseCurve& curve(Axis axis) const;

    // Captures the current raw pose as the neutral reference.
    bool captureNeutral(const Pose6D& rawPose);
    void clearNeutral();
    bool hasNeutral() const { return hasNeutral_; }

    // Clears tracking/filter state, but keeps neutral calibration and settings.
    void reset();

    // timestampMs must be monotonic in milliseconds.
    PipelineResult process(const Pose6D& rawPose, double timestampMs);

private:
    Pose6D applyNeutral(const Pose6D& rawPose) const;
    std::array<double, kAxisCount> shapeAxes(const Pose6D& relativePose) const;
    static Pose6D poseFromAxes(const std::array<double, kAxisCount>& axes, double confidence);
    static std::array<double, kAxisCount> axesFromPose(const Pose6D& pose);
    double processAxis(double value, const AxisProcessingConfig& config, const ResponseCurve& curve) const;
    static const AxisProcessingConfig& axisConfig(const HeadTrackingSettings& settings, int axis);
    static double smoothingCutoff(double smoothing, int axis);

    HeadTrackingSettings settings_;
    std::array<ResponseCurve, kAxisCount> curves_;
    std::array<OneEuroFilter, kAxisCount> filters_;

    bool hasNeutral_ = false;
    RotationMatrix neutralRotation_;
    Vec3 neutralTranslationCamera_;

    bool everTracked_ = false;
    bool holdingLoss_ = false;
    bool reacquiring_ = false;
    double lastValidTimestampMs_ = 0.0;
    double lastTimestampMs_ = 0.0;
    double reacquireStartMs_ = 0.0;
    double reacquireDurationMs_ = 0.0;
    Pose6D reacquireFrom_;
    Pose6D lastOutput_;
    double smoothedConfidence_ = 0.0;
};

}  // namespace drivesight
