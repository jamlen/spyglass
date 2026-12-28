namespace Spyglass.Core.Camera;

/// <summary>Something that can change who holds the camera. A closed set: only the nested types exist.</summary>
public abstract record OwnershipEvent
{
    private OwnershipEvent()
    {
    }

    /// <summary>The user asked for the camera.</summary>
    public sealed record AcquireRequested : OwnershipEvent;

    /// <summary>The user asked to hand the camera back.</summary>
    public sealed record ReleaseRequested : OwnershipEvent;

    /// <summary>The sim sent a camera status message.</summary>
    public sealed record StatusReceived(CameraAvailability Availability) : OwnershipEvent;

    /// <summary>The sim raised a CAMERA_API exception.</summary>
    public sealed record CameraApiErrorReceived : OwnershipEvent;

    /// <summary>The SimConnect connection closed.</summary>
    public sealed record SimDisconnected : OwnershipEvent;

    /// <summary>The plugin stopped sending messages (ADR 0002, decision 7).</summary>
    public sealed record PluginGone : OwnershipEvent;
}
