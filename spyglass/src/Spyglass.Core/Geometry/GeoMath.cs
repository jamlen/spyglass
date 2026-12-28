namespace Spyglass.Core.Geometry;

/// <summary>Spherical-earth geometry for camera placement and aiming.</summary>
public static class GeoMath
{
    /// <summary>Mean earth radius (IUGG), metres.</summary>
    public const double EarthRadiusM = 6_371_008.8;

    /// <summary>The point <paramref name="distanceM"/> along <paramref name="bearingDeg"/> from
    /// <paramref name="origin"/>, raised by <paramref name="upM"/>.</summary>
    public static GeoPoint Offset(GeoPoint origin, double bearingDeg, double distanceM, double upM)
    {
        double lat1 = Rad(origin.LatDeg), lon1 = Rad(origin.LonDeg), brg = Rad(bearingDeg);
        double d = distanceM / EarthRadiusM;
        double lat2 = Math.Asin(Math.Sin(lat1) * Math.Cos(d) + Math.Cos(lat1) * Math.Sin(d) * Math.Cos(brg));
        double lon2 = lon1 + Math.Atan2(Math.Sin(brg) * Math.Sin(d) * Math.Cos(lat1),
                                        Math.Cos(d) - Math.Sin(lat1) * Math.Sin(lat2));
        return new GeoPoint(Deg(lat2), Deg(lon2), origin.AltM + upM);
    }

    /// <summary>Heading and pitch to look from <paramref name="from"/> at <paramref name="to"/>.
    /// Pitch ignores earth curvature, which is under 0.5° below ~8 km range.</summary>
    public static Aim AimFrom(GeoPoint from, GeoPoint to)
    {
        double lat1 = Rad(from.LatDeg), lat2 = Rad(to.LatDeg), dLon = Rad(to.LonDeg - from.LonDeg);
        double y = Math.Sin(dLon) * Math.Cos(lat2);
        double x = Math.Cos(lat1) * Math.Sin(lat2) - Math.Sin(lat1) * Math.Cos(lat2) * Math.Cos(dLon);
        double heading = (Deg(Math.Atan2(y, x)) + 360) % 360;
        double pitch = Deg(Math.Atan2(to.AltM - from.AltM, GroundDistanceM(from, to)));
        return new Aim(heading, pitch);
    }

    /// <summary>Great-circle (haversine) distance, metres, ignoring altitude.</summary>
    public static double GroundDistanceM(GeoPoint a, GeoPoint b)
    {
        double dLat = Rad(b.LatDeg - a.LatDeg), dLon = Rad(b.LonDeg - a.LonDeg);
        double h = Math.Pow(Math.Sin(dLat / 2), 2)
                 + Math.Cos(Rad(a.LatDeg)) * Math.Cos(Rad(b.LatDeg)) * Math.Pow(Math.Sin(dLon / 2), 2);
        return 2 * EarthRadiusM * Math.Asin(Math.Sqrt(h));
    }

    private static double Rad(double deg) => deg * Math.PI / 180;
    private static double Deg(double rad) => rad * 180 / Math.PI;
}
