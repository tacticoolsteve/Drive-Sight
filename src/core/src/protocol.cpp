#include "drivesight/core/protocol.hpp"

#include <bit>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <sstream>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace drivesight {

namespace {
void writeU32(std::array<std::uint8_t, kFreeTrackSharedSize>& bytes,
              std::size_t offset,
              std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        bytes[offset + static_cast<std::size_t>(i)] =
            static_cast<std::uint8_t>((value >> (8 * i)) & 0xFFu);
    }
}

void writeF32(std::array<std::uint8_t, kFreeTrackSharedSize>& bytes,
              std::size_t offset,
              float value) {
    if (!std::isfinite(value)) {
        value = 0.0f;
    }
    const std::uint32_t bits = std::bit_cast<std::uint32_t>(value);
    writeU32(bytes, offset, bits);
}

void writeF64(std::uint8_t* destination, double value) {
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    const std::uint64_t bits = std::bit_cast<std::uint64_t>(value);
    for (int i = 0; i < 8; ++i) {
        destination[i] = static_cast<std::uint8_t>((bits >> (8 * i)) & 0xFFu);
    }
}

constexpr std::uintptr_t kInvalidSocket = static_cast<std::uintptr_t>(-1);
}  // namespace

std::array<std::uint8_t, kOpenTrackUdpPacketSize> serializeOpenTrackUdp(const Pose6D& pose) {
    std::array<std::uint8_t, kOpenTrackUdpPacketSize> packet{};
    // OpenTrack expects centimetres and degrees.
    writeF64(packet.data() + 0, pose.xMm / 10.0);
    writeF64(packet.data() + 8, pose.yMm / 10.0);
    writeF64(packet.data() + 16, pose.zMm / 10.0);
    writeF64(packet.data() + 24, pose.yawDeg);
    writeF64(packet.data() + 32, pose.pitchDeg);
    writeF64(packet.data() + 40, pose.rollDeg);
    return packet;
}

std::array<std::uint8_t, kFreeTrackSharedSize> serializeFreeTrackSharedMemory(
    const Pose6D& pose, std::uint32_t dataId, int cameraWidth, int cameraHeight) {
    std::array<std::uint8_t, kFreeTrackSharedSize> bytes{};
    writeU32(bytes, 0, dataId);
    writeU32(bytes, 4, static_cast<std::uint32_t>(cameraWidth));
    writeU32(bytes, 8, static_cast<std::uint32_t>(cameraHeight));

    // FreeTrack defines Yaw positive to the left and Roll positive to the left.
    // Drive-Sight canonical yaw/roll are positive to the right.
    const float yawRad = static_cast<float>(-pose.yawDeg * kDegToRad);
    const float pitchRad = static_cast<float>(pose.pitchDeg * kDegToRad);
    const float rollRad = static_cast<float>(-pose.rollDeg * kDegToRad);
    writeF32(bytes, 12, yawRad);
    writeF32(bytes, 16, pitchRad);
    writeF32(bytes, 20, rollRad);
    writeF32(bytes, 24, static_cast<float>(pose.xMm));
    writeF32(bytes, 28, static_cast<float>(pose.yMm));
    writeF32(bytes, 32, static_cast<float>(pose.zMm));
    // Raw pose fields, marker points, GameID, table, and GameID2 stay zero.
    return bytes;
}

bool SharedPoseOutput::open() {
    close();
#ifdef _WIN32
    mutex_ = CreateMutexW(nullptr, FALSE, L"FT_Mutext");
    if (!mutex_) return false;
    mapping_ = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                  kFreeTrackSharedSize, L"FT_SharedMem");
    if (!mapping_ || GetLastError() == ERROR_ALREADY_EXISTS) {
        close();
        return false;
    }
    view_ = MapViewOfFile(mapping_, FILE_MAP_WRITE, 0, 0, kFreeTrackSharedSize);
    if (!view_) close();
#endif
    return view_ != nullptr;
}

int SharedPoseOutput::clientId() const {
#ifdef _WIN32
    if (view_) return InterlockedCompareExchange(static_cast<LONG*>(view_) + 23, 0, 0);
#endif
    return 0;
}

