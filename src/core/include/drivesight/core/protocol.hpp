#pragma once

#include "drivesight/core/types.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace drivesight {

// OpenTrack UDP: six little-endian float64 values (48 bytes):
// X, Y, Z in centimetres, then yaw, pitch, roll in degrees.
constexpr std::size_t kOpenTrackUdpPacketSize = 48;
std::array<std::uint8_t, kOpenTrackUdpPacketSize> serializeOpenTrackUdp(const GazeAngles& pose);

// Sends OpenTrack-compatible UDP packets to one destination.
class UdpOutput {
public:
    UdpOutput() = default;
    ~UdpOutput();
    UdpOutput(const UdpOutput&) = delete;
    UdpOutput& operator=(const UdpOutput&) = delete;

    bool open(const std::string& host, std::uint16_t port, std::string* error = nullptr);
    void close();
    bool isOpen() const;
    bool send(const GazeAngles& pose);
    const std::string& lastError() const { return lastError_; }

private:
    std::uintptr_t socketHandle_ = static_cast<std::uintptr_t>(-1);
    std::string lastError_;
};


}  // namespace drivesight
