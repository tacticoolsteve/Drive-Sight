#include "drivesight/core/rotation.hpp"

#include <cmath>

namespace drivesight {

RotationMatrix transpose(const RotationMatrix& value) {
    RotationMatrix result;
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            result.at(col, row) = value.at(row, col);
        }
    }
    return result;
}

RotationMatrix operator*(const RotationMatrix& lhs, const RotationMatrix& rhs) {
    RotationMatrix result;
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            double sum = 0.0;
            for (int k = 0; k < 3; ++k) {
                sum += lhs.at(row, k) * rhs.at(k, col);
            }
            result.at(row, col) = sum;
        }
    }
    return result;
}

Vec3 operator*(const RotationMatrix& rotation, const Vec3& vector) {
    return {
        rotation.at(0, 0) * vector.x + rotation.at(0, 1) * vector.y + rotation.at(0, 2) * vector.z,
        rotation.at(1, 0) * vector.x + rotation.at(1, 1) * vector.y + rotation.at(1, 2) * vector.z,
        rotation.at(2, 0) * vector.x + rotation.at(2, 1) * vector.y + rotation.at(2, 2) * vector.z,
    };
}

RotationMatrix cameraRotationFromCanonical(const EulerAnglesDeg& angles) {
    // Camera-frame order: Rz(roll) * Ry(yaw) * Rx(pitch).
    // Canonical signs are opposite for yaw and roll because they turn toward
    // the driver's right, while the camera frame's axes point right/down.
    const double yaw = -angles.yawDeg * kDegToRad;
    const double pitch = angles.pitchDeg * kDegToRad;
    const double roll = -angles.rollDeg * kDegToRad;

    const double cy = std::cos(yaw);
    const double sy = std::sin(yaw);
    const double cp = std::cos(pitch);
    const double sp = std::sin(pitch);
    const double cr = std::cos(roll);
    const double sr = std::sin(roll);

    RotationMatrix result;
    result.at(0, 0) = cr * cy;
    result.at(0, 1) = cr * sy * sp - sr * cp;
    result.at(0, 2) = cr * sy * cp + sr * sp;

    result.at(1, 0) = sr * cy;
    result.at(1, 1) = sr * sy * sp + cr * cp;
    result.at(1, 2) = sr * sy * cp - cr * sp;

    result.at(2, 0) = -sy;
    result.at(2, 1) = cy * sp;
    result.at(2, 2) = cy * cp;
    return result;
}

EulerAnglesDeg canonicalFromCameraRotation(const RotationMatrix& rotation) {
    const double sinYawCam = clampValue(-rotation.at(2, 0), -1.0, 1.0);
    const double yawCam = std::asin(sinYawCam);
    const double pitchCam = std::atan2(rotation.at(2, 1), rotation.at(2, 2));
    const double rollCam = std::atan2(rotation.at(1, 0), rotation.at(0, 0));

    EulerAnglesDeg result;
    result.yawDeg = -yawCam * kRadToDeg;
    result.pitchDeg = pitchCam * kRadToDeg;
    result.rollDeg = -rollCam * kRadToDeg;
    return result;
}

RotationMatrix relativeCameraRotation(const RotationMatrix& raw,
                                      const RotationMatrix& neutral,
                                      bool hasNeutral) {
    if (!hasNeutral) {
        return raw;
    }
    return transpose(neutral) * raw;
}

Vec3 canonicalToCameraTranslation(const Vec3& canonicalMm) {
    // The camera sees the driver, so the driver's right is camera -X, up is
    // camera -Y, and forward (toward the screen) is camera -Z.
    return {-canonicalMm.x, -canonicalMm.y, -canonicalMm.z};
}

Vec3 cameraToCanonicalTranslation(const Vec3& cameraMm) {
    return {-cameraMm.x, -cameraMm.y, -cameraMm.z};
}

}  // namespace drivesight
