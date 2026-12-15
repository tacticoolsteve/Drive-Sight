#pragma once

#include "drivesight/core/types.hpp"

#include <array>

namespace drivesight {

// Rotation matrix for the camera coordinate frame:
// +X right in the image, +Y down in the image, +Z away from the camera.
struct RotationMatrix {
    std::array<double, 9> m{1.0, 0.0, 0.0,
                            0.0, 1.0, 0.0,
                            0.0, 0.0, 1.0};

    double& at(int row, int col) { return m[static_cast<std::size_t>(row * 3 + col)]; }
    double at(int row, int col) const { return m[static_cast<std::size_t>(row * 3 + col)]; }
};

struct Vec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

RotationMatrix transpose(const RotationMatrix& value);
RotationMatrix operator*(const RotationMatrix& lhs, const RotationMatrix& rhs);
Vec3 operator*(const RotationMatrix& rotation, const Vec3& vector);

// Builds the camera-frame rotation for canonical Drive-Sight angles.
RotationMatrix cameraRotationFromCanonical(const EulerAnglesDeg& angles);

// Extracts canonical Drive-Sight angles from a camera-frame rotation.
EulerAnglesDeg canonicalFromCameraRotation(const RotationMatrix& rotation);

// Removes the neutral orientation from a raw orientation in SO(3).
RotationMatrix relativeCameraRotation(const RotationMatrix& raw,
                                      const RotationMatrix& neutral,
                                      bool hasNeutral);

// Converts between canonical translation (+X right, +Y up, +Z toward screen)
// and camera coordinates (+X right, +Y down, +Z away from the camera).
Vec3 canonicalToCameraTranslation(const Vec3& canonicalMm);
Vec3 cameraToCanonicalTranslation(const Vec3& cameraMm);

}  // namespace drivesight
