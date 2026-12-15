/*
 * ETS-HeadTracker — NPClient64.dll
 *
 * TrackIR (NaturalPoint) client DLL emulation. ETS2 discovers this DLL via
 * the registry key HKCU\Software\NaturalPoint\NATURALPOINT\NPClient Location
 * and polls NP_GetData() for the head pose. The pose itself is produced by
 * the ETS-HeadTracker Python app, which writes it into the "FT_SharedMem"
 * shared-memory block that this DLL reads.
 *
 * Adapted from opentrack's contrib/npclient/npclient.c (GPL) — the checksum,
 * signature and shared-memory layout must match what the game's TrackIR SDK
 * expects. https://github.com/opentrack/opentrack
 */

#define _USE_MATH_DEFINES

#include <stdbool.h>
#include <math.h>
#include <string.h>

#include <windows.h>

#define FREETRACK_MUTEX "FT_Mutext"
#define FT_MM_DATA "FT_SharedMem"

#define UNUSED(var) (void)var

typedef struct TFreeTrackData
{
    int DataID;
    int CamWidth;
    int CamHeight;
    float Yaw;   /* radians */
    float Pitch; /* radians */
    float Roll;  /* radians */
    float X;     /* mm */
    float Y;     /* mm */
    float Z;     /* mm */
    float RawYaw;
    float RawPitch;
    float RawRoll;
    float RawX;
    float RawY;
    float RawZ;
    float X1;
    float Y1;
    float X2;
    float Y2;
    float X3;
    float Y3;
    float X4;
    float Y4;
} TFreeTrackData;

typedef struct FTMemMap
{
    TFreeTrackData data;
    __int32 GameId;
    unsigned char table[8];
    __int32 GameId2;
} FTMemMap;

static volatile LONG profile;
static volatile LONG stopped;
#define NP_DECLSPEC __declspec(dllexport)
#define NP_EXPORT(t) t NP_DECLSPEC __stdcall
#define NP_AXIS_MAX 16383

typedef struct tir_data
{
    short status;
    short frame;
    unsigned cksum;
    float roll, pitch, yaw;
    float tx, ty, tz;
    float padding[9];
} tir_data_t;

typedef struct tir_signature
{
    char DllSignature[200];
    char AppSignature[200];
} tir_signature_t;

NP_EXPORT(int) NPPriv_ClientNotify(void) { return 0; }
NP_EXPORT(int) NPPriv_GetLastError(void) { return 0; }
NP_EXPORT(int) NPPriv_SetData(void) { return 0; }
NP_EXPORT(int) NPPriv_SetLastError(void) { return 0; }
NP_EXPORT(int) NPPriv_SetParameter(void) { return 0; }
NP_EXPORT(int) NPPriv_SetSignature(void) { return 0; }
NP_EXPORT(int) NPPriv_SetVersion(void) { return 0; }

/* TIR5 requires a checksum to be calculated over the headpose-data
 * and relayed to the game. */
static unsigned cksum(unsigned char buf[], unsigned size)
{
    int rounds = size >> 2;
    int rem = size % 4;

    int c = size;
    int a0 = 0, a2 = 0;

    if (size == 0 || buf == NULL)
        return 0;

    while (rounds != 0)
    {
        a0 = *(short int*)buf;
        a2 = *(short int*)(buf+2);
        buf += 4;
        c += a0;
        a2 ^= (c << 5);
        a2 <<= 11;
        c ^= a2;
        c += (c >> 11);
        --rounds;
    }
    switch (rem)
    {
    case 3:
        a0 = *(short int*)buf;
        a2 = *(signed char*)(buf+2);
        c += a0;
        a2 = (a2 << 2) ^ c;
        c ^= (a2 << 16);
        a2 = (c >> 11);
        break;
    case 2:
        a2 = *(short int*)buf;
        c += a2;
        c ^= (c << 11);
        a2 = (c >> 17);
        break;
    case 1:
        a2 = *(signed char*)(buf);
        c += a2;
        c ^= (c << 10);
        a2 = (c >> 1);
        break;
    default:
        break;
    }
    if (rem != 0)
        c += a2;

    c ^= (c << 3);
    c += (c >> 5);
    c ^= (c << 4);
    c += (c >> 17);
    c ^= (c << 25);
    c += (c >> 6);

    return (unsigned)c;
}

static __inline double clamp(double x, double xmin, double xmax)
{
    if (x > xmax) return xmax;
    if (x < xmin) return xmin;
    return x;
}

static __inline double clamp_(double x)
{
    return clamp(x, -NP_AXIS_MAX, NP_AXIS_MAX);
}

