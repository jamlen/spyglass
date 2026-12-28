using Spyglass.Core.Geometry;
using Xunit;

namespace Spyglass.Core.Tests.Geometry;

public class GeoMathTests
{
    private static readonly GeoPoint Origin = new(53.35, -2.27, 100);

    [Fact]
    public void Aim_at_target_due_north_on_same_level_has_heading_zero()
    {
        var target = GeoMath.Offset(Origin, bearingDeg: 0, distanceM: 1000, upM: 0);

        Assert.Equal(0, GeoMath.AimFrom(Origin, target).HeadingDeg, precision: 3);
    }

    [Fact]
    public void Aim_at_target_due_east_has_heading_ninety()
    {
        var target = GeoMath.Offset(Origin, bearingDeg: 90, distanceM: 1000, upM: 0);

        Assert.Equal(90, GeoMath.AimFrom(Origin, target).HeadingDeg, precision: 2);
    }

    [Fact]
    public void Aim_heading_is_in_zero_to_360()
    {
        var target = GeoMath.Offset(Origin, bearingDeg: 300, distanceM: 1000, upM: 0);

        Assert.Equal(300, GeoMath.AimFrom(Origin, target).HeadingDeg, precision: 2);
    }

    [Fact]
    public void Aim_at_target_as_far_above_as_away_has_pitch_up_45()
    {
        var target = GeoMath.Offset(Origin, bearingDeg: 45, distanceM: 1000, upM: 1000);

        Assert.Equal(45, GeoMath.AimFrom(Origin, target).PitchUpDeg, precision: 2);
    }

    [Fact]
    public void Aim_at_target_below_has_negative_pitch()
    {
        var target = GeoMath.Offset(Origin, bearingDeg: 45, distanceM: 1000, upM: -1000);

        Assert.Equal(-45, GeoMath.AimFrom(Origin, target).PitchUpDeg, precision: 2);
    }

    [Fact]
    public void Offset_one_km_north_from_equator_moves_latitude_by_arc_length()
    {
        var moved = GeoMath.Offset(new GeoPoint(0, 0, 0), bearingDeg: 0, distanceM: 1000, upM: 0);

        Assert.Equal(1000 / GeoMath.EarthRadiusM * 180 / Math.PI, moved.LatDeg, precision: 9);
    }

    [Fact]
    public void Offset_adds_height_to_altitude()
    {
        var moved = GeoMath.Offset(Origin, bearingDeg: 0, distanceM: 0, upM: 30);

        Assert.Equal(130, moved.AltM, precision: 9);
    }
}
