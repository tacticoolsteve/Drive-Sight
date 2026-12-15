#include "drivesight/vision/head_pose_solver.hpp"

#include "drivesight/core/rotation.hpp"

#include <opencv2/calib3d.hpp>

#include <array>
#include <cmath>
#include <vector>

namespace drivesight::vision {

namespace {

// Generic adult face geometry in millimetres, matching YuNet's landmark order.
// Face frame: +X image right, +Y down, +Z into the head. The nose tip sits
// toward the camera (negative Z) because it protrudes from the eye plane.
const std::array<cv::Point3d, 5> kFaceModelPoints = {
    cv::Point3d(-32.0, 0.0, 0.0),      // right eye (appears left in image)
    cv::Point3d(32.0, 0.0, 0.0),       // left eye (appears right in image)
    cv::Point3d(0.0, 48.0, -25.0),     // nose tip
    cv::Point3d(-29.0, 82.0, -5.0),    // right mouth corner
    cv::Point3d(29.0, 82.0, -5.0),     // left mouth corner
};

// The generic five-point face model cannot be rigidly fitted to every face.
// This limit rejects clearly inconsistent solves while allowing normal facial
// variation, glasses, and expressions.
constexpr double kMaxReprojectionErrorPx = 15.0;

drivesight::RotationMatrix fromCvRotation(const cv::Mat& rotation) {
    drivesight::RotationMatrix result;
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            result.at(row, col) = rotation.at<double>(row, col);
        }
    }
    return result;
}

}  // namespace

HeadPoseSolver::HeadPoseSolver(double horizontalFovDeg) {
    setHorizontalFovDeg(horizontalFovDeg);
}

void HeadPoseSolver::setHorizontalFovDeg(double horizontalFovDeg) {
    horizontalFovDeg_ = drivesight::clampValue(horizontalFovDeg, 20.0, 140.0);
}

HeadPoseEstimate HeadPoseSolver::solve(const FaceDetection& detection, cv::Size imageSize) const {
    HeadPoseEstimate estimate;
    if (!detection.found) {
        estimate.failureReason = "No face detected";
        return estimate;
    }
    if (imageSize.width <= 0 || imageSize.height <= 0) {
        estimate.failureReason = "Invalid image size";
        return estimate;
    }

    const auto& lm = detection.landmarks;
    const double eyeDistance = std::hypot(lm[1].x - lm[0].x, lm[1].y - lm[0].y);
    const double mouthDistance = std::hypot(lm[4].x - lm[3].x, lm[4].y - lm[3].y);
    if (!std::isfinite(eyeDistance) || !std::isfinite(mouthDistance) ||
        eyeDistance < 12.0 || mouthDistance < 8.0) {
        estimate.failureReason = "Face is too small or landmarks are unreliable";
        return estimate;
    }
    cv::Rect2f bounds(0.0f, 0.0f, static_cast<float>(imageSize.width), static_cast<float>(imageSize.height));
    for (const auto& point : lm) {
        if (!bounds.contains(cv::Point2f(static_cast<float>(point.x), static_cast<float>(point.y)))) {
            estimate.failureReason = "Facial landmarks fall outside the frame";
            return estimate;
        }
    }

    const double focal = (static_cast<double>(imageSize.width) * 0.5) /
                         std::tan(horizontalFovDeg_ * 0.5 * drivesight::kDegToRad);
    const double cx = static_cast<double>(imageSize.width) * 0.5;
    const double cy = static_cast<double>(imageSize.height) * 0.5;
    cv::Mat cameraMatrix = (cv::Mat_<double>(3, 3) << focal, 0.0, cx,
                                                      0.0, focal, cy,
                                                      0.0, 0.0, 1.0);
    cv::Mat distortion = cv::Mat::zeros(1, 4, CV_64F);

    std::vector<cv::Point3d> objectPoints(kFaceModelPoints.begin(), kFaceModelPoints.end());
    std::vector<cv::Point2d> imagePoints;
    imagePoints.reserve(5);
    for (const auto& point : lm) {
        imagePoints.emplace_back(point.x, point.y);
    }

    cv::Mat rvec;
    cv::Mat tvec;
    try {
        if (!cv::solvePnP(objectPoints, imagePoints, cameraMatrix, distortion,
                          rvec, tvec, false, cv::SOLVEPNP_SQPNP)) {
            estimate.failureReason = "PnP solver did not return a pose";
            return estimate;
        }
    } catch (const cv::Exception& exception) {
        estimate.failureReason = exception.what();
        return estimate;
    }

    if (tvec.rows != 3 || tvec.cols != 1 || rvec.rows != 3 || rvec.cols != 1) {
        estimate.failureReason = "PnP returned an invalid pose format";
        return estimate;
    }
    const double distanceZ = tvec.at<double>(2);
    if (!std::isfinite(distanceZ) || distanceZ < 50.0 || distanceZ > 5000.0) {
        estimate.failureReason = "Estimated face distance is out of range";
        return estimate;
    }

    std::vector<cv::Point2d> projected;
    cv::projectPoints(objectPoints, rvec, tvec, cameraMatrix, distortion, projected);
    double squaredError = 0.0;
    for (std::size_t i = 0; i < projected.size(); ++i) {
        const double dx = projected[i].x - imagePoints[i].x;
        const double dy = projected[i].y - imagePoints[i].y;
        squaredError += dx * dx + dy * dy;
    }
    const double rmse = std::sqrt(squaredError / static_cast<double>(projected.size()));
    estimate.reprojectionErrorPx = rmse;

    cv::Mat rotation;
    cv::Rodrigues(rvec, rotation);
    const drivesight::RotationMatrix cameraRotation = fromCvRotation(rotation);
    const drivesight::EulerAnglesDeg angles =
        drivesight::canonicalFromCameraRotation(cameraRotation);
    const drivesight::Vec3 canonicalTranslation = drivesight::cameraToCanonicalTranslation(
        {tvec.at<double>(0), tvec.at<double>(1), tvec.at<double>(2)});

    const double geometryQuality = drivesight::clampValue(1.0 - rmse / 20.0, 0.0, 1.0);
    const double confidence = drivesight::clampValue(
        static_cast<double>(detection.score) * geometryQuality, 0.0, 1.0);

    Pose6D pose;
    pose.yawDeg = angles.yawDeg;
    pose.pitchDeg = angles.pitchDeg;
    pose.rollDeg = angles.rollDeg;
    pose.xMm = canonicalTranslation.x;
    pose.yMm = canonicalTranslation.y;
    pose.zMm = canonicalTranslation.z;
    pose.confidence = confidence;
    pose.valid = rmse <= kMaxReprojectionErrorPx && confidence > 0.1;
    estimate.pose = pose;
    estimate.valid = pose.valid;
    if (!pose.valid) {
        estimate.failureReason = "Pose solution did not meet quality thresholds";
    }
    return estimate;
}

}  // namespace drivesight::vision
