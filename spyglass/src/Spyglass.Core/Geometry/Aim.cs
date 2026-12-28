namespace Spyglass.Core.Geometry;

/// <summary>Direction from one point to another: true heading 0–360°, pitch positive up.</summary>
public readonly record struct Aim(double HeadingDeg, double PitchUpDeg);
