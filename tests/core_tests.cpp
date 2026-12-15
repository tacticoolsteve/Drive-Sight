#include "drivesight/core/protocol.hpp"
#include <bit>
#include <cmath>
#include <limits>
#include <iostream>

int main() {
    using namespace drivesight;
    static_assert(kOpenTrackUdpPacketSize == 48);
    for (auto point : {GazeAngles{14.5, -7.25}, GazeAngles{-10., 5.}, GazeAngles{},
                       GazeAngles{std::numeric_limits<double>::infinity(), 0}}) {
        auto data = serializeOpenTrackUdp(point);
        for (int axis = 0; axis < 6; ++axis) {
            std::uint64_t bits = 0;
            for (int j = 0; j < 8; ++j)
                bits |= std::uint64_t(data[axis * 8 + j]) << (8*j);
            const auto expected = axis == 3 && std::isfinite(point.yawDeg) ? point.yawDeg :
                                  axis == 4 ? point.pitchDeg : 0.;
            if (std::bit_cast<double>(bits) != expected) {
                std::cerr << "Unexpected OpenTrack axis " << axis;
                return 1;
            }
        }
    }
    UdpOutput sender;
    for (int i = 0; i < 10; ++i) {
        if (sender.open("invalid", 4242) || sender.isOpen()) return 2;
        if (!sender.open("127.0.0.1", 4242)) return 3;
        sender.close();
        if (sender.isOpen()) return 4;
    }
}
