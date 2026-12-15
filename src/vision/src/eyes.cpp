#include "drivesight/vision/eyes.hpp"
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>

namespace drivesight::vision {

EyeSample measureEyes(const cv::Mat& frame, const FaceDetection& face) {
    if (!face.found || frame.empty() || frame.type() != CV_8UC3) return {};
    const auto landmark = [&](int i) {
        return cv::Point2d(face.landmarks[i].x, face.landmarks[i].y);
    };
    const auto line = landmark(1) - landmark(0);
    const double span = cv::norm(line);
    if (span < 60 || line.x < 0.85 * span) return {};
    const cv::Point2d horizontal = line / span;
    const cv::Point2d vertical(-horizontal.y, horizontal.x);
    cv::Point2d sum;
    for (int i = 0; i < 2; ++i) {
        const cv::Point2d center = landmark(i);
        const int w = cvRound(span * 0.44) | 1;
        const int h = cvRound(span * 0.22) | 1;
        const cv::Rect roi(cvRound(center.x) - w / 2, cvRound(center.y) - h / 2, w, h);
        if ((roi & cv::Rect({}, frame.size())) != roi) return {};
        cv::Mat gray;
        cv::cvtColor(frame(roi), gray, cv::COLOR_BGR2GRAY);
        cv::GaussianBlur(gray, gray, {3, 3}, 0);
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
        const cv::Point2d eye(offset.dot(horizontal) / span, offset.dot(vertical) / span);
        if (i && cv::norm(sum - eye) > 0.065) return {};
        sum += eye;
    }
    return sum * 0.5;
}

Pose6D composeOutput(Pose6D head, int mode, EyeSample gaze, bool centering) {
    if (centering) {
        Pose6D neutral{};
        neutral.valid = true;
        return neutral;
    }
    if (mode == 1) {
        head = {};
        head.valid = gaze.has_value();
    }
    if (mode != 0 && gaze && head.valid) {
        head.yawDeg += gaze->x * (mode == 1 ? 25 : 10);
        head.pitchDeg += gaze->y * (mode == 1 ? 15 : 6);
    }
    return head;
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

EyeSample EyeCalibration::update(EyeSample sample) {
    if (collecting_ && ++attempts_ > 90) {
        rejected_ = true;
        collecting_ = false;
    }
    if (!sample) {
        count_ = 0;
        filtered_.reset();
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
        targets_[step_++] = {x, y};
        if (step_ < 5) return {};
        // Center, left, right, top, bottom. Reject indistinguishable directions.
        for (int i = 1; i <= 3; i += 2) {
            const auto a = targets_[i] - targets_[0];
            const auto b = targets_[i + 1] - targets_[0];
            const double left = i == 1 ? a.x : a.y;
            const double right = i == 1 ? b.x : b.y;
            if (left * right >= 0 || std::min(std::abs(left), std::abs(right)) < 0.003) {
                reset();
                rejected_ = true;
                return {};
            }
        }
    }
    if (step_ != 5) return {};
    const auto d = *sample - targets_[0];
    const auto axis = [](double v, double negative, double positive) {
        const double ratio = v * positive > 0 ? v / positive : -v / negative;
        return std::copysign(std::clamp((std::abs(ratio) - 0.12) / 0.88, 0.0, 1.0), ratio);
    };
    const cv::Point2d mapped(axis(d.x, targets_[1].x-targets_[0].x, targets_[2].x-targets_[0].x),
                             axis(d.y, targets_[4].y-targets_[0].y, targets_[3].y-targets_[0].y));
    filtered_ = filtered_ ? *filtered_ * 0.85 + mapped * 0.15 : mapped;
    return filtered_;
}

}  // namespace drivesight::vision
