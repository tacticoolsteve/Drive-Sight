#include "drivesight/vision/eyes.hpp"
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>

namespace drivesight::vision {

EyeSample measureEyes(const cv::Mat& frame, const FaceDetection& face, EyeSource source) {
    if (!face.found || frame.empty() || frame.type() != CV_8UC3) return {};
    const auto landmark = [&](int i) {
        return cv::Point2d(face.landmarks[i].x, face.landmarks[i].y);
    };
    const auto line = landmark(1) - landmark(0);
    if (!std::isfinite(line.x) || !std::isfinite(line.y)) return {};
    const double span = cv::norm(line);
    if (span < 44 || line.x < 0.85 * span) return {};
    const cv::Point2d horizontal = line / span;
    const cv::Point2d vertical(-horizontal.y, horizontal.x);
    cv::Point2d sum;
    for (int i = 0; i < 2; ++i) {
        if (!useEye(source, i)) continue;
        const cv::Point2d center = landmark(i);
        // Sample a fixed-size patch along the eye line. Pixel rounding of both
        // the window center and its size used to shift the centroid at rest.
        constexpr int w = 81, h = 41;
        const double scale = span * 0.44 / w;
        const auto corner = center - (horizontal * (w/2) + vertical * (h/2)) * scale;
        const cv::Matx23d transform(
            horizontal.x*scale, vertical.x*scale, corner.x,
            horizontal.y*scale, vertical.y*scale, corner.y);
        const double radius = scale * std::hypot(w/2, h/2);
        if (center.x < radius || center.y < radius ||
            center.x + radius >= frame.cols-1 || center.y + radius >= frame.rows-1) return {};
        cv::Mat patch, gray;
        cv::warpAffine(frame, patch, transform, {w,h}, cv::INTER_LINEAR | cv::WARP_INVERSE_MAP);
        cv::cvtColor(patch, gray, cv::COLOR_BGR2GRAY);
        cv::GaussianBlur(gray, gray, {5, 5}, 1.6);
        cv::Scalar mean, deviation;
        cv::meanStdDev(gray, mean, deviation);
        if (deviation[0] < 9) return {};

        // Weight dark pixels inside an ellipse. Suppress eyebrows and outer corners.
        double mass = 0, y2 = 0;
        cv::Point2d weighted;
        for (int y = 0; y < h; ++y) {
            const auto* pixels = gray.ptr<unsigned char>(y);
            for (int x = 0; x < w; ++x) {
                const cv::Point2d p(x - w / 2, y - h / 2);
                const double mask = 1 - 4 * (p.x*p.x/(w*w) + p.y*p.y/(h*h));
                const double weight = std::max(0.0, mask) *
                    std::max(0.0, mean[0] - 0.65 * deviation[0] - pixels[x]);
                mass += weight;
                weighted += p * weight;
                y2 += p.y * p.y * weight;
            }
        }
        if (mass < w * h * 0.35) return {};
        const auto offset = weighted / mass;
        if (y2 / mass - offset.y * offset.y < 0.003 * h * h) return {};
        const auto eye = offset * (scale / span);
        if (source != EyeSource::Both) return eye;
        if (i && cv::norm(sum - eye) > 0.065) return {};
        sum += eye;
    }
    return sum * 0.5;
}

void EyeCalibration::capture() {
    if (step_ < 5 && !collecting_) {
        attempts_ = 0;
        collecting_ = true;
        rejected_ = false;
        count_ = 0;
    }
}

void EyeCalibration::reset() { *this = {}; }

bool EyeCalibration::restore(const EyeTargets& points) {
    for (auto p : points)
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || cv::norm(p) > 0.3) return false;
    const auto distinct = [](double a, double b) {
        return a*b < 0 && std::min(std::abs(a), std::abs(b)) >= 0.003;
    };
    if (!distinct(points[1].x - points[0].x, points[2].x - points[0].x) ||
        !distinct(points[3].y - points[0].y, points[4].y - points[0].y)) return false;
    // The user's horizontal sweep may have a vertical component (and vice
    // versa). Estimate the two cross-axis slopes from the paired targets.
    slopeX_ = std::clamp((points[3].x - points[4].x) / (points[3].y - points[4].y), -0.45, 0.45);
    slopeY_ = std::clamp((points[2].y - points[1].y) / (points[2].x - points[1].x), -0.45, 0.45);
    if (!distinct(independent(points[1]-points[0]).x, independent(points[2]-points[0]).x) ||
        !distinct(independent(points[3]-points[0]).y, independent(points[4]-points[0]).y)) {
        // Preserve existing usable calibrations if the correction would collapse an axis.
        slopeX_ = slopeY_ = 0;
    }
    targets_ = points;
    origin_ = points[0];
    step_ = 5;
    clearFilter();
    collecting_ = rejected_ = false;
    return true;
}

cv::Point2d EyeCalibration::independent(cv::Point2d p) const {
    return {p.x - p.y * slopeX_, p.y - p.x * slopeY_};
}

