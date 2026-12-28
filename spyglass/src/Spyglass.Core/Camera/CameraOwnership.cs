using static Spyglass.Core.Camera.OwnershipEvent;
using static Spyglass.Core.Camera.OwnershipState;

namespace Spyglass.Core.Camera;

/// <summary>Who holds the sim's camera, driven only by user requests, camera status and errors,
/// never by call return codes, which report success even after a revoke (ADR 0001, decision 6).</summary>
public static class CameraOwnership
{
    /// <summary>The state after <paramref name="evt"/>, and the camera call it requires.</summary>
    public static OwnershipTransition Next(OwnershipState state, OwnershipEvent evt) => (state, evt) switch
    {
        (Idle, SimDisconnected) => Stay(state),
        (_, SimDisconnected) => To(new Lost(LossReason.SimDisconnected)),

        (Idle or Lost, AcquireRequested) => To(new Acquiring(), CameraAction.Acquire),

        (Acquiring or Tracking, ReleaseRequested or PluginGone) => To(new Idle(), CameraAction.Release),
        (Lost, ReleaseRequested or PluginGone) => To(new Idle()),

        (Acquiring or Tracking, StatusReceived { Availability: CameraAvailability.Acquired }) => To(new Tracking()),
        // The reply to subscribing can arrive before the reply to acquiring.
        (Acquiring, StatusReceived { Availability: CameraAvailability.NotAcquired }) => Stay(state),
        (Acquiring or Tracking, StatusReceived status) => To(new Lost(ReasonFor(status.Availability))),
        (Acquiring or Tracking, CameraApiErrorReceived) => To(new Lost(LossReason.CameraApiError)),

        _ => Stay(state),
    };

    /// <summary>Whether camera poses should be sent in <paramref name="state"/>.</summary>
    public static bool SendsPose(OwnershipState state) => state is Tracking;

    private static OwnershipTransition To(OwnershipState state, CameraAction? action = null) => new(state, action);

    private static OwnershipTransition Stay(OwnershipState state) => new(state, null);

    private static LossReason ReasonFor(CameraAvailability availability) => availability switch
    {
        CameraAvailability.NotAcquired => LossReason.NotAcquired,
        CameraAvailability.AcquiredByOther => LossReason.AcquiredByOther,
        CameraAvailability.UserDisabled => LossReason.UserDisabled,
        _ => throw new ArgumentOutOfRangeException(nameof(availability), availability, "[CORE-OWN-1] no loss reason for this availability"),
    };
}
