namespace Spyglass.Core.Camera;

/// <summary>The state after an event, and the camera call to make, if any.</summary>
public readonly record struct OwnershipTransition(OwnershipState State, CameraAction? Action);