EyeSample EyeCalibration::update(EyeSample sample, double dtSeconds, const GazeSettings& settings) {
    if (collecting_ && ++attempts_ > 90) {
        rejected_ = true;
        collecting_ = false;
    }
    if (!sample || !std::isfinite(sample->x) || !std::isfinite(sample->y)) {
        // A blink should not throw away an otherwise stable target.
        return {};
    }
    if (collecting_) {
        samples_[count_++] = *sample;
        if (count_ < static_cast<int>(samples_.size())) return {};
        collecting_ = false;
        // Trim the two most extreme samples on each axis to tolerate brief blinks.
        const auto trimmed = [&](bool horizontal) {
            std::array<double, 12> values{};
            for (size_t i = 0; i < values.size(); ++i)
                values[i] = horizontal ? samples_[i].x : samples_[i].y;
            std::sort(values.begin(), values.end());
            double sum = 0;
            for (int i = 2; i < 10; ++i) sum += values[i];
            return std::pair{sum / 8, values[9] - values[2]};
        };
        const auto [x, dx] = trimmed(true);
        const auto [y, dy] = trimmed(false);
        if (std::max(dx, dy) > 0.018) {
            rejected_ = true;
            return {};
        }
        if (step_ > 0) {
            const bool horizontal = step_ <= 2;
            const double offset = horizontal ? x - targets_[0].x : y - targets_[0].y;
            const double opposite = horizontal ? targets_[1].x - targets_[0].x : targets_[3].y - targets_[0].y;
            if (std::abs(offset) < 0.003 || (step_ % 2 == 0 && offset * opposite >= 0)) {
                rejected_ = true;
                return {};
            }
        }
        targets_[step_++] = {x, y};
        if (step_ < 5) return {};
        if (!restore(targets_)) {
            reset();
            rejected_ = true;
            return {};
        }
    }
    if (step_ != 5) return {};
    const auto raw = independent(*sample - origin_);
    const auto median = [](double a, double b, double c) {
        return std::clamp(c, std::min(a, b), std::max(a, b));
    };
    const cv::Point2d d(median(recent_[0].x, recent_[1].x, raw.x),
                        median(recent_[0].y, recent_[1].y, raw.y));
    recent_[0] = recent_[1];
    recent_[1] = raw;
    const auto axis = [&](double v, double negative, double positive) {
        const double span = std::max(0.008, std::abs(v * positive > 0 ? positive : negative));
        const double quiet = std::clamp(settings.deadzone, 0.0, 0.6);
        const double t = std::clamp((std::abs(v) / span - quiet) / (1 - quiet), 0.0, 1.0);
        return std::copysign(t * (0.5 + 0.5 * t), v * positive);
    };
    const auto target = [&](int i) { return independent(targets_[i] - targets_[0]); };
    const cv::Point2d mapped(axis(d.x, target(1).x, target(2).x),
                             axis(d.y, target(4).y, target(3).y));
    const double smooth = std::clamp(settings.smoothing, 0.0, 1.0);
    // A small stationary band at any fixation prevents texture noise from
    // continually moving the camera. Always accept a true return to center.
    const auto hold = [smooth](double value, double rest) {
        return value == 0 || std::abs(value - rest) > 0.055 * smooth ? value : rest;
    };
    resting_ = {hold(mapped.x, resting_.x), hold(mapped.y, resting_.y)};
    const auto delta = resting_ - filtered_;
    const double distance = cv::norm(delta);
    const double dt = std::clamp(dtSeconds, 1.0 / 240.0, 0.08);
    const double rate = 3.5 + 19.0 * (1 - smooth) * (1 - smooth) + 6.0 * std::min(distance, 1.0);
    const double gain = 1.0 - std::exp(-dt * rate);
    filtered_ += delta * std::min(gain, (6.0 - 3.6 * smooth) * dt / std::max(distance, 0.001));
    if (std::abs(filtered_.x - resting_.x) < 0.002) filtered_.x = resting_.x;
    if (std::abs(filtered_.y - resting_.y) < 0.002) filtered_.y = resting_.y;
    return filtered_;
}

void GazeTracker::resetMotion() {
    calibration.clearFilter();
    centerCount_ = -1;
    lastValidMs_ = -1000;
    gaze_ = {};
}

void GazeTracker::requestCenter() {
    if (calibration.step() == 5) centerCount_ = 0;
}

GazeAngles GazeTracker::process(EyeSample sample, double captureMs) {
    const double dt = lastFrameMs_ < 0 ? 1./30 :
        std::clamp((captureMs - lastFrameMs_) / 1000., 1./240, 0.08);
    lastFrameMs_ = captureMs;
    if (captureMs - lastValidMs_ > 300) calibration.clearFilter();
    auto value = calibration.update(sample, dt, settings);
    if (centering()) {
        if (!value) centerCount_ = 0;
        else {
            centerSamples_[centerCount_++] = *sample;
            if (centerCount_ == static_cast<int>(centerSamples_.size())) {
                const auto median = [&](bool x) {
                    std::array<double, 7> axis{};
                    for (size_t i = 0; i < axis.size(); ++i)
                        axis[i] = x ? centerSamples_[i].x : centerSamples_[i].y;
                    std::sort(axis.begin(), axis.end());
                    return axis[3];
                };
                calibration.center({median(true), median(false)});
                centerCount_ = -1;
                ++centers_;
            }
        }
        gaze_ = {};
        return {};
    }
    if (value) {
        lastValidMs_ = captureMs;
        gaze_ = *value;
    } else if (captureMs - lastValidMs_ > 125) {
        gaze_ *= std::exp(-9.0 * dt);
        if (cv::norm(gaze_) < 0.005) gaze_ = {};
    }
    return {gaze_.x == 0 ? 0. : gaze_.x * settings.horizontal * (settings.invertHorizontal ? -1 : 1),
            gaze_.y == 0 ? 0. : gaze_.y * settings.vertical * (settings.invertVertical ? -1 : 1)};
}

}  // namespace drivesight::vision
