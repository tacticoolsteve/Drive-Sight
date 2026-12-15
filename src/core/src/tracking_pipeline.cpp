#include "drivesight/core/tracking_pipeline.hpp"

#include <algorithm>
#include <cmath>

namespace drivesight {

namespace {
double smoothStep(double t) {
    t = clampValue(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

double lerp(double from, double to, double factor) {
    return from + (to - from) * factor;
}
}  // namespace

TrackingPipeline::TrackingPipeline() {
    reset();
}

const AxisProcessingConfig& TrackingPipeline::axisConfig(const HeadTrackingSettings& settings, int axis) {
    switch (static_cast<Axis>(axis)) {
        case Axis::Yaw: return settings.yaw;
        case Axis::Pitch: return settings.pitch;
        case Axis::Roll: return settings.roll;
        case Axis::X: return settings.x;
        case Axis::Y: return settings.y;
        case Axis::Z: return settings.z;
    }
    return settings.yaw;
}

bool TrackingPipeline::setCurve(Axis axis, const ResponseCurve& curve) {
    const int index = static_cast<int>(axis);
    if (index < 0 || index >= kAxisCount) {
        return false;
    }
    if (curve.points().size() < 2) {
        return false;
    }
    curves_[static_cast<std::size_t>(index)] = curve;
    return true;
}

const ResponseCurve& TrackingPipeline::curve(Axis axis) const {
    return curves_[static_cast<std::size_t>(axis)];
}

bool TrackingPipeline::captureNeutral(const Pose6D& rawPose) {
    if (!rawPose.valid) {
        return false;
    }
    neutralRotation_ = cameraRotationFromCanonical(
        {rawPose.yawDeg, rawPose.pitchDeg, rawPose.rollDeg});
    neutralTranslationCamera_ = canonicalToCameraTranslation(
        {rawPose.xMm, rawPose.yMm, rawPose.zMm});
    hasNeutral_ = true;
    reset();
    return true;
}

void TrackingPipeline::clearNeutral() {
    hasNeutral_ = false;
    neutralRotation_ = RotationMatrix{};
    neutralTranslationCamera_ = {};
    reset();
}

void TrackingPipeline::reset() {
    for (auto& filter : filters_) {
        filter.reset();
    }
    everTracked_ = false;
    holdingLoss_ = false;
    reacquiring_ = false;
    lastValidTimestampMs_ = 0.0;
    lastTimestampMs_ = 0.0;
    reacquireStartMs_ = 0.0;
    reacquireDurationMs_ = 0.0;
    reacquireFrom_ = {};
    lastOutput_ = {};
    smoothedConfidence_ = 0.0;
}

Pose6D TrackingPipeline::applyNeutral(const Pose6D& rawPose) const {
    Pose6D relative = rawPose;
    if (!hasNeutral_) {
        return relative;
    }

    const RotationMatrix rawRotation = cameraRotationFromCanonical(
        {rawPose.yawDeg, rawPose.pitchDeg, rawPose.rollDeg});
    const RotationMatrix relativeRotation =
        transpose(neutralRotation_) * rawRotation;
    const EulerAnglesDeg angles = canonicalFromCameraRotation(relativeRotation);
    relative.yawDeg = angles.yawDeg;
    relative.pitchDeg = angles.pitchDeg;
    relative.rollDeg = angles.rollDeg;

    const Vec3 rawCamera = canonicalToCameraTranslation(
        {rawPose.xMm, rawPose.yMm, rawPose.zMm});
    const Vec3 deltaCamera{rawCamera.x - neutralTranslationCamera_.x,
                           rawCamera.y - neutralTranslationCamera_.y,
                           rawCamera.z - neutralTranslationCamera_.z};
    const Vec3 relativeCamera = transpose(neutralRotation_) * deltaCamera;
    const Vec3 relativeCanonical = cameraToCanonicalTranslation(relativeCamera);
    relative.xMm = relativeCanonical.x;
    relative.yMm = relativeCanonical.y;
    relative.zMm = relativeCanonical.z;
    return relative;
}

double TrackingPipeline::processAxis(double value,
                                     const AxisProcessingConfig& config,
                                     const ResponseCurve& curve) const {
    if (!config.enabled || !std::isfinite(value)) {
        return 0.0;
    }
    const double deadzone = std::max(0.0, config.deadzone);
    if (std::abs(value) <= deadzone) {
        return 0.0;
    }
    value -= std::copysign(deadzone, value);
    if (config.invert) {
        value = -value;
    }
    const double limit = std::max(1e-6, config.limit);
    const double sensitivity = std::max(0.0, config.sensitivity);
    const double normalized = clampValue(value * sensitivity / limit, -1.0, 1.0);
    const double shaped = curve.evaluate(normalized);
    return clampValue(shaped * limit, -limit, limit);
}

std::array<double, kAxisCount> TrackingPipeline::shapeAxes(const Pose6D& relativePose) const {
    const double values[kAxisCount] = {
        relativePose.yawDeg,
        relativePose.pitchDeg,
        relativePose.rollDeg,
        relativePose.xMm,
        relativePose.yMm,
        relativePose.zMm,
    };
    std::array<double, kAxisCount> output{};
    for (int i = 0; i < kAxisCount; ++i) {
        output[static_cast<std::size_t>(i)] =
            processAxis(values[i], axisConfig(settings_, i), curves_[static_cast<std::size_t>(i)]);
    }
    return output;
}

Pose6D TrackingPipeline::poseFromAxes(const std::array<double, kAxisCount>& axes, double confidence) {
    Pose6D pose;
    pose.yawDeg = axes[0];
    pose.pitchDeg = axes[1];
    pose.rollDeg = axes[2];
    pose.xMm = axes[3];
    pose.yMm = axes[4];
    pose.zMm = axes[5];
    pose.confidence = clampValue(confidence, 0.0, 1.0);
    pose.valid = true;
    return pose;
}

std::array<double, kAxisCount> TrackingPipeline::axesFromPose(const Pose6D& pose) {
    return {pose.yawDeg, pose.pitchDeg, pose.rollDeg, pose.xMm, pose.yMm, pose.zMm};
}

double TrackingPipeline::smoothingCutoff(double smoothing, int axis) {
    const double s = clampValue(smoothing, 0.0, 1.0);
    const double reactiveCutoff = axis < 3 ? 16.0 : 12.0;
    const double calmCutoff = 0.55;
    // Quadratic mapping keeps the low end responsive while making the upper
    // end of the smoothing slider progressively calmer.
    return calmCutoff + (reactiveCutoff - calmCutoff) * (1.0 - s) * (1.0 - s);
}

PipelineResult TrackingPipeline::process(const Pose6D& rawPose, double timestampMs) {
    PipelineResult result;
    result.relativeRaw = applyNeutral(rawPose);
    result.headCalibrated = hasNeutral_;
    result.everTracked = everTracked_;

    const bool inputValid = rawPose.valid && std::isfinite(timestampMs);
    if (!inputValid) {
        result.tracking = false;
        if (!everTracked_) {
            result.pose = {};
            return result;
        }

        const double dt = clampValue((timestampMs - lastTimestampMs_) / 1000.0, 0.0, 0.5);
        holdingLoss_ = true;
        reacquiring_ = false;
        smoothedConfidence_ *= std::exp(-dt / 0.20);
        if (smoothedConfidence_ < 1e-4) {
            smoothedConfidence_ = 0.0;
        }
        lastOutput_.confidence = smoothedConfidence_;
        lastOutput_.valid = false;
        lastTimestampMs_ = timestampMs;
        result.pose = lastOutput_;
        return result;
    }

    const double dt = clampValue((timestampMs - lastTimestampMs_) / 1000.0, 1.0 / 240.0, 0.5);
    const double inputConfidence = clampValue(rawPose.confidence, 0.0, 1.0);
    const auto targetAxes = shapeAxes(result.relativeRaw);

    if (!everTracked_) {
        for (int i = 0; i < kAxisCount; ++i) {
            const auto index = static_cast<std::size_t>(i);
            filters_[index].configure(smoothingCutoff(settings_.smoothing, i),
                                      i < 3 ? 0.015 : 0.005);
            filters_[index].reset(targetAxes[index]);
        }
        smoothedConfidence_ = inputConfidence;
        lastOutput_ = poseFromAxes(targetAxes, inputConfidence);
        lastOutput_.valid = true;
        everTracked_ = true;
        holdingLoss_ = false;
        reacquiring_ = false;
        lastValidTimestampMs_ = timestampMs;
        lastTimestampMs_ = timestampMs;
        result.pose = lastOutput_;
        result.tracking = true;
        result.everTracked = true;
        return result;
    }

    if (holdingLoss_) {
        for (int i = 0; i < kAxisCount; ++i) {
            const auto index = static_cast<std::size_t>(i);
            filters_[index].configure(smoothingCutoff(settings_.smoothing, i),
                                      i < 3 ? 0.015 : 0.005);
            filters_[index].reset(targetAxes[index]);
        }
        const double gapMs = std::max(0.0, timestampMs - lastValidTimestampMs_);
        reacquireDurationMs_ = gapMs <= settings_.lossTimeoutMs
                                   ? std::max(0.0, settings_.reacquireRampMs * 0.4)
                                   : std::max(0.0, settings_.reacquireRampMs);
        reacquireStartMs_ = timestampMs;
        reacquireFrom_ = lastOutput_;
        reacquireFrom_.valid = true;
        holdingLoss_ = false;
        reacquiring_ = true;
    }

    std::array<double, kAxisCount> filteredAxes{};
    for (int i = 0; i < kAxisCount; ++i) {
        const auto index = static_cast<std::size_t>(i);
        filters_[index].configure(smoothingCutoff(settings_.smoothing, i),
                                  i < 3 ? 0.015 : 0.005);
        filteredAxes[index] = filters_[index].filter(targetAxes[index], dt);
    }

    double outputConfidence = inputConfidence;
    const double confidenceAlpha = 1.0 - std::exp(-dt / 0.12);
    smoothedConfidence_ += (inputConfidence - smoothedConfidence_) * confidenceAlpha;
    outputConfidence = smoothedConfidence_;

    std::array<double, kAxisCount> outputAxes = filteredAxes;
    if (reacquiring_) {
        const double elapsed = timestampMs - reacquireStartMs_;
        const double factor = reacquireDurationMs_ > 0.0
                                  ? smoothStep(elapsed / reacquireDurationMs_)
                                  : 1.0;
        const auto fromAxes = axesFromPose(reacquireFrom_);
        for (int i = 0; i < kAxisCount; ++i) {
            const auto index = static_cast<std::size_t>(i);
            outputAxes[index] = lerp(fromAxes[index], filteredAxes[index], factor);
        }
        if (factor >= 1.0) {
            reacquiring_ = false;
        }
    }

    lastOutput_ = poseFromAxes(outputAxes, outputConfidence);
    lastOutput_.valid = true;
    lastValidTimestampMs_ = timestampMs;
    lastTimestampMs_ = timestampMs;
    result.pose = lastOutput_;
    result.tracking = true;
    result.reacquiring = reacquiring_;
    result.everTracked = true;
    return result;
}

}  // namespace drivesight