bool SharedPoseOutput::send(const Pose6D& pose, int width, int height) {
#ifdef _WIN32
    if (!view_) return false;
    const auto lock = WaitForSingleObject(mutex_, 8);
    if (lock != WAIT_OBJECT_0 && lock != WAIT_ABANDONED) return false;
    // Match the signs of the existing UDP -> OpenTrack -> FT output route.
    Pose6D ft = pose;
    ft.pitchDeg = -ft.pitchDeg;
    ft.rollDeg = -ft.rollDeg;
    auto bytes = serializeFreeTrackSharedMemory(ft, 0, width, height);
    auto* words = static_cast<LONG*>(view_);
    // Only publish the pose block. The reader owns GameID at offset 92.
    std::memcpy(words + 1, bytes.data() + 4, 32);
    std::memcpy(words + 9, bytes.data() + 12, 24);
    const auto id = clientId();
    InterlockedExchange(words + 26, id);
    InterlockedExchange(words, static_cast<LONG>(++sequence_));
    ReleaseMutex(mutex_);
    return true;
#else
    (void)pose; (void)width; (void)height;
    return false;
#endif
}

void SharedPoseOutput::close() {
#ifdef _WIN32
    if (view_) {
        send({}, 0, 0);
        UnmapViewOfFile(view_);
    }
    if (mapping_) CloseHandle(mapping_);
    if (mutex_) CloseHandle(mutex_);
    mutex_ = nullptr;
#endif
    mapping_ = view_ = nullptr;
    sequence_ = 0;
}

UdpOutput::~UdpOutput() {
    close();
}

bool UdpOutput::open(const std::string& host, std::uint16_t port, std::string* error) {
    close();

#ifdef _WIN32
    static bool winsockReady = false;
    if (!winsockReady) {
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            lastError_ = "WSAStartup failed";
            if (error) {
                *error = lastError_;
            }
            return false;
        }
        winsockReady = true;
    }
    SOCKET handle = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (handle == INVALID_SOCKET) {
        lastError_ = "Could not create UDP socket";
        if (error) {
            *error = lastError_;
        }
        return false;
    }
#else
    const int handle = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (handle < 0) {
        lastError_ = std::string("Could not create UDP socket: ") + std::strerror(errno);
        if (error) {
            *error = lastError_;
        }
        return false;
    }
#endif

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    if (::inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
        lastError_ = "Invalid UDP destination address: " + host;
#ifdef _WIN32
        ::closesocket(handle);
#else
        ::close(handle);
#endif
        if (error) {
            *error = lastError_;
        }
        return false;
    }

#ifdef _WIN32
    if (::connect(handle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        lastError_ = "Could not connect UDP socket";
        ::closesocket(handle);
        if (error) {
            *error = lastError_;
        }
        return false;
    }
    socketHandle_ = static_cast<std::uintptr_t>(handle);
#else
    if (::connect(handle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        lastError_ = std::string("Could not connect UDP socket: ") + std::strerror(errno);
        ::close(handle);
        if (error) {
            *error = lastError_;
        }
        return false;
    }
    socketHandle_ = static_cast<std::uintptr_t>(handle);
#endif
    lastError_.clear();
    return true;
}

void UdpOutput::close() {
    if (socketHandle_ == kInvalidSocket) {
        return;
    }
#ifdef _WIN32
    ::closesocket(static_cast<SOCKET>(socketHandle_));
#else
    ::close(static_cast<int>(socketHandle_));
#endif
    socketHandle_ = kInvalidSocket;
}

bool UdpOutput::isOpen() const {
    return socketHandle_ != kInvalidSocket;
}

bool UdpOutput::send(const Pose6D& pose) {
    if (!isOpen()) {
        lastError_ = "UDP output is not open";
        return false;
    }
    const auto packet = serializeOpenTrackUdp(pose);
#ifdef _WIN32
    const int sent = ::send(static_cast<SOCKET>(socketHandle_),
                            reinterpret_cast<const char*>(packet.data()),
                            static_cast<int>(packet.size()), 0);
#else
    const int sent = static_cast<int>(::send(static_cast<int>(socketHandle_),
                                            packet.data(), packet.size(), 0));
#endif
    if (sent != static_cast<int>(packet.size())) {
        lastError_ = "UDP send failed";
        return false;
    }
    lastError_.clear();
    return true;
}

std::string formatPoseLine(const Pose6D& pose) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(2)
        << "yaw=" << pose.yawDeg << " pitch=" << pose.pitchDeg << " roll=" << pose.rollDeg
        << " x=" << pose.xMm << " y=" << pose.yMm << " z=" << pose.zMm
        << " confidence=" << pose.confidence << " valid=" << (pose.valid ? "true" : "false");
    return out.str();
}

}  // namespace drivesight
