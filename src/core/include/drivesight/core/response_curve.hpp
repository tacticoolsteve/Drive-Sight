#pragma once

#include <vector>

namespace drivesight {

// Piecewise monotone cubic curve over the normalized range [-1, 1].
// Endpoints at x = -1 and x = 1 are mandatory. Interior points can be added,
// moved, or removed through the editing API.
class ResponseCurve {
public:
    struct Point {
        double x = 0.0;
        double y = 0.0;
        bool operator==(const Point&) const = default;
    };

    ResponseCurve();

    static ResponseCurve linear();
    static ResponseCurve softSCurve();

    const std::vector<Point>& points() const { return points_; }
    bool setPoints(std::vector<Point> points);

    // Adds an interior point and keeps x ordering. Endpoints cannot be added.
    bool addPoint(double x, double y);
    bool movePoint(std::size_t index, double x, double y);
    bool removePoint(std::size_t index);

    void reset() { *this = linear(); }

    double evaluate(double x) const;

private:
    static bool isValid(const std::vector<Point>& points);
    void updateTangents();

    std::vector<Point> points_;
    std::vector<double> tangents_;
};

}  // namespace drivesight
