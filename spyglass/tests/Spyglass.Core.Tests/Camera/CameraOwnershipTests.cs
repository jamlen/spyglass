using Spyglass.Core.Camera;
using Xunit;
using static Spyglass.Core.Camera.OwnershipEvent;
using static Spyglass.Core.Camera.OwnershipState;

namespace Spyglass.Core.Tests.Camera;

// Rules from ADR 0001, decisions 6–8.
public class CameraOwnershipTests
{
    private static OwnershipTransition Next(OwnershipState state, OwnershipEvent evt) =>
        CameraOwnership.Next(state, evt);

    [Fact]
    public void Acquire_request_when_idle_starts_acquiring()
    {
        Assert.Equal(new OwnershipTransition(new Acquiring(), CameraAction.Acquire), Next(new Idle(), new AcquireRequested()));
    }

    [Fact]
    public void Acquired_status_while_acquiring_starts_tracking()
    {
        Assert.Equal(new OwnershipTransition(new Tracking(), null),
            Next(new Acquiring(), new StatusReceived(CameraAvailability.Acquired)));
    }

    [Fact]
    public void Not_acquired_status_while_acquiring_keeps_waiting()
    {
        // The reply to subscribing can arrive before the reply to acquiring.
        Assert.Equal(new OwnershipTransition(new Acquiring(), null),
            Next(new Acquiring(), new StatusReceived(CameraAvailability.NotAcquired)));
    }

    [Fact]
    public void User_disabled_status_while_acquiring_is_a_loss()
    {
        Assert.Equal(new OwnershipTransition(new Lost(LossReason.UserDisabled), null),
            Next(new Acquiring(), new StatusReceived(CameraAvailability.UserDisabled)));
    }

    [Fact]
    public void Acquired_status_while_tracking_keeps_tracking()
    {
        Assert.Equal(new OwnershipTransition(new Tracking(), null),
            Next(new Tracking(), new StatusReceived(CameraAvailability.Acquired)));
    }

    [Theory]
    [InlineData(CameraAvailability.NotAcquired, LossReason.NotAcquired)]
    [InlineData(CameraAvailability.AcquiredByOther, LossReason.AcquiredByOther)]
    [InlineData(CameraAvailability.UserDisabled, LossReason.UserDisabled)]
    public void Any_other_status_while_tracking_is_a_loss_without_release(CameraAvailability status, LossReason reason)
    {
        // Releasing a camera we no longer hold only raises another CAMERA_API exception.
        Assert.Equal(new OwnershipTransition(new Lost(reason), null), Next(new Tracking(), new StatusReceived(status)));
    }

    [Fact]
    public void Camera_api_error_while_tracking_is_a_loss()
    {
        Assert.Equal(new OwnershipTransition(new Lost(LossReason.CameraApiError), null),
            Next(new Tracking(), new CameraApiErrorReceived()));
    }

    [Fact]
    public void Camera_api_error_while_idle_is_ignored()
    {
        // Late exceptions from updates sent before a release arrive after it.
        Assert.Equal(new OwnershipTransition(new Idle(), null), Next(new Idle(), new CameraApiErrorReceived()));
    }

    [Fact]
    public void Lost_camera_is_not_reacquired_by_a_status_change()
    {
        Assert.Equal(new OwnershipTransition(new Lost(LossReason.UserDisabled), null),
            Next(new Lost(LossReason.UserDisabled), new StatusReceived(CameraAvailability.NotAcquired)));
    }

    [Fact]
    public void Acquire_request_after_a_loss_acquires_again()
    {
        Assert.Equal(new OwnershipTransition(new Acquiring(), CameraAction.Acquire),
            Next(new Lost(LossReason.UserDisabled), new AcquireRequested()));
    }

    [Fact]
    public void Release_request_while_tracking_releases()
    {
        Assert.Equal(new OwnershipTransition(new Idle(), CameraAction.Release), Next(new Tracking(), new ReleaseRequested()));
    }

    [Fact]
    public void Release_request_while_acquiring_releases()
    {
        Assert.Equal(new OwnershipTransition(new Idle(), CameraAction.Release), Next(new Acquiring(), new ReleaseRequested()));
    }

    [Fact]
    public void Release_request_after_a_loss_goes_idle_without_release()
    {
        Assert.Equal(new OwnershipTransition(new Idle(), null), Next(new Lost(LossReason.CameraApiError), new ReleaseRequested()));
    }

    [Fact]
    public void Plugin_gone_while_tracking_releases()
    {
        Assert.Equal(new OwnershipTransition(new Idle(), CameraAction.Release), Next(new Tracking(), new PluginGone()));
    }

    [Fact]
    public void Plugin_gone_while_acquiring_releases()
    {
        Assert.Equal(new OwnershipTransition(new Idle(), CameraAction.Release), Next(new Acquiring(), new PluginGone()));
    }

    [Fact]
    public void Plugin_gone_after_a_loss_goes_idle_without_release()
    {
        Assert.Equal(new OwnershipTransition(new Idle(), null), Next(new Lost(LossReason.UserDisabled), new PluginGone()));
    }

    [Fact]
    public void Sim_disconnect_while_tracking_is_a_loss()
    {
        Assert.Equal(new OwnershipTransition(new Lost(LossReason.SimDisconnected), null), Next(new Tracking(), new SimDisconnected()));
    }

    [Fact]
    public void Sim_disconnect_while_idle_stays_idle()
    {
        Assert.Equal(new OwnershipTransition(new Idle(), null), Next(new Idle(), new SimDisconnected()));
    }

    [Fact]
    public void Acquire_request_while_tracking_changes_nothing()
    {
        Assert.Equal(new OwnershipTransition(new Tracking(), null), Next(new Tracking(), new AcquireRequested()));
    }

    [Fact]
    public void Only_tracking_sends_camera_poses()
    {
        OwnershipState[] states = [new Idle(), new Acquiring(), new Tracking(), new Lost(LossReason.NotAcquired)];

        Assert.Equal([false, false, true, false], states.Select(CameraOwnership.SendsPose));
    }
}
