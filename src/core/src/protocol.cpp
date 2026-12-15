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
void writeF64(std::uint8_t* destination, double value) {
    if (!std::isfinite(value) || value == 0.0) {
        value = 0.0;
    }
    const std::uint64_t bits = std::bit_cast<std::uint64_t>(value);
    for (int i = 0; i < 8; ++i) {
        destination[i] = static_cast<std::uint8_t>((bits >> (8 * i)) & 0xFFu);
    }
}

constexpr std::uintptr_t kInvalidSocket = static_cast<std::uintptr_t>(-1);
}  // namespace

std::array<std::uint8_t, kOpenTrackUdpPacketSize> serializeOpenTrackUdp(const GazeAngles& pose) {
    std::array<std::uint8_t, kOpenTrackUdpPacketSize> packet{};
    // Leave all three translations and roll at zero. Only gaze drives the game.
    writeF64(packet.data() + 24, pose.yawDeg);
    writeF64(packet.data() + 32, pose.pitchDeg);
    return packet;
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

bool UdpOutput::send(const GazeAngles& pose) {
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

}  // namespace drivesight
