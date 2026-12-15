#include "drivesight/core/rotation.hpp"
#include "drivesight/core/types.hpp"
#include "drivesight/vision/camera.hpp"
#include "drivesight/vision/face_detector.hpp"
#include "drivesight/vision/head_pose_solver.hpp"
#include "drivesight/vision/tracking_engine.hpp"

#include <opencv2/calib3d.hpp>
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

cv::Mat toCvMatrix(const RotationMatrix& rotation) {
    cv::Mat result(3, 3, CV_64F);
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            result.at<double>(row, col) = rotation.at(row, col);
        }
    }
    return result;
}

void testSyntheticPoseSolve() {
    const std::array<cv::Point3d, 5> modelPoints = {
        cv::Point3d(-32.0, 0.0, 0.0),
        cv::Point3d(32.0, 0.0, 0.0),
        cv::Point3d(0.0, 48.0, -25.0),
        cv::Point3d(-29.0, 82.0, -5.0),
        cv::Point3d(29.0, 82.0, -5.0),
    };

    const cv::Size imageSize(1280, 720);
    const double fovDeg = 60.0;
    const double focal = (imageSize.width * 0.5) / std::tan(fovDeg * 0.5 * kDegToRad);
    cv::Mat cameraMatrix = (cv::Mat_<double>(3, 3) << focal, 0.0, imageSize.width * 0.5,
                                                      0.0, focal, imageSize.height * 0.5,
                                                      0.0, 0.0, 1.0);
    cv::Mat distortion = cv::Mat::zeros(1, 4, CV_64F);

    const EulerAnglesDeg expectedAngles{12.0, -8.0, 5.0};
    const Vec3 expectedCameraTranslation{-20.0, 15.0, 600.0};
    const RotationMatrix expectedRotation = cameraRotationFromCanonical(expectedAngles);
    const cv::Mat rotationCv = toCvMatrix(expectedRotation);
    cv::Mat rvec;
    cv::Rodrigues(rotationCv, rvec);
    cv::Mat tvec = (cv::Mat_<double>(3, 1) << expectedCameraTranslation.x,
                                                expectedCameraTranslation.y,
                                                expectedCameraTranslation.z);

    std::vector<cv::Point3d> objectPoints(modelPoints.begin(), modelPoints.end());
    std::vector<cv::Point2d> projected;
    cv::projectPoints(objectPoints, rvec, tvec, cameraMatrix, distortion, projected);

    FaceDetection synthetic;
    synthetic.found = true;
    synthetic.score = 0.95f;
    synthetic.box = cv::Rect2f(550, 250, 180, 220);
    for (std::size_t i = 0; i < projected.size(); ++i) {
        synthetic.landmarks[i] = {projected[i].x, projected[i].y};
    }

    const HeadPoseSolver solver(fovDeg);
    const HeadPoseEstimate estimate = solver.solve(synthetic, imageSize);
    if (!estimate.valid) {
        ++g_failures;
        std::cerr << "Synthetic pose solve failed: " << estimate.failureReason << '\n';
        return;
    }
    CHECK_NEAR(estimate.pose.yawDeg, expectedAngles.yawDeg, 0.2);
    CHECK_NEAR(estimate.pose.pitchDeg, expectedAngles.pitchDeg, 0.2);
    CHECK_NEAR(estimate.pose.rollDeg, expectedAngles.rollDeg, 0.2);
    // Canonical translation negates the camera-frame vector (camera faces the driver).
    CHECK_NEAR(estimate.pose.xMm, -expectedCameraTranslation.x, 0.5);
    CHECK_NEAR(estimate.pose.yMm, -expectedCameraTranslation.y, 0.5);
    CHECK_NEAR(estimate.pose.zMm, -expectedCameraTranslation.z, 0.5);
    CHECK_NEAR(estimate.reprojectionErrorPx, 0.0, 0.1);
    CHECK(estimate.pose.confidence > 0.8);
    CHECK(estimate.pose.valid);
}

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
    CHECK(measureEyes(working, detection).has_value());
    CHECK(!measureEyes(cv::Mat::zeros(working.size(), CV_8UC3), detection));
    for (int mode = 0; mode < 3; ++mode) {
        drivesight::Pose6D head{};
        head.valid = true;
        head.yawDeg = 20; head.pitchDeg = -10; head.rollDeg = 3;
        head.xMm = 8; head.yMm = 9; head.zMm = 10;
        const cv::Point2d direction(1, -1);
        const auto moving = composeOutput(head, mode, direction, false);
        CHECK(moving.yawDeg == (mode == 0 ? 20 : mode == 1 ? 25 : 30));
        const auto zero = composeOutput(head, mode, direction, true);
        CHECK(zero.valid && zero.yawDeg == 0 && zero.pitchDeg == 0 && zero.rollDeg == 0);
        CHECK(zero.xMm == 0 && zero.yMm == 0 && zero.zMm == 0);
        CHECK(composeOutput(head, mode, {}, true).valid);
    }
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
    CHECK(gaze && std::abs(gaze->x - 1) < 1e-5 && std::abs(gaze->y - 0.38 / 0.88) < 1e-5);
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
    CHECK(calibration.rejected() && calibration.step() == 0);

    HeadPoseSolver solver(60.0);
    const HeadPoseEstimate estimate = solver.solve(detection, working.size());
    if (!estimate.valid) {
        ++g_failures;
        std::cerr << "Static image pose solve failed: " << estimate.failureReason
                  << " (reprojection=" << estimate.reprojectionErrorPx << " px)\n";
        return;
    }
    std::cout << "Solved raw pose: yaw=" << estimate.pose.yawDeg
              << " pitch=" << estimate.pose.pitchDeg
              << " roll=" << estimate.pose.rollDeg
              << " confidence=" << estimate.pose.confidence
              << " reprojection=" << estimate.reprojectionErrorPx << " px\n";
    CHECK(estimate.pose.confidence > 0.4);
    CHECK(estimate.reprojectionErrorPx < 10.0);
    CHECK(std::isfinite(estimate.pose.yawDeg));
    CHECK(std::isfinite(estimate.pose.pitchDeg));
    CHECK(std::isfinite(estimate.pose.rollDeg));
}

}  // namespace

int main(int argc, char** argv) {
    const std::string modelPath = argc > 1 ? argv[1] : "";
    const std::string imagePath = argc > 2 ? argv[2] : "";
    if (modelPath.empty() || imagePath.empty()) {
        std::cerr << "Usage: drive_sight_vision_tests <model.onnx> <portrait.jpg>\n";
        return 2;
    }

    std::cout << "[RUN] synthetic PnP pose solve\n";
    testSyntheticPoseSolve();

    std::cout << "[RUN] static image YuNet detection and PnP\n";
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
