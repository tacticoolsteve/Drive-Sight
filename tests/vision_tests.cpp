#include "drivesight/core/types.hpp"
#include "drivesight/vision/camera.hpp"
#include "drivesight/vision/face_detector.hpp"
#include "drivesight/vision/tracking_engine.hpp"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace drivesight;
using namespace drivesight::vision;

int g_failures = 0;

void checkNear(double actual,
               double expected,
               double tolerance,
               const char* expression,
               int line) {
    if (!std::isfinite(actual) || std::abs(actual - expected) > tolerance) {
        ++g_failures;
        std::cerr << "vision_tests.cpp:" << line << ": check failed: " << expression
                  << " (actual=" << actual << ", expected=" << expected
                  << ", tolerance=" << tolerance << ")\n";
    }
}

#define CHECK(expression) \
    do { \
        if (!(expression)) { \
            ++g_failures; \
            std::cerr << "vision_tests.cpp:" << __LINE__ << ": check failed: " #expression << '\n'; \
        } \
    } while (false)

#define CHECK_NEAR(actual, expected, tolerance) \
    checkNear((actual), (expected), (tolerance), #actual, __LINE__)

void testStaticImageDetection(const std::string& modelPath, const std::string& imagePath) {
    FaceDetector detector(modelPath, 0.6f);
    cv::Mat image = cv::imread(imagePath);
    if (image.empty()) {
        ++g_failures;
        std::cerr << "Could not read test image: " << imagePath << '\n';
        return;
    }
    std::cout << "Test image: " << image.cols << 'x' << image.rows << '\n';

    FaceDetection detection = detector.detect(image);
    // If the face is very large, also test at a typical webcam face scale.
    cv::Mat working = image;
    if (!detection.found && image.cols > 640) {
        cv::resize(image, working, cv::Size(480, 320));
        detection = detector.detect(working);
    }
    if (!detection.found) {
        ++g_failures;
        std::cerr << "YuNet did not detect a face in the test image\n";
        return;
    }
    std::cout << "Face score=" << detection.score << " box=(" << detection.box.x << ','
              << detection.box.y << ' ' << detection.box.width << 'x' << detection.box.height << ")\n";
    std::cout << "Landmarks (rx,ry / lx,ly / nose / rmouth / lmouth):";
    for (const auto& point : detection.landmarks) {
        std::cout << " (" << point.x << ',' << point.y << ')';
    }
    std::cout << '\n';
    CHECK(detection.score > 0.6f);
    const auto original = measureEyes(working, detection);
    CHECK(original.has_value());
    // With fixed face landmarks, block one patch and confirm the other
    // still works and matches the correct anatomical side.
    for (int blocked : {0, 1}) {
        auto masked = working.clone();
        const auto& p = detection.landmarks[blocked];
        const int r = cvRound((detection.landmarks[1].x - detection.landmarks[0].x)*0.30);
        cv::rectangle(masked, {cvRound(p.x)-r,cvRound(p.y)-r,2*r,2*r}, cv::Scalar(), cv::FILLED);
        const auto selected = blocked == 0 ? EyeSource::Left : EyeSource::Right;
        auto single = measureEyes(masked, detection, selected);
        auto baseline = measureEyes(working, detection, selected);
        CHECK(single && baseline && cv::norm(*single - *baseline) < 1e-9);
        CHECK(!measureEyes(masked, detection, blocked == 0 ? EyeSource::Right : EyeSource::Left));
        CHECK(!measureEyes(masked, detection));
    }
    // Translate the static photo and detections together through fractional
    // pixels. The same eyes should yield the same normalized measurement.
    double maxShift = 0;
    for (double dx : {0.25, 0.50, 0.75, 1.0}) {
        cv::Mat translated;
        cv::warpAffine(working, translated, cv::Matx23d(1,0,dx,0,1,-dx), working.size());
        auto shifted = detection;
        for (auto& point : shifted.landmarks) {
            point.x += dx;
            point.y -= dx;
        }
        const auto sample = measureEyes(translated, shifted);
        CHECK(sample.has_value());
        if (sample && original) maxShift = std::max(maxShift, cv::norm(*original - *sample));
    }
    std::cout << "Largest eye measurement change after translation: " << maxShift << '\n';
    CHECK(maxShift < 0.0015);
    CHECK(!measureEyes(cv::Mat::zeros(working.size(), CV_8UC3), detection));
    EyeCalibration calibration;
    for (auto point : {cv::Point2d(), cv::Point2d(0.01, 0), cv::Point2d(-0.01, 0),
                       cv::Point2d(0, -0.01), cv::Point2d(0, 0.01)}) {
        calibration.capture();
        for (int i = 0; i < 12; ++i) calibration.update(point);
    }
    CHECK(calibration.step() == 5);
    CHECK(!calibration.update({}));
    EyeCalibration restored;
    CHECK(restored.restore(calibration.targets()));
    CHECK(!restored.restore({}));
    restored.center({-0.012, 0.007});
    CHECK(cv::norm(*restored.update(cv::Point2d(-0.012, 0.007))) == 0);
    EyeSample gaze;
    for (int i = 0; i < 120; ++i) gaze = calibration.update(cv::Point2d(-0.02, -0.005));
    CHECK(gaze && std::abs(gaze->x - 1) < 1e-5 && gaze->y > 0.20 && gaze->y < 0.28);
    calibration.clearFilter();
    CHECK(cv::norm(*calibration.update(cv::Point2d(0.03, 0.02))) == 0);
    CHECK(cv::norm(*calibration.update(cv::Point2d(0, 0))) == 0);
    for (int fps : {15, 30, 60}) {
        calibration.clearFilter();
        for (int i = 0; i < fps; ++i) {
            const auto stable = calibration.update(cv::Point2d((i % 2 ? 1 : -1) * 0.0017, 0), 1.0/fps);
            CHECK(stable && cv::norm(*stable) == 0);
        }
        for (int i = 0; i < fps; ++i)
            gaze = calibration.update(cv::Point2d(-0.01, 0), 1.0/fps);
        CHECK(gaze && gaze->x > 0.99);
    }
    calibration.update({});
    calibration.center({0,0});
    const auto centered = calibration.update(cv::Point2d(0.001, -0.001));
    CHECK(centered && cv::norm(*centered) == 0);
    calibration.reset();
    calibration.capture();
    for (int i = 0; i < 91; ++i) calibration.update({});
    CHECK(!calibration.collecting() && calibration.rejected());
    calibration.capture();
    for (int i = 0; i < 11; ++i) calibration.update(cv::Point2d());
    CHECK(calibration.progress() == 11);
    calibration.update(cv::Point2d(0.1, 0.1));
    CHECK(calibration.step() == 1);
    calibration.reset();
    for (int i = 0; i < 5; ++i) {
        calibration.capture();
        for (int j = 0; j < 12; ++j) calibration.update(cv::Point2d());
    }
    CHECK(calibration.rejected() && calibration.step() == 1);

    GazeTracker tracker;
    const EyeTargets skewed{{{0,0},{0.02,0.005},{-0.02,-0.005},{0.002,-0.01},{-0.002,0.01}}};
    CHECK(tracker.calibration.restore(skewed));
    double time = 0;
    auto step = [&](EyeSample p) { return tracker.process(p, time += 33); };
    GazeAngles output;
    for (int i = 0; i < 70; ++i) output = step(skewed[2]);
    CHECK_NEAR(output.yawDeg, 14, .01);
    CHECK_NEAR(output.pitchDeg, 0, .01);
    CHECK_NEAR(step({}).yawDeg, 14, .01);
    for (int i = 0; i < 40; ++i) output = step({});
    CHECK_NEAR(output.yawDeg, 0, .01);
    tracker.settings.invertVertical = true;
    tracker.settings.vertical = 5;
    for (int i = 0; i < 60; ++i) output = step(skewed[3]);
    CHECK_NEAR(output.yawDeg, 0, .01);
    CHECK_NEAR(output.pitchDeg, -5, .01);
    tracker.requestCenter();
    for (int i = 0; i < 7; ++i) step(i == 3 ? skewed[2] : skewed[3]);
    CHECK(tracker.centerCount() == 1 && !tracker.centering());
    for (int i = 0; i < 60; ++i) output = step(skewed[3]);
    CHECK_NEAR(output.yawDeg, 0, .01);
    CHECK_NEAR(output.pitchDeg, 0, .01);
}

}  // namespace

int main(int argc, char** argv) {
    const std::string modelPath = argc > 1 ? argv[1] : "";
    const std::string imagePath = argc > 2 ? argv[2] : "";
    if (modelPath.empty() || imagePath.empty()) {
        std::cerr << "Usage: drive_sight_vision_tests <model.onnx> <portrait.jpg>\n";
        return 2;
    }

    std::cout << "[RUN] YuNet, binocular gaze and calibration\n";
    testStaticImageDetection(modelPath, imagePath);

    const auto cameras = TrackingEngine::enumerateCameras();
    std::cout << "Enumerated cameras: " << cameras.size() << '\n';

    bool badModelThrew = false;
    try {
        FaceDetector missing("/nonexistent/drivesight-model.onnx");
    } catch (const std::exception&) {
        badModelThrew = true;
    }
    if (!badModelThrew) {
        ++g_failures;
        std::cerr << "Expected missing model path to throw\n";
    }

    if (g_failures != 0) {
        std::cerr << g_failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "All vision checks passed\n";
    return 0;
}