// Drive-Sight, 2026-12-15. Read one locked snapshot per poll. Never keep
// the publisher's mapping alive after it stops. Neutral is a valid frame.
_Static_assert(sizeof(FTMemMap) == 108 && sizeof(tir_data_t) == 68, "ABI");
NP_EXPORT(int) NP_GetData(tir_data_t * data)
{
    if (!data) return 1;
    memset(data, 0, sizeof(*data));
    data->status = 1;
    if (stopped) return 1;
    HANDLE mutex = OpenMutexA(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, FREETRACK_MUTEX);
    if (!mutex) return 1;
    DWORD result = WaitForSingleObject(mutex, 4);
    if (result == WAIT_OBJECT_0 || result == WAIT_ABANDONED) {
        HANDLE mapping = OpenFileMappingA(FILE_MAP_WRITE, FALSE, FT_MM_DATA);
        if (mapping) {
            FTMemMap *mem = MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, sizeof(*mem));
            if (mem) {
                InterlockedExchange((LONG*)&mem->GameId, profile);
                TFreeTrackData pose = mem->data;
                if (pose.CamWidth > 0 && pose.CamHeight > 0) {
                    data->status = 0;
                    data->frame = (short)pose.DataID;
                    data->yaw = (float)clamp_(pose.Yaw * NP_AXIS_MAX / M_PI);
                    data->pitch = (float)clamp_(pose.Pitch * NP_AXIS_MAX / M_PI);
                    data->roll = (float)clamp_(pose.Roll * NP_AXIS_MAX / M_PI);
                    data->tx = (float)clamp_(pose.X * NP_AXIS_MAX / 500.);
                    data->ty = (float)clamp_(pose.Y * NP_AXIS_MAX / 500.);
                    data->tz = (float)clamp_(pose.Z * NP_AXIS_MAX / 500.);
                }
                UnmapViewOfFile(mem);
            }
            CloseHandle(mapping);
        }
        ReleaseMutex(mutex);
    }
    CloseHandle(mutex);
    data->cksum = cksum((unsigned char*)data, sizeof(*data));
    return data->status;
}

NP_EXPORT(int) NP_GetParameter(int arg0, int arg1)
{
    UNUSED(arg0); UNUSED(arg1);
    return 0;
}

/* The signature strings the game verifies, stored XOR-split (as in the
 * reference implementation) so the plaintext does not appear in the DLL. */
static volatile unsigned char part2_2[200] = {
    0xe3, 0xe5, 0x8e, 0xe8, 0x06, 0xd4, 0xab,
    0xcf, 0xfa, 0x51, 0xa6, 0x84, 0x69, 0x52,
    0x21, 0xde, 0x6b, 0x71, 0xe6, 0xac, 0xaa,
    0x16, 0xfc, 0x89, 0xd6, 0xac, 0xe7, 0xf8,
    0x7c, 0x09, 0x6a, 0x8b, 0x8b, 0x64, 0x0b,
    0x7c, 0xc3, 0x61, 0x7f, 0xc2, 0x97, 0xd3,
    0x33, 0xd9, 0x99, 0x59, 0xbe, 0xed, 0xdc,
    0x2c, 0x5d, 0x93, 0x5c, 0xd4, 0xdd, 0xdf,
    0x8b, 0xd5, 0x1d, 0x46, 0x95, 0xbd, 0x10,
    0x5a, 0xa9, 0xd1, 0x9f, 0x71, 0x70, 0xd3,
    0x94, 0x3c, 0x71, 0x5d, 0x53, 0x1c, 0x52,
    0xe4, 0xc0, 0xf1, 0x7f, 0x87, 0xd0, 0x70,
    0xa4, 0x04, 0x07, 0x05, 0x69, 0x2a, 0x16,
    0x15, 0x55, 0x85, 0xa6, 0x30, 0xc8, 0xb6,
    0x00
};

static volatile unsigned char part1_2[200] = {
    0x6d, 0x0b, 0xab, 0x56, 0x74, 0xe6, 0x1c,
    0xff, 0x24, 0xe8, 0x34, 0x8f, 0x00, 0x63,
    0xed, 0x47, 0x5d, 0x9b, 0xe1, 0xe0, 0x1d,
    0x02, 0x31, 0x22, 0x89, 0xac, 0x1f, 0xc0,
    0xbd, 0x29, 0x13, 0x23, 0x3e, 0x98, 0xdd,
    0xd0, 0x2a, 0x98, 0x7d, 0x29, 0xff, 0x2a,
    0x7a, 0x86, 0x6c, 0x39, 0x22, 0x3b, 0x86,
    0x86, 0xfa, 0x78, 0x31, 0xc3, 0x54, 0xa4,
    0x78, 0xaa, 0xc3, 0xca, 0x77, 0x32, 0xd3,
    0x67, 0xbd, 0x94, 0x9d, 0x7e, 0x6d, 0x31,
    0x6b, 0xa1, 0xc3, 0x14, 0x8c, 0x17, 0xb5,
    0x64, 0x51, 0x5b, 0x79, 0x51, 0xa8, 0xcf,
    0x5d, 0x1a, 0xb4, 0x84, 0x9c, 0x29, 0xf0,
    0xe6, 0x69, 0x73, 0x66, 0x0e, 0x4b, 0x3c,
    0x7d, 0x99, 0x8b, 0x4e, 0x7d, 0xaf, 0x86,
    0x92, 0xff
};

