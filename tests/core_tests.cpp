#include "drivesight/core/one_euro_filter.hpp"
#include "drivesight/core/protocol.hpp"
#include "drivesight/core/response_curve.hpp"
#include "drivesight/core/rotation.hpp"
#include "drivesight/core/tracking_pipeline.hpp"
#include "drivesight/core/types.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>

namespace {

using namespace drivesight;

int g_failures = 0;

void reportFailure(const char* expression, const char* file, int line) {
    ++g_failures;
    std::cerr << file << ':' << line << ": check failed: " << expression << '\n';
}

void checkNear(double actual,
               double expected,
               double tolerance,
               const char* expression,
               const char* file,
               int line) {
    if (!std::isfinite(actual) || std::abs(actual - expected) > tolerance) {
        ++g_failures;
        std::cerr << file << ':' << line << ": check failed: " << expression
                  << " (actual=" << actual << ", expected=" << expected
                  << ", tolerance=" << tolerance << ")\n";
    }
}

#define CHECK(expr) \
    do { \
        if (!(expr)) reportFailure(#expr, __FILE__, __LINE__); \
    } while (false)

#define CHECK_NEAR(actual, expected, tolerance) \
    checkNear((actual), (expected), (tolerance), #actual, __FILE__, __LINE__)

Pose6D makeRaw(double yaw, double pitch, double roll, double x, double y, double z,
               double confidence = 0.9) {
    Pose6D pose;
    pose.yawDeg = yaw;
    pose.pitchDeg = pitch;
    pose.rollDeg = roll;
    pose.xMm = x;
    pose.yMm = y;
    pose.zMm = z;
    pose.confidence = confidence;
    pose.valid = true;
    return pose;
}

Pose6D synthesizeRaw(const Pose6D& neutral, const EulerAnglesDeg& deltaAngles, const Vec3& deltaCanonical) {
    const RotationMatrix neutralRotation = cameraRotationFromCanonical(
        {neutral.yawDeg, neutral.pitchDeg, neutral.rollDeg});
    const RotationMatrix deltaRotation = cameraRotationFromCanonical(deltaAngles);
    const RotationMatrix rawRotation = neutralRotation * deltaRotation;
    const EulerAnglesDeg rawAngles = canonicalFromCameraRotation(rawRotation);

    const Vec3 neutralCamera = canonicalToCameraTranslation(
        {neutral.xMm, neutral.yMm, neutral.zMm});
    const Vec3 deltaCamera = canonicalToCameraTranslation(deltaCanonical);
    const Vec3 moved = neutralRotation * deltaCamera;
    const Vec3 rawCamera{neutralCamera.x + moved.x, neutralCamera.y + moved.y, neutralCamera.z + moved.z};
    const Vec3 rawCanonical = cameraToCanonicalTranslation(rawCamera);

    Pose6D raw = neutral;
    raw.yawDeg = rawAngles.yawDeg;
    raw.pitchDeg = rawAngles.pitchDeg;
    raw.rollDeg = rawAngles.rollDeg;
    raw.xMm = rawCanonical.x;
    raw.yMm = rawCanonical.y;
    raw.zMm = rawCanonical.z;
    raw.valid = true;
    return raw;
}

double readF64(const std::uint8_t* bytes) {
    std::uint64_t bits = 0;
    for (int i = 0; i < 8; ++i) {
        bits |= static_cast<std::uint64_t>(bytes[i]) << (8 * i);
    }
    return std::bit_cast<double>(bits);
}

std::uint32_t readU32(const std::uint8_t* bytes) {
    std::uint32_t value = 0;
    for (int i = 0; i < 4; ++i) {
        value |= static_cast<std::uint32_t>(bytes[i]) << (8 * i);
    }
    return value;
}

float readF32(const std::uint8_t* bytes) {
    const std::uint32_t bits = readU32(bytes);
    return std::bit_cast<float>(bits);
}

void testRotationRoundTrip() {
    const EulerAnglesDeg cases[] = {
        {0.0, 0.0, 0.0},
        {30.0, 0.0, 0.0},
        {-30.0, 0.0, 0.0},
        {0.0, 25.0, 0.0},
        {0.0, -25.0, 0.0},
        {0.0, 0.0, 20.0},
        {0.0, 0.0, -20.0},
        {25.0, 15.0, -10.0},
        {-35.0, -20.0, 12.0},
    };
    for (const auto& expected : cases) {
        const RotationMatrix rotation = cameraRotationFromCanonical(expected);
        const EulerAnglesDeg actual = canonicalFromCameraRotation(rotation);
        CHECK_NEAR(actual.yawDeg, expected.yawDeg, 1e-8);
        CHECK_NEAR(actual.pitchDeg, expected.pitchDeg, 1e-8);
        CHECK_NEAR(actual.rollDeg, expected.rollDeg, 1e-8);
    }

    // Positive canonical yaw turns the nose toward the driver's right, which
    // is the camera's negative X direction.
    const RotationMatrix yawRight = cameraRotationFromCanonical({30.0, 0.0, 0.0});
    const Vec3 forward = yawRight * Vec3{0.0, 0.0, -1.0};
    CHECK(forward.x < -0.49);
    CHECK_NEAR(forward.z, -std::cos(30.0 * kDegToRad), 1e-9);

    // Positive pitch looks up: the nose moves toward camera negative Y.
    const RotationMatrix pitchUp = cameraRotationFromCanonical({0.0, 30.0, 0.0});
    const Vec3 pitchForward = pitchUp * Vec3{0.0, 0.0, -1.0};
    CHECK(pitchForward.y < -0.49);
    const auto rightEar = cameraRotationFromCanonical({0, 0, 30}) * Vec3{-1, 0, 0};
    CHECK(rightEar.y > 0.49);
    const auto actual = cameraToCanonicalTranslation({-1,-2,-3});
    CHECK(actual.x == 1 && actual.y == 2 && actual.z == 3);

    const Vec3 camera = canonicalToCameraTranslation({12.0, 34.0, 56.0});
    CHECK_NEAR(camera.x, -12.0, 1e-12);
    CHECK_NEAR(camera.y, -34.0, 1e-12);
    CHECK_NEAR(camera.z, -56.0, 1e-12);
    const Vec3 back = cameraToCanonicalTranslation(camera);
    CHECK_NEAR(back.x, 12.0, 1e-12);
    CHECK_NEAR(back.y, 34.0, 1e-12);
    CHECK_NEAR(back.z, 56.0, 1e-12);

    // Relative rotation removes the neutral orientation exactly.
    const RotationMatrix neutral = cameraRotationFromCanonical({10.0, -8.0, 4.0});
    const RotationMatrix delta = cameraRotationFromCanonical({20.0, 12.0, -6.0});
    const RotationMatrix raw = neutral * delta;
    const EulerAnglesDeg relative = canonicalFromCameraRotation(relativeCameraRotation(raw, neutral, true));
    CHECK_NEAR(relative.yawDeg, 20.0, 1e-8);
    CHECK_NEAR(relative.pitchDeg, 12.0, 1e-8);
    CHECK_NEAR(relative.rollDeg, -6.0, 1e-8);
}

void testResponseCurve() {
    const ResponseCurve linear = ResponseCurve::linear();
    CHECK_NEAR(linear.evaluate(0.0), 0.0, 1e-12);
    CHECK_NEAR(linear.evaluate(0.35), 0.35, 1e-9);
    CHECK_NEAR(linear.evaluate(-0.8), -0.8, 1e-9);
    CHECK_NEAR(linear.evaluate(2.0), 1.0, 1e-12);
    CHECK_NEAR(linear.evaluate(-2.0), -1.0, 1e-12);

    ResponseCurve edited = linear;
    CHECK(edited.addPoint(0.5, 0.25));
    CHECK(edited.points().size() == 4);
    CHECK(!edited.addPoint(1.0, 0.5));
    CHECK(!edited.addPoint(0.5, 0.1));
    CHECK(edited.evaluate(0.5) > 0.15);
    CHECK(edited.evaluate(0.5) < 0.35);
    CHECK(edited.movePoint(2, 0.6, 0.2));
    CHECK_NEAR(edited.points()[2].x, 0.6, 1e-12);
    CHECK(edited.removePoint(2));
    CHECK(!edited.removePoint(0));
    CHECK(edited.points().size() == 3);
    CHECK(!edited.removePoint(edited.points().size() - 1));

    ResponseCurve invalid;
    CHECK(!invalid.setPoints({{-1.0, -1.0}, {1.0, 1.0}, {1.0, 0.5}}));
    CHECK(!invalid.setPoints({{-0.9, -1.0}, {1.0, 1.0}}));

    const ResponseCurve soft = ResponseCurve::softSCurve();
    CHECK_NEAR(soft.evaluate(-1.0), -1.0, 1e-12);
    CHECK_NEAR(soft.evaluate(1.0), 1.0, 1e-12);
    CHECK_NEAR(soft.evaluate(0.0), 0.0, 1e-12);
    double previous = -2.0;
    for (int i = 0; i <= 200; ++i) {
        const double x = -1.0 + 2.0 * i / 200.0;
        const double y = soft.evaluate(x);
        CHECK(y >= previous - 1e-9);
        CHECK(y >= -1.0 && y <= 1.0);
        previous = y;
    }
}

void testOneEuroFilter() {
    OneEuroFilter filter(2.0, 0.0, 1.0);
    CHECK_NEAR(filter.filter(4.0, 0.016), 4.0, 1e-12);
    CHECK(filter.initialized());
    CHECK_NEAR(filter.filter(4.0, 0.016), 4.0, 1e-12);

    OneEuroFilter responsive(12.0, 0.0, 1.0);
    OneEuroFilter calm(1.0, 0.0, 1.0);
    responsive.reset(0.0);
    calm.reset(0.0);
    double responsiveValue = 0.0;
    double calmValue = 0.0;
    for (int i = 0; i < 15; ++i) {
        responsiveValue = responsive.filter(10.0, 1.0 / 60.0);
        calmValue = calm.filter(10.0, 1.0 / 60.0);
    }
    CHECK(responsiveValue > calmValue);
    CHECK(responsiveValue > 9.5);
    CHECK(calmValue > 5.0 && calmValue < 9.5);

    OneEuroFilter jitter(3.0, 0.01, 1.0);
    jitter.reset(0.0);
    double output = 0.0;
    for (int i = 0; i < 300; ++i) {
        const double input = (i % 2 == 0) ? 1.0 : -1.0;
        output = jitter.filter(input, 1.0 / 60.0);
    }
    CHECK(std::abs(output) < 0.5);

    OneEuroFilter resetFilter(2.0);
    resetFilter.reset(7.0);
    CHECK_NEAR(resetFilter.filter(std::numeric_limits<double>::quiet_NaN(), 0.016), 7.0, 1e-12);
}

void testAxisShaping() {
    HeadTrackingSettings settings;
    settings.yaw = {true, false, 1.0, 0.35, 60.0};
    settings.pitch = {true, false, 1.5, 0.0, 60.0};
    settings.roll = {true, true, 1.0, 0.0, 45.0};
    settings.x = {true, false, 1.0, 2.0, 80.0};
    settings.y = {false, false, 2.0, 0.0, 50.0};
    settings.z = {true, true, 1.0, 0.0, 100.0};
    settings.smoothing = 1.0;

    TrackingPipeline pipeline;
    pipeline.setSettings(settings);

    // The first valid sample is returned without filter lag.
    const PipelineResult result = pipeline.process(
        makeRaw(10.0, 8.0, -12.0, 5.0, 20.0, -30.0), 0.0);
    CHECK(result.tracking);
    CHECK(result.pose.valid);
    CHECK_NEAR(result.pose.yawDeg, 10.0 - 0.35, 1e-9);
    CHECK_NEAR(result.pose.pitchDeg, 8.0 * 1.5, 1e-9);
    CHECK_NEAR(result.pose.rollDeg, 12.0, 1e-9);
    CHECK_NEAR(result.pose.xMm, 5.0 - 2.0, 1e-9);
    CHECK_NEAR(result.pose.yMm, 0.0, 1e-12);
    CHECK_NEAR(result.pose.zMm, 30.0, 1e-9);

    TrackingPipeline deadzonePipeline;
    HeadTrackingSettings deadzoneSettings = settings;
    deadzoneSettings.yaw.deadzone = 1.0;
    deadzonePipeline.setSettings(deadzoneSettings);
    const PipelineResult inside = deadzonePipeline.process(makeRaw(0.8, 0.0, 0.0, 0.0, 0.0, 0.0), 0.0);
    CHECK_NEAR(inside.pose.yawDeg, 0.0, 1e-12);

    TrackingPipeline limitPipeline;
    HeadTrackingSettings limitSettings = settings;
    limitSettings.pitch = {true, false, 4.0, 0.0, 60.0};
    limitSettings.yaw = {true, false, 1.0, 0.0, 60.0};
    limitSettings.roll = {true, false, 1.0, 0.0, 45.0};
    limitSettings.x = {true, false, 1.0, 0.0, 80.0};
    limitSettings.z = {true, false, 1.0, 0.0, 100.0};
    limitPipeline.setSettings(limitSettings);
    const PipelineResult clipped = limitPipeline.process(makeRaw(10.0, 100.0, 0.0, 0.0, 0.0, 0.0), 0.0);
    CHECK_NEAR(clipped.pose.pitchDeg, 60.0, 1e-9);

    // A custom curve affects the real pipeline output.
    TrackingPipeline curvePipeline;
    HeadTrackingSettings curveSettings = settings;
    curveSettings.pitch = {true, false, 1.0, 0.0, 60.0};
    curvePipeline.setSettings(curveSettings);
    ResponseCurve curve;
    CHECK(curve.setPoints({{-1.0, -1.0}, {0.0, 0.0}, {1.0, 0.5}}));
    CHECK(curvePipeline.setCurve(Axis::Pitch, curve));
    const PipelineResult curved = curvePipeline.process(makeRaw(0.0, 30.0, 0.0, 0.0, 0.0, 0.0), 0.0);
    // Input 30/60 = 0.5 maps through the monotone cubic curve.
    const double expectedCurved = curve.evaluate(0.5) * 60.0;
    CHECK_NEAR(curved.pose.pitchDeg, expectedCurved, 1e-6);
    CHECK(curved.pose.pitchDeg < 20.0);
}

void testNeutralCalibration() {
    TrackingPipeline pipeline;
    HeadTrackingSettings settings;
    settings.yaw = {true, false, 1.0, 0.0, 90.0};
    settings.pitch = {true, false, 1.0, 0.0, 90.0};
    settings.roll = {true, false, 1.0, 0.0, 90.0};
    settings.x = {true, false, 1.0, 0.0, 200.0};
    settings.y = {true, false, 1.0, 0.0, 200.0};
    settings.z = {true, false, 1.0, 0.0, 200.0};
    settings.smoothing = 0.0;
    pipeline.setSettings(settings);

    const Pose6D neutral = makeRaw(10.0, -5.0, 3.0, 100.0, 20.0, 500.0);
    CHECK(pipeline.captureNeutral(neutral));
    CHECK(pipeline.hasNeutral());

    const EulerAnglesDeg deltaAngles{25.0, 12.0, -8.0};
    const Vec3 deltaTranslation{30.0, -15.0, 40.0};
    const Pose6D raw = synthesizeRaw(neutral, deltaAngles, deltaTranslation);
    const PipelineResult result = pipeline.process(raw, 0.0);
    CHECK(result.tracking);
    CHECK(result.headCalibrated);
    CHECK_NEAR(result.relativeRaw.yawDeg, deltaAngles.yawDeg, 1e-7);
    CHECK_NEAR(result.relativeRaw.pitchDeg, deltaAngles.pitchDeg, 1e-7);
    CHECK_NEAR(result.relativeRaw.rollDeg, deltaAngles.rollDeg, 1e-7);
    CHECK_NEAR(result.relativeRaw.xMm, deltaTranslation.x, 1e-7);
    CHECK_NEAR(result.relativeRaw.yMm, deltaTranslation.y, 1e-7);
    CHECK_NEAR(result.relativeRaw.zMm, deltaTranslation.z, 1e-7);
    CHECK_NEAR(result.pose.yawDeg, deltaAngles.yawDeg, 1e-7);
    CHECK_NEAR(result.pose.pitchDeg, deltaAngles.pitchDeg, 1e-7);
    CHECK_NEAR(result.pose.rollDeg, deltaAngles.rollDeg, 1e-7);
    CHECK_NEAR(result.pose.xMm, deltaTranslation.x, 1e-7);
    CHECK_NEAR(result.pose.yMm, deltaTranslation.y, 1e-7);
    CHECK_NEAR(result.pose.zMm, deltaTranslation.z, 1e-7);

    pipeline.clearNeutral();
    CHECK(!pipeline.hasNeutral());
    const PipelineResult uncalibrated = pipeline.process(makeRaw(7.0, 0.0, 0.0, 0.0, 0.0, 0.0), 100.0);
    CHECK_NEAR(uncalibrated.pose.yawDeg, 7.0, 1e-9);
}

void testTrackingLossRecovery() {
    TrackingPipeline pipeline;
    HeadTrackingSettings settings;
    settings.smoothing = 0.0;
    settings.lossTimeoutMs = 250.0;
    settings.reacquireRampMs = 200.0;
    settings.yaw = {true, false, 1.0, 0.0, 90.0};
    settings.pitch = {true, false, 1.0, 0.0, 90.0};
    settings.roll = {true, false, 1.0, 0.0, 90.0};
    settings.x = {true, false, 1.0, 0.0, 200.0};
    settings.y = {true, false, 1.0, 0.0, 200.0};
    settings.z = {true, false, 1.0, 0.0, 200.0};
    pipeline.setSettings(settings);

    const PipelineResult beforeAny = pipeline.process({}, 0.0);
    CHECK(!beforeAny.tracking);
    CHECK(!beforeAny.pose.valid);
    CHECK_NEAR(beforeAny.pose.yawDeg, 0.0, 1e-12);

    const PipelineResult first = pipeline.process(makeRaw(20.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.9), 1000.0);
    CHECK(first.tracking);
    CHECK_NEAR(first.pose.yawDeg, 20.0, 1e-9);
    CHECK_NEAR(first.pose.confidence, 0.9, 1e-9);

    const PipelineResult lost1 = pipeline.process({}, 1033.0);
    CHECK(!lost1.tracking);
    CHECK(!lost1.pose.valid);
    CHECK_NEAR(lost1.pose.yawDeg, 20.0, 1e-9);
    const double confidenceAfterLoss = lost1.pose.confidence;
    CHECK(confidenceAfterLoss < 0.9);

    const PipelineResult lost2 = pipeline.process({}, 1066.0);
    CHECK(lost2.pose.confidence < confidenceAfterLoss);

    // Reacquire 100 ms after the last valid sample. The first reacquired
    // output must start at the held pose, not jump to the new pose.
    const PipelineResult reacquireStart =
        pipeline.process(makeRaw(50.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.9), 1100.0);
    CHECK(reacquireStart.tracking);
    CHECK(reacquireStart.pose.valid);
    CHECK(reacquireStart.reacquiring);
    CHECK_NEAR(reacquireStart.pose.yawDeg, 20.0, 1e-6);

    const PipelineResult midRamp =
        pipeline.process(makeRaw(50.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.9), 1140.0);
    CHECK(midRamp.pose.yawDeg > 20.0);
    CHECK(midRamp.pose.yawDeg < 50.0);

    PipelineResult settled;
    for (int i = 0; i < 30; ++i) {
        settled = pipeline.process(makeRaw(50.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.9),
                                   1140.0 + (i + 1) * 20.0);
    }
    CHECK(!settled.reacquiring);
    CHECK_NEAR(settled.pose.yawDeg, 50.0, 1.0);
    CHECK_NEAR(settled.pose.confidence, 0.9, 0.05);

    // A new neutral capture clears history and snaps the next output.
    CHECK(pipeline.captureNeutral(makeRaw(30.0, 0.0, 0.0, 0.0, 0.0, 0.0)));
    const PipelineResult afterRecenter =
        pipeline.process(makeRaw(30.0, 0.0, 0.0, 0.0, 0.0, 0.0), 5000.0);
    CHECK(afterRecenter.tracking);
    CHECK_NEAR(afterRecenter.pose.yawDeg, 0.0, 1e-7);
}

void testOpenTrackSerialization() {
    Pose6D pose;
    pose.xMm = 123.4;
    pose.yMm = -56.7;
    pose.zMm = 89.0;
    pose.yawDeg = 12.5;
    pose.pitchDeg = -7.25;
    pose.rollDeg = 3.75;
    pose.valid = true;

    const auto packet = serializeOpenTrackUdp(pose);
    CHECK(packet.size() == 48);
    CHECK_NEAR(readF64(packet.data() + 0), 12.34, 1e-9);
    CHECK_NEAR(readF64(packet.data() + 8), -5.67, 1e-9);
    CHECK_NEAR(readF64(packet.data() + 16), 8.9, 1e-9);
    CHECK_NEAR(readF64(packet.data() + 24), 12.5, 1e-9);
    CHECK_NEAR(readF64(packet.data() + 32), -7.25, 1e-9);
    CHECK_NEAR(readF64(packet.data() + 40), 3.75, 1e-9);

    Pose6D nanPose;
    nanPose.xMm = std::numeric_limits<double>::quiet_NaN();
    const auto sanitized = serializeOpenTrackUdp(nanPose);
    CHECK_NEAR(readF64(sanitized.data()), 0.0, 0.0);
}

void testFreeTrackSerialization() {
    Pose6D pose;
    pose.xMm = 10.0;
    pose.yMm = 20.0;
    pose.zMm = 30.0;
    pose.yawDeg = 90.0;
    pose.pitchDeg = 45.0;
    pose.rollDeg = -30.0;

    const auto bytes = serializeFreeTrackSharedMemory(pose, 42, 1280, 720);
    static_assert(kFreeTrackDataSize == 92);
    static_assert(kFreeTrackSharedSize == 108);
    CHECK(bytes.size() == 108);
    CHECK(readU32(bytes.data() + 0) == 42);
    CHECK(readU32(bytes.data() + 4) == 1280);
    CHECK(readU32(bytes.data() + 8) == 720);
    CHECK_NEAR(readF32(bytes.data() + 12), static_cast<float>(-90.0 * kDegToRad), 1e-6);
    CHECK_NEAR(readF32(bytes.data() + 16), static_cast<float>(45.0 * kDegToRad), 1e-6);
    CHECK_NEAR(readF32(bytes.data() + 20), static_cast<float>(30.0 * kDegToRad), 1e-6);
    CHECK_NEAR(readF32(bytes.data() + 24), 10.0f, 1e-6);
    CHECK_NEAR(readF32(bytes.data() + 28), 20.0f, 1e-6);
    CHECK_NEAR(readF32(bytes.data() + 32), 30.0f, 1e-6);
    for (std::size_t i = 36; i < kFreeTrackSharedSize; ++i) {
        CHECK(bytes[i] == 0);
    }
}

struct TestEntry {
    const char* name;
    void (*function)();
};

}  // namespace

int main() {
    const TestEntry tests[] = {
        {"rotation round-trip", testRotationRoundTrip},
        {"response curve", testResponseCurve},
        {"one euro filter", testOneEuroFilter},
        {"axis shaping", testAxisShaping},
        {"neutral calibration", testNeutralCalibration},
        {"tracking loss recovery", testTrackingLossRecovery},
        {"OpenTrack serialization", testOpenTrackSerialization},
        {"FreeTrack serialization", testFreeTrackSerialization},
    };

    for (const auto& test : tests) {
        const int before = g_failures;
        test.function();
        std::cout << (g_failures == before ? "[PASS] " : "[FAIL] ") << test.name << '\n';
    }

    if (g_failures != 0) {
        std::cerr << g_failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "All core checks passed\n";
    return 0;
}
