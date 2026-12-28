namespace Spyglass.Core.Camera;

/// <summary>A call Spyglass must make to the sim's camera after a transition.</summary>
public enum CameraAction
{
    /// <summary>Ask the sim for the add-on camera.</summary>
    Acquire,

    /// <summary>Hand the camera back to the sim.</summary>
    Release,
}
