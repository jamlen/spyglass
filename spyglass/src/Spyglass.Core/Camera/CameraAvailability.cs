namespace Spyglass.Core.Camera;

/// <summary>The sim's view of the add-on camera, as SIMCONNECT_CAMERA_AVAILABILITY reports it.</summary>
public enum CameraAvailability
{
    /// <summary>No add-on holds the camera.</summary>
    NotAcquired,

    /// <summary>Spyglass holds the camera.</summary>
    Acquired,

    /// <summary>Another add-on took the camera.</summary>
    AcquiredByOther,

    /// <summary>The user revoked or blocked add-on cameras in the sim's camera panel.</summary>
    UserDisabled,
}
