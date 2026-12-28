namespace Spyglass.Core.Camera;

/// <summary>Whether Spyglass holds the sim's camera. A closed set: only the nested types exist.</summary>
public abstract record OwnershipState
{
    private OwnershipState()
    {
    }

    /// <summary>Not holding the camera, and not asked to.</summary>
    public sealed record Idle : OwnershipState;

    /// <summary>Asked the sim for the camera; waiting for it to report <see cref="CameraAvailability.Acquired"/>.</summary>
    public sealed record Acquiring : OwnershipState;

    /// <summary>Holding the camera and sending poses.</summary>
    public sealed record Tracking : OwnershipState;

    /// <summary>The camera was taken away. Only the user can ask for it again (ADR 0001, decision 7).</summary>
    public sealed record Lost(LossReason Reason) : OwnershipState;
}
