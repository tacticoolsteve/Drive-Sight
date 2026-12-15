#pragma once

#include <opencv2/core.hpp>
#include <opencv2/objdetect/face.hpp>

#include <array>
#include <string>

namespace drivesight::vision {

struct ImagePoint {
    double x = 0.0;
    double y = 0.0;
};

struct FaceDetection {
    bool found = false;
    float score = 0.0f;
    cv::Rect2f box;
    // YuNet landmark order:
    // 0 right eye, 1 left eye, 2 nose tip, 3 right mouth corner, 4 left mouth corner.
    std::array<ImagePoint, 5> landmarks{};
};

// YuNet face detector wrapper. It is not thread-safe; one instance belongs to
// the processing thread.
class FaceDetector {
public:
    FaceDetector(const std::string& modelPath,
                 float scoreThreshold = 0.6f,
                 float nmsThreshold = 0.3f,
                 int topK = 5000);

    FaceDetection detect(const cv::Mat& bgrFrame);
    double lastInferenceMs() const { return lastInferenceMs_; }

private:
    cv::Ptr<cv::FaceDetectorYN> detector_;
    cv::Size configuredSize_{320, 320};
    double lastInferenceMs_ = 0.0;
};

}  // namespace drivesight::vision
