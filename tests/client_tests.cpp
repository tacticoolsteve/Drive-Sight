#include "drivesight/core/protocol.hpp"
#include <windows.h>
#include <cmath>
#include <iostream>

struct Sample {
    short status, frame;
    unsigned checksum;
    float roll, pitch, yaw, x, y, z, padding[9];
};
static_assert(sizeof(Sample) == 68);
#define CHECK(x) do { if (!(x)) { std::cerr << #x << " failed at " << __LINE__; return 1; } } while (0)
int main() {
    auto dll = LoadLibraryW(L"NPClient64.dll");
    CHECK(dll);
    for (const char* name : {"NP_GetSignature", "NP_QueryVersion", "NP_RegisterWindowHandle",
         "NP_UnregisterWindowHandle", "NP_RequestData", "NP_StartDataTransmission",
         "NP_StopDataTransmission", "NP_StartCursor", "NP_StopCursor", "NP_ReCenter"})
        CHECK(GetProcAddress(dll, name));
    auto read = reinterpret_cast<int(WINAPI*)(Sample*)>(GetProcAddress(dll, "NP_GetData"));
    auto profile = reinterpret_cast<int(WINAPI*)(unsigned short)>(GetProcAddress(dll, "NP_RegisterProgramProfileID"));
    CHECK(read && profile);
    drivesight::SharedPoseOutput writer, second;
    CHECK(writer.open() && !second.open());
    Sample packet{};
    CHECK(!profile(13603));
    for (int cycle = 0; cycle < 3; ++cycle) {
        drivesight::Pose6D pose{};
        pose.yawDeg = 90; pose.pitchDeg = 45; pose.rollDeg = 30;
        pose.xMm = -250; pose.yMm = 100; pose.zMm = 125;
        CHECK(writer.send(pose, 1280, 720));
        CHECK(!read(&packet) && !packet.status && packet.frame == 1 && packet.checksum);
        CHECK(writer.clientId() == 13603);
        CHECK(std::abs(packet.yaw + 8191.5f) < .01f && std::abs(packet.pitch + 4095.75f) < .01f);
        CHECK(std::abs(packet.roll - 2730.5f) < .01f && std::abs(packet.x + 8191.5f) < .01f);
        CHECK(std::abs(packet.y - 3276.6f) < .01f && std::abs(packet.z - 4095.75f) < .01f);
        CHECK(writer.send({}, 1280, 720));
        CHECK(!read(&packet) && packet.frame == 2 && !packet.status && packet.checksum);
        CHECK(!packet.yaw && !packet.pitch && !packet.roll && !packet.x && !packet.y && !packet.z);
        writer.close();
        CHECK(read(&packet) != 0 && packet.status);
        CHECK(writer.open());
    }
    FreeLibrary(dll);
}
