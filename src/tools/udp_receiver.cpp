#include "drivesight/core/protocol.hpp"
#include "drivesight/core/types.hpp"

#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <string>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {

double readF64(const std::uint8_t* bytes) {
    std::uint64_t bits = 0;
    for (int i = 0; i < 8; ++i) {
        bits |= static_cast<std::uint64_t>(bytes[i]) << (8 * i);
    }
    return std::bit_cast<double>(bits);
}

void printUsage() {
    std::cout << "Usage: drive_sight_udp_receiver [--bind 127.0.0.1] [--port 4242] "
                 "[--count 0] [--timeout 5]\n"
                 "  --count 0 means run until interrupted.\n"
                 "  --timeout is the idle timeout in seconds after the last packet.\n";
}

}  // namespace

int main(int argc, char** argv) {
    std::string bindAddress = "127.0.0.1";
    int port = 4242;
    int expectedCount = 0;
    int timeoutSeconds = 5;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printUsage();
            return 0;
        }
        if (i + 1 >= argc) {
            std::cerr << "Missing value for " << arg << '\n';
            return 2;
        }
        const std::string value = argv[++i];
        if (arg == "--bind") {
            bindAddress = value;
        } else if (arg == "--port") {
            port = std::atoi(value.c_str());
        } else if (arg == "--count") {
            expectedCount = std::atoi(value.c_str());
        } else if (arg == "--timeout") {
            timeoutSeconds = std::atoi(value.c_str());
        } else {
            std::cerr << "Unknown option: " << arg << '\n';
            return 2;
        }
    }
    if (port <= 0 || port > 65535 || expectedCount < 0 || timeoutSeconds < 0) {
        std::cerr << "Invalid argument value\n";
        return 2;
    }

#ifdef _WIN32
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }
    SOCKET sock = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET) {
        std::cerr << "Could not create socket\n";
        return 1;
    }
#else
    const int sock = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        std::cerr << "Could not create socket: " << std::strerror(errno) << '\n';
        return 1;
    }
    int reuse = 1;
    ::setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<std::uint16_t>(port));
    if (::inet_pton(AF_INET, bindAddress.c_str(), &address.sin_addr) != 1) {
        std::cerr << "Invalid bind address: " << bindAddress << '\n';
        return 2;
    }
#ifdef _WIN32
    if (::bind(sock, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        std::cerr << "Could not bind socket\n";
        ::closesocket(sock);
        return 1;
    }
#else
    if (::bind(sock, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        std::cerr << "Could not bind socket: " << std::strerror(errno) << '\n';
        ::close(sock);
        return 1;
    }
#endif

    std::cout << "Listening for OpenTrack UDP packets on " << bindAddress << ':' << port << '\n';
    std::cout << "Expected packet: 48 bytes (x, y, z in cm; yaw, pitch, roll in degrees; float64 LE)\n";
    std::cout.flush();

    const auto start = std::chrono::steady_clock::now();
    int received = 0;
    std::uint64_t totalBytes = 0;

    while (expectedCount == 0 || received < expectedCount) {
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(sock, &readSet);
        timeval timeout{};
        timeout.tv_sec = timeoutSeconds;
        timeout.tv_usec = 0;
#ifdef _WIN32
        const int ready = ::select(0, &readSet, nullptr, nullptr, &timeout);
#else
        const int ready = ::select(sock + 1, &readSet, nullptr, nullptr, &timeout);
#endif
        if (ready < 0) {
            std::cerr << "Socket wait failed\n";
            break;
        }
        if (ready == 0) {
            std::cerr << "Timed out waiting for UDP data\n";
            break;
        }

        std::array<std::uint8_t, 256> buffer{};
        sockaddr_in sender{};
#ifdef _WIN32
        int senderLength = sizeof(sender);
        const int bytes = ::recvfrom(sock, reinterpret_cast<char*>(buffer.data()),
                                     static_cast<int>(buffer.size()), 0,
                                     reinterpret_cast<sockaddr*>(&sender), &senderLength);
#else
        socklen_t senderLength = sizeof(sender);
        const ssize_t bytes = ::recvfrom(sock, buffer.data(), buffer.size(), 0,
                                         reinterpret_cast<sockaddr*>(&sender), &senderLength);
#endif
        if (bytes < 0) {
            std::cerr << "Receive failed\n";
            break;
        }
        totalBytes += static_cast<std::uint64_t>(bytes);
        if (bytes != static_cast<int>(drivesight::kOpenTrackUdpPacketSize)) {
            std::cerr << "Ignored packet with " << bytes << " bytes (expected 48)\n";
            continue;
        }

        const double x = readF64(buffer.data() + 0);
        const double y = readF64(buffer.data() + 8);
        const double z = readF64(buffer.data() + 16);
        const double yaw = readF64(buffer.data() + 24);
        const double pitch = readF64(buffer.data() + 32);
        const double roll = readF64(buffer.data() + 40);
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - start)
                                 .count();
        ++received;
        std::cout << std::fixed << std::setprecision(3)
                  << "t=" << elapsed << "ms #" << received
                  << " x=" << x << " y=" << y << " z=" << z
                  << " yaw=" << yaw << " pitch=" << pitch << " roll=" << roll << '\n';
        std::cout.flush();
    }

#ifdef _WIN32
    ::closesocket(sock);
    WSACleanup();
#else
    ::close(sock);
#endif

    std::cout << "Received " << received << " packet(s), " << totalBytes << " byte(s)\n";
    return (expectedCount == 0 || received == expectedCount) ? 0 : 1;
}
