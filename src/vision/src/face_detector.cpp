#include "drivesight/vision/face_detector.hpp"

#include <opencv2/imgproc.hpp>

#include <chrono>
#include <filesystem>
#include <stdexcept>

namespace drivesight::vision {

FaceDetector::FaceDetector(const std::string& modelPath,
                           float scoreThreshold,
                           float nmsThreshold,
                           int topK) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(modelPath, ec)) {
        throw std::runtime_error("Face model file was not found: " + modelPath);
    }
    try {
        detector_ = cv::FaceDetectorYN::create(modelPath, "", configuredSize_,
                                               scoreThreshold, nmsThreshold, topK);
    } catch (const cv::Exception& exception) {
        throw std::runtime_error(std::string("Could not load YuNet model: ") + exception.what());
    }
    if (!detector_) {
        throw std::runtime_error("Could not create YuNet face detector");
    }
}

FaceDetection FaceDetector::detect(const cv::Mat& bgrFrame) {
    FaceDetection result;
    if (bgrFrame.empty() || bgrFrame.type() != CV_8UC3) {
        return result;
    }

    const auto started = std::chrono::steady_clock::now();
    try {
        if (configuredSize_.width != bgrFrame.cols || configuredSize_.height != bgrFrame.rows) {
            configuredSize_ = bgrFrame.size();
            detector_->setInputSize(configuredSize_);
        }

        cv::Mat faces;
        detector_->detect(bgrFrame, faces);
        if (faces.empty() || faces.rows <= 0 || faces.cols < 15) {
            lastInferenceMs_ = std::chrono::duration<double, std::milli>(
                                   std::chrono::steady_clock::now() - started)
                                   .count();
            return result;
        }

        int bestRow = -1;
        float bestScore = 0.0f;
        for (int row = 0; row < faces.rows; ++row) {
            const float score = faces.at<float>(row, 14);
            if (score > bestScore) {
                bestScore = score;
                bestRow = row;
            }
        }
        if (bestRow >= 0) {
            result.found = true;
            result.score = bestScore;
            result.box = cv::Rect2f(faces.at<float>(bestRow, 0), faces.at<float>(bestRow, 1),
                                    faces.at<float>(bestRow, 2), faces.at<float>(bestRow, 3));
            for (int i = 0; i < 5; ++i) {
                result.landmarks[static_cast<std::size_t>(i)] = {
                    static_cast<double>(faces.at<float>(bestRow, 4 + i * 2)),
                    static_cast<double>(faces.at<float>(bestRow, 5 + i * 2)),
                };
            }
        }
    } catch (const cv::Exception&) {
        result = {};
    }

    lastInferenceMs_ = std::chrono::duration<double, std::milli>(
                           std::chrono::steady_clock::now() - started)
                           .count();
    return result;
}

}  // namespace drivesight::vision
