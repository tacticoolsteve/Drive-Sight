#include "drivesight/vision/camera.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <thread>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#endif

namespace drivesight::vision {

namespace {

std::string backendLabel(int backend) {
    switch (backend) {
        case cv::CAP_V4L2: return "V4L2";
        case cv::CAP_MSMF: return "Media Foundation";
        case cv::CAP_AVFOUNDATION: return "AVFoundation";
        default: return "OpenCV capture backend";
    }
}

}  // namespace

Camera::~Camera() {
    close();
}

bool Camera::open(int index, const CameraFormat& requested, std::string* error) {
    close();
    if (index < 0) {
        if (error) {
            *error = "Camera index cannot be negative";
        }
        return false;
    }
    requested_ = requested;
    index_ = index;

#if defined(_WIN32)
    // The selected device index belongs to Media Foundation only.
    constexpr int backend = cv::CAP_MSMF;
#elif defined(__linux__)
    constexpr int backend = cv::CAP_V4L2;
#elif defined(__APPLE__)
    constexpr int backend = cv::CAP_AVFOUNDATION;
#else
    constexpr int backend = cv::CAP_ANY;
#endif
    const auto fail = [&](const std::string& message) {
        close();
        if (error) *error = message;
        return false;
    };
    auto candidate = std::make_unique<cv::VideoCapture>();
    try {
        if (!candidate->open(index, backend)) {
            return fail("Camera " + std::to_string(index) + " could not be opened. Check camera permissions and other apps.");
        }

        // MSMF renegotiates the stream on each set. Avoid extra restarts.
        if constexpr (backend != cv::CAP_MSMF) {
            candidate->set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
            candidate->set(cv::CAP_PROP_BUFFERSIZE, 1);
        }
        const auto request = [&](int property, double value) {
            if (std::abs(candidate->get(property) - value) > 0.01)
                candidate->set(property, value);
        };
        request(cv::CAP_PROP_FRAME_WIDTH, requested.width);
        request(cv::CAP_PROP_FRAME_HEIGHT, requested.height);
        request(cv::CAP_PROP_FPS, requested.fps);

        if (!candidate->isOpened()) {
            return fail("Camera " + std::to_string(index) + " closed during configuration");
        }

        // Some backends report a frame until the first read; verify that
        // the configured device actually delivers data before accepting it.
        cv::Mat probe;
        if (!candidate->read(probe) || probe.empty()) {
            return fail("Camera " + std::to_string(index) + " opened but returned no frames");
        }

        capture_ = std::move(candidate);
        backendName_ = backendLabel(backend);
        actual_.width = static_cast<int>(capture_->get(cv::CAP_PROP_FRAME_WIDTH));
        actual_.height = static_cast<int>(capture_->get(cv::CAP_PROP_FRAME_HEIGHT));
        actual_.fps = capture_->get(cv::CAP_PROP_FPS);
        if (actual_.width <= 0) {
            actual_.width = probe.cols;
        }
        if (actual_.height <= 0) {
            actual_.height = probe.rows;
        }
        if (!std::isfinite(actual_.fps) || actual_.fps <= 0.0) {
            actual_.fps = 0.0;
        }
        return true;
    } catch (const cv::Exception& exception) {
        return fail(exception.what());
    }
}

void Camera::close() {
    if (capture_) {
        capture_->release();
        capture_.reset();
    }
    index_ = -1;
}

bool Camera::read(cv::Mat& frame) {
    if (!isOpen()) {
        return false;
    }
    try {
        if (!capture_->read(frame) || frame.empty()) {
            return false;
        }
    } catch (const cv::Exception&) {
        return false;
    }
    return true;
}

std::vector<CameraDeviceInfo> Camera::enumerate() {
    std::vector<CameraDeviceInfo> devices;

#if defined(__linux__)
    namespace fs = std::filesystem;
    const fs::path sysfs = "/sys/class/video4linux";
    std::error_code ec;
    if (fs::exists(sysfs, ec)) {
        for (const auto& entry : fs::directory_iterator(sysfs, ec)) {
            const std::string filename = entry.path().filename().string();
            if (filename.rfind("video", 0) != 0) {
                continue;
            }
            try {
                const int index = std::stoi(filename.substr(5));
                std::string name = "Camera " + std::to_string(index);
                std::ifstream nameFile(entry.path() / "name");
                std::string line;
                if (std::getline(nameFile, line) && !line.empty()) {
                    name = line;
                }
                devices.push_back({index, name});
            } catch (const std::exception&) {
                // Ignore non-numeric video nodes.
            }
        }
        std::sort(devices.begin(), devices.end(),
                  [](const CameraDeviceInfo& a, const CameraDeviceInfo& b) { return a.index < b.index; });
        return devices;
    }
#elif defined(_WIN32)
    const HRESULT comResult = ::CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool mfStarted = SUCCEEDED(::MFStartup(MF_VERSION, MFSTARTUP_LITE));
    IMFAttributes* attributes = nullptr;
    IMFActivate** activations = nullptr;
    UINT32 count = 0;
    if (SUCCEEDED(::MFCreateAttributes(&attributes, 1)) && attributes != nullptr) {
        if (SUCCEEDED(attributes->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,
                                          MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID))) {
            if (SUCCEEDED(::MFEnumDeviceSources(attributes, &activations, &count)) &&
                activations != nullptr) {
                for (UINT32 i = 0; i < count; ++i) {
                    WCHAR* friendlyName = nullptr;
                    UINT32 length = 0;
                    std::string name = "Camera " + std::to_string(i);
                    if (activations[i] != nullptr &&
                        SUCCEEDED(activations[i]->GetAllocatedString(
                            MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME, &friendlyName, &length)) &&
                        friendlyName != nullptr) {
                        const int utf8Length = ::WideCharToMultiByte(
                            CP_UTF8, 0, friendlyName, static_cast<int>(length), nullptr, 0, nullptr, nullptr);
                        if (utf8Length > 0) {
                            name.assign(static_cast<std::size_t>(utf8Length), '\0');
                            ::WideCharToMultiByte(CP_UTF8, 0, friendlyName, static_cast<int>(length),
                                                  name.data(), utf8Length, nullptr, nullptr);
                        }
                        ::CoTaskMemFree(friendlyName);
                    }
                    WCHAR* link = nullptr;
                    std::wstring deviceId;
                    if (activations[i] && SUCCEEDED(activations[i]->GetAllocatedString(
                        MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK, &link, &length)) && link) {
                        deviceId.assign(link, length);
                        ::CoTaskMemFree(link);
                    }
                    devices.push_back({static_cast<int>(i), name, deviceId});
                    if (activations[i] != nullptr) {
                        activations[i]->Release();
                    }
                }
                ::CoTaskMemFree(activations);
            }
        }
        attributes->Release();
    }
    if (mfStarted) {
        ::MFShutdown();
    }
    if (SUCCEEDED(comResult)) {
        ::CoUninitialize();
    }
    return devices;
#endif

    // Fallback: probe a small range of indices.
    for (int index = 0; index < 5; ++index) {
        cv::VideoCapture probe;
#if defined(_WIN32)
        const int backend = cv::CAP_MSMF;
#elif defined(__linux__)
        const int backend = cv::CAP_V4L2;
#elif defined(__APPLE__)
        const int backend = cv::CAP_AVFOUNDATION;
#else
        const int backend = cv::CAP_ANY;
#endif
        if (probe.open(index, backend)) {
            devices.push_back({index, "Camera " + std::to_string(index)});
        }
    }
    return devices;
}

}  // namespace drivesight::vision