static volatile unsigned char part2_1[200] = {
    0x8b, 0x84, 0xfc, 0x8c, 0x71, 0xb5, 0xd9,
    0xaa, 0xda, 0x32, 0xc7, 0xe9, 0x0c, 0x20,
    0x40, 0xd4, 0x4b, 0x02, 0x89, 0xca, 0xde,
    0x61, 0x9d, 0xfb, 0xb3, 0x8c, 0x97, 0x8a,
    0x13, 0x6a, 0x0f, 0xf8, 0xf8, 0x0d, 0x65,
    0x1b, 0xe3, 0x05, 0x1e, 0xb6, 0xf6, 0xd9,
    0x13, 0xad, 0xeb, 0x38, 0xdd, 0x86, 0xfc,
    0x59, 0x2e, 0xf6, 0x2e, 0xf4, 0xb0, 0xb0,
    0xfd, 0xb0, 0x70, 0x23, 0xfb, 0xc9, 0x1a,
    0x50, 0x89, 0x92, 0xf0, 0x01, 0x09, 0xa1,
    0xfd, 0x5b, 0x19, 0x29, 0x73, 0x59, 0x2b,
    0x81, 0x83, 0x9e, 0x11, 0xf3, 0xa2, 0x1f,
    0xc8, 0x24, 0x53, 0x60, 0x0a, 0x42, 0x78,
    0x7a, 0x39, 0xea, 0xc1, 0x59, 0xad, 0xc5,
    0x00
};

static volatile unsigned char part1_1[200] = {
    0x1d, 0x79, 0xce, 0x35, 0x1d, 0x95, 0x79,
    0xdf, 0x4c, 0x8d, 0x55, 0xeb, 0x20, 0x17,
    0x9f, 0x26, 0x3e, 0xf0, 0x88, 0x8e, 0x7a,
    0x08, 0x11, 0x52, 0xfc, 0xd8, 0x3f, 0xb9,
    0xd2, 0x5c, 0x61, 0x03, 0x56, 0xfd, 0xbc,
    0xb4, 0x0a, 0xf1, 0x13, 0x5d, 0x90, 0x0a,
    0x0e, 0xee, 0x09, 0x19, 0x45, 0x5a, 0xeb,
    0xe3, 0xf0, 0x58, 0x5f, 0xac, 0x23, 0x84,
    0x1f, 0xc5, 0xe3, 0xa6, 0x18, 0x5d, 0xb8,
    0x47, 0xdc, 0xe6, 0xf2, 0x0b, 0x03, 0x55,
    0x61, 0xab, 0xe3, 0x57, 0xe3, 0x67, 0xcc,
    0x16, 0x38, 0x3c, 0x11, 0x25, 0x88, 0x8a,
    0x24, 0x7f, 0xf7, 0xeb, 0xf2, 0x5d, 0x82,
    0x89, 0x05, 0x53, 0x32, 0x6b, 0x28, 0x54,
    0x13, 0xf6, 0xe7, 0x21, 0x1a, 0xc6, 0xe3,
    0xe1, 0xff
};

NP_EXPORT(int) NP_GetSignature(tir_signature_t * sig)
{
    int i;

    for (i = 0; i < 200; i++)
        sig->DllSignature[i] = part1_2[i] ^ part1_1[i];
    for (i = 0; i < 200; i++)
        sig->AppSignature[i] = part2_1[i] ^ part2_2[i];
    return 0;
}

NP_EXPORT(int) NP_QueryVersion(unsigned short * version)
{
    *version = 0x0500;
    return 0;
}

NP_EXPORT(int) NP_ReCenter(void)
{
    return 0;
}

NP_EXPORT(int) NP_RegisterProgramProfileID(unsigned short id)
{
    InterlockedExchange(&profile, id);
    return 0;
}

NP_EXPORT(int) NP_RegisterWindowHandle(HWND hwnd)
{
    UNUSED(hwnd);
    return 0;
}

NP_EXPORT(int) NP_RequestData(unsigned short req)
{
    UNUSED(req);
    return 0;
}

NP_EXPORT(int) NP_SetParameter(int arg0, int arg1)
{
    UNUSED(arg0); UNUSED(arg1);
    return 0;
}

NP_EXPORT(int) NP_StartCursor(void) { return 0; }
NP_EXPORT(int) NP_StartDataTransmission(void) { InterlockedExchange(&stopped, 0); return 0; }
NP_EXPORT(int) NP_StopCursor(void) { return 0; }
NP_EXPORT(int) NP_StopDataTransmission(void) { InterlockedExchange(&stopped, 1); return 0; }
NP_EXPORT(int) NP_UnregisterWindowHandle(void) { return 0; }
