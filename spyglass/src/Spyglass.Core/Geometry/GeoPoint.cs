namespace Spyglass.Core.Geometry;

/// <summary>A position: latitude/longitude in degrees, altitude in metres MSL.</summary>
public readonly record struct GeoPoint(double LatDeg, double LonDeg, double AltM);
