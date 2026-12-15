#include "drivesight/core/response_curve.hpp"

#include "drivesight/core/types.hpp"

#include <algorithm>
#include <cmath>

namespace drivesight {

namespace {
constexpr double kMinPointGap = 1e-3;
}

ResponseCurve::ResponseCurve() {
    points_ = {{-1.0, -1.0}, {0.0, 0.0}, {1.0, 1.0}};
    updateTangents();
}

ResponseCurve ResponseCurve::linear() {
    return ResponseCurve();
}

ResponseCurve ResponseCurve::softSCurve() {
    ResponseCurve curve;
    curve.points_ = {{-1.0, -1.0}, {-0.5, -0.32}, {0.0, 0.0}, {0.5, 0.32}, {1.0, 1.0}};
    curve.updateTangents();
    return curve;
}

bool ResponseCurve::isValid(const std::vector<Point>& points) {
    if (points.size() < 2) {
        return false;
    }
    if (std::abs(points.front().x + 1.0) > 1e-9 || std::abs(points.back().x - 1.0) > 1e-9) {
        return false;
    }
    for (std::size_t i = 0; i < points.size(); ++i) {
        if (points[i].x < -1.0 || points[i].x > 1.0 || points[i].y < -1.0 || points[i].y > 1.0) {
            return false;
        }
        if (i > 0) {
            if (points[i].x <= points[i - 1].x) {
                return false;
            }
        }
    }
    return true;
}

bool ResponseCurve::setPoints(std::vector<Point> points) {
    std::sort(points.begin(), points.end(), [](const Point& a, const Point& b) { return a.x < b.x; });
    if (!isValid(points)) {
        return false;
    }
    points_ = std::move(points);
    updateTangents();
    return true;
}

bool ResponseCurve::addPoint(double x, double y) {
    x = clampValue(x, -1.0, 1.0);
    y = clampValue(y, -1.0, 1.0);
    // Use a small inset so interior points never land on an endpoint.
    if (x <= -1.0 + kMinPointGap || x >= 1.0 - kMinPointGap) {
        return false;
    }
    std::vector<Point> candidate = points_;
    const auto it = std::lower_bound(candidate.begin(), candidate.end(), x,
                                     [](const Point& p, double value) { return p.x < value; });
    if (it != candidate.end() && std::abs(it->x - x) < kMinPointGap) {
        return false;
    }
    if (it != candidate.begin() && std::abs((it - 1)->x - x) < kMinPointGap) {
        return false;
    }
    candidate.insert(it, {x, y});
    points_ = std::move(candidate);
    updateTangents();
    return true;
}

bool ResponseCurve::movePoint(std::size_t index, double x, double y) {
    if (index >= points_.size()) {
        return false;
    }
    y = clampValue(y, -1.0, 1.0);
    if (index == 0) {
        x = -1.0;
    } else if (index == points_.size() - 1) {
        x = 1.0;
    } else {
        const double lower = points_[index - 1].x + kMinPointGap;
        const double upper = points_[index + 1].x - kMinPointGap;
        x = clampValue(x, lower, upper);
    }
    points_[index] = {x, y};
    updateTangents();
    return true;
}

bool ResponseCurve::removePoint(std::size_t index) {
    if (index == 0 || index + 1 >= points_.size()) {
        return false;
    }
    points_.erase(points_.begin() + static_cast<std::ptrdiff_t>(index));
    updateTangents();
    return true;
}

void ResponseCurve::updateTangents() {
    const std::size_t count = points_.size();
    tangents_.assign(count, 0.0);
    if (count < 2) {
        return;
    }

    // Shape-preserving PCHIP tangents (Fritsch-Carlson). They keep the curve
    // smooth without overshooting between control points.
    std::vector<double> slopes(count - 1, 0.0);
    for (std::size_t i = 0; i + 1 < count; ++i) {
        slopes[i] = (points_[i + 1].y - points_[i].y) / (points_[i + 1].x - points_[i].x);
    }
    for (std::size_t i = 1; i + 1 < count; ++i) {
        if (slopes[i - 1] * slopes[i] <= 0.0) {
            tangents_[i] = 0.0;
        } else {
            const double w1 = 2.0 * (points_[i + 1].x - points_[i].x) + (points_[i].x - points_[i - 1].x);
            const double w2 = (points_[i + 1].x - points_[i].x) + 2.0 * (points_[i].x - points_[i - 1].x);
            tangents_[i] = (w1 + w2) / (w1 / slopes[i - 1] + w2 / slopes[i]);
        }
    }
    tangents_[0] = slopes[0];
    tangents_[count - 1] = slopes[count - 2];
}

double ResponseCurve::evaluate(double x) const {
    x = clampValue(x, -1.0, 1.0);
    if (points_.empty()) {
        return x;
    }
    if (x <= points_.front().x) {
        return clampValue(points_.front().y, -1.0, 1.0);
    }
    if (x >= points_.back().x) {
        return clampValue(points_.back().y, -1.0, 1.0);
    }

    const auto upper = std::upper_bound(points_.begin(), points_.end(), x,
                                        [](double value, const Point& p) { return value < p.x; });
    const std::size_t i = static_cast<std::size_t>(std::distance(points_.begin(), upper) - 1);
    const Point& p0 = points_[i];
    const Point& p1 = points_[i + 1];
    const double h = p1.x - p0.x;
    const double t = (x - p0.x) / h;

    const double t2 = t * t;
    const double t3 = t2 * t;
    const double h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
    const double h10 = t3 - 2.0 * t2 + t;
    const double h01 = -2.0 * t3 + 3.0 * t2;
    const double h11 = t3 - t2;

    const double y = h00 * p0.y + h10 * h * tangents_[i] + h01 * p1.y + h11 * h * tangents_[i + 1];
    return clampValue(y, -1.0, 1.0);
}

}  // namespace drivesight
