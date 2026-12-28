// SPDX-License-Identifier: LGPL-3.0-or-later
// Ported from node-simconnect (https://github.com/EvenAR/node-simconnect); see ../../../../README.md.
#pragma once

#include <cstddef>
#include <cstdint>

#if defined(_WIN32) && defined(SPYGLASS_MSFS_CLIENT_BUILD)
#define SPYGLASS_MSFS_API extern "C" __declspec(dllexport)
#elif defined(_WIN32)
#define SPYGLASS_MSFS_API extern "C" __declspec(dllimport)
#else
#define SPYGLASS_MSFS_API extern "C"
#endif

/// Talks to MSFS 2024 as SimConnect does. Not thread-safe: use a client from one thread.
namespace spyglass::msfs::client {

/// What a message from MSFS is: `Message::id`.
enum class MessageId : std::uint32_t {
    Exception = 1,
    Open = 2,
    Quit = 3,
    Event = 4,
    ObjectData = 8,
    ObjectDataByType = 9,
    CameraData = 40,
    CameraStatus = 41,
    CommBus = 43,
};

enum class DataType : std::uint32_t { Float64 = 4, String32 = 6 };
enum class Period : std::uint32_t { Never = 0, VisualFrame = 2, Second = 4 };
enum class ObjectType : std::uint32_t { Aircraft = 2 };
/// What a camera's position or rotation is relative to.
enum class Referential : std::uint32_t { World = 2 };
enum class CameraState : std::uint32_t {
    NotAcquired = 0,
    Acquired = 1,
    AcquiredByOther = 2,
    UserDisabled = 3
};
enum class Broadcast : std::uint32_t { ToJs = 1 };

/// The user's own aircraft, as an object.
inline constexpr std::uint32_t kUserObject = 0;
inline constexpr std::uint32_t kHighestPriority = 1;
/// The exception for a camera call MSFS refused.
inline constexpr std::uint32_t kCameraException = 46;
/// `cameraSet`: use the position, rotation and field of view.
inline constexpr std::uint32_t kMaskRotation = 0x0B;
/// `cameraSet`: use the referentials.
inline constexpr std::uint32_t kMaskReferential = 0x10;

#pragma pack(push, 1)
/// What every message starts with. `size` counts the whole message.
struct Message {
    std::uint32_t size, version, id;
};

struct ExceptionMessage : Message {
    std::uint32_t exception, sendId, parameter;
};

struct OpenMessage : Message {
    char application[256];
    std::uint32_t major, minor, buildMajor, buildMinor;
    std::uint32_t simConnectMajor, simConnectMinor, simConnectBuildMajor, simConnectBuildMinor;
    std::uint32_t reserved1, reserved2;
};

struct EventMessage : Message {
    std::uint32_t group, event, data;
};

/// `ObjectData` and `ObjectDataByType`. The data follows it.
struct ObjectDataMessage : Message {
    std::uint32_t request, object, definition, flags, entry, outOf, count;
};

struct Camera {
    double x, y, z;
    Referential positionReferential;
    std::uint32_t positionObject;
    double targetX, targetY, targetZ;
    float pitch, bank, heading;
    Referential rotationReferential;
    std::uint32_t rotationObject;
    double fov;
};

struct CameraDataMessage : Message {
    Camera camera;
};

struct CameraStatusMessage : Message {
    CameraState state;
    std::uint32_t gameControlled;
};

/// The text follows it. A long one comes in `outOf` messages, `entry` counting from 0.
struct CommBusMessage : Message {
    std::uint32_t request, arraySize, entry, outOf, event;
};
#pragma pack(pop)

struct Client;

/// Connects to MSFS on this PC and introduces itself as `name`; null if MSFS isn't there. MSFS answers
/// with an `OpenMessage`: make no other call before it.
SPYGLASS_MSFS_API Client* msfsOpen(const char* name);

/// Sends what is waiting, for up to half a second, and disconnects.
SPYGLASS_MSFS_API void msfsClose(Client* client);

enum class Next : std::uint32_t { Got = 0, None = 1, Gone = 2 };
/// Points `message` at the next message, which lasts until the next call of `msfsNext` or `msfsClose`.
/// `Gone` once the connection has closed or broken.
SPYGLASS_MSFS_API Next msfsNext(Client* client, const Message** message);

/// The id of the last call sent, which an `ExceptionMessage` names.
SPYGLASS_MSFS_API std::uint32_t msfsLastSentId(const Client* client);

// The calls. Each queues one, never waiting for MSFS, and is false if the connection has gone. MSFS answers
// a wrong one with an `ExceptionMessage`. Text is cut to 255 bytes.

/// `units` may be null, for text.
SPYGLASS_MSFS_API bool msfsAddToDataDefinition(Client* client, std::uint32_t definition, const char* variable,
                                               const char* units, DataType type);
SPYGLASS_MSFS_API bool msfsRequestData(Client* client, std::uint32_t request, std::uint32_t definition,
                                       std::uint32_t object, Period period);
SPYGLASS_MSFS_API bool msfsRequestDataByType(Client* client, std::uint32_t request, std::uint32_t definition,
                                             std::uint32_t radiusM, ObjectType type);

/// Makes `event` known to MSFS as the client's own.
SPYGLASS_MSFS_API bool msfsMapEvent(Client* client, std::uint32_t event);
SPYGLASS_MSFS_API bool msfsAddEventToGroup(Client* client, std::uint32_t group, std::uint32_t event);
SPYGLASS_MSFS_API bool msfsSetGroupPriority(Client* client, std::uint32_t group, std::uint32_t priority);
/// Has the keys `input` send `down` and `up`.
SPYGLASS_MSFS_API bool msfsMapInput(Client* client, std::uint32_t inputGroup, const char* input,
                                    std::uint32_t down, std::uint32_t up);
SPYGLASS_MSFS_API bool msfsSetInputGroupPriority(Client* client, std::uint32_t inputGroup,
                                                 std::uint32_t priority);
SPYGLASS_MSFS_API bool msfsSetInputGroupOn(Client* client, std::uint32_t inputGroup, bool on);

SPYGLASS_MSFS_API bool msfsCameraAcquire(Client* client, const char* name);
/// `definition` is the camera to go back to; empty for the one before.
SPYGLASS_MSFS_API bool msfsCameraRelease(Client* client, const char* definition);
SPYGLASS_MSFS_API bool msfsCameraSet(Client* client, const Camera* camera, std::uint32_t mask);
SPYGLASS_MSFS_API bool msfsCameraGet(Client* client, Referential referential);
SPYGLASS_MSFS_API bool msfsSubscribeToCameraStatus(Client* client);

SPYGLASS_MSFS_API bool msfsSubscribeToCommBus(Client* client, std::uint32_t event, const char* name);
SPYGLASS_MSFS_API bool msfsCallCommBus(Client* client, const char* name, Broadcast to, const char* data,
                                       std::uint32_t size);

}  // namespace spyglass::msfs::client
