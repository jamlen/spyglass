namespace Spyglass.Core.Camera;

/// <summary>Why Spyglass no longer holds the camera.</summary>
public enum LossReason
{
    /// <summary>The sim reported the camera as not acquired.</summary>
    NotAcquired,

    /// <summary>Another add-on took the camera.</summary>
    AcquiredByOther,

    /// <summary>The user revoked or blocked add-on cameras.</summary>
    UserDisabled,

    /// <summary>The sim raised a CAMERA_API exception for an update.</summary>
    CameraApiError,

    /// <summary>The SimConnect connection closed.</summary>
    SimDisconnected,
}
