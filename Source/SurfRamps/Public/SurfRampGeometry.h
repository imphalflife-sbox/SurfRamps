#pragma once

#include "CoreMinimal.h"

// Pure ramp geometry: no engine/world state, so it can be unit-tested later (same split as
// HalfLifeMovement's HLMovementCore). A ramp is a closed 2D cross-section (the "profile") swept along
// a path of frames. Collision quality is the point: each profile edge becomes ONE welded strip along
// the whole path (shared vertices between consecutive frames), so there are no per-segment seams for
// the player capsule to snag on -- unlike FG's box-proxy spline collision.
namespace SurfRampGeometry
{
	// A cross-section: closed polygon in the path frame's (Right, Up) plane, counter-clockwise when
	// viewed looking along +Forward (Right to the right, Up up). The last point connects back to the first.
	struct FProfile
	{
		TArray<FVector2D> Points; // X = along Right, Y = along Up (cm)
	};

	// One sample along the path. Forward/Right/Up are orthonormal (Up = Forward x Right in UE's frame).
	struct FRampFrame
	{
		FVector Location = FVector::ZeroVector;
		FVector Forward = FVector::ForwardVector;
		FVector Right = FVector::RightVector;
		FVector Up = FVector::UpVector;
		float   Distance = 0.0f; // arc length from the path start (cm), used for UVs
	};

	struct FMeshData
	{
		TArray<FVector>   Vertices;
		TArray<int32>     Triangles;
		TArray<FVector>   Normals;
		TArray<FVector2D> UVs;
		TArray<FVector>   Tangents; // unit, perpendicular to the normal (along the path on strips)
	};

	// Symmetric surf prism: two faces at FaceAngleDeg from horizontal meeting at a ridge of height
	// Height above a flat base. The classic floating surf ramp.
	FProfile MakePrismProfile(float FaceAngleDeg, float Height);

	// Single-sided landing ramp: a face at FaceAngleDeg from the top (Height) down, curving through a
	// transition of radius TransitionRadius to horizontal, then a flat apron of ApronWidth, all on a
	// slab Thickness deep. The bottom of the curve is where the surface becomes walkable -- the spot
	// where "Landed" (and fall damage) can fire. The face descends toward +Right.
	FProfile MakeLandingProfile(float FaceAngleDeg, float Height, float TransitionRadius, float ApronWidth, float Thickness);

	// Straight path of Length along +X, descending at PitchDeg (positive = downhill), with constant bank.
	TArray<FRampFrame> MakeStraightPath(float Length, float PitchDeg, float BankDeg);

	// Horizontal arc turning TurnDeg (positive = right) with TurnRadius, constant bank, sampled every
	// ~SampleSpacing cm (at least 8 segments).
	TArray<FRampFrame> MakeTurnPath(float TurnRadius, float TurnDeg, float BankDeg, float SampleSpacing = 100.0f);

	// One-sided surf ramp (half prism): vertical back at Right = 0, face sloping down toward +Right
	// (toward -Right when mirrored), flat base. Stays CCW when mirrored.
	FProfile MakeHalfPrismProfile(float FaceAngleDeg, float Height, bool bMirrored);

	// --- Ramp segments (what the buildable stores) ---------------------------------------------

	// Circular-arc rule: the end tangent that makes the P0->P1 segment a circular arc tangent to T0
	// (T0 reflected across the chord). Unit vector; returns T0 for a ~zero chord. Straight above a
	// horizontal start gives -T0 (half circle); up-and-ahead equally gives a quarter circle.
	FVector ArcEndTangent(const FVector& P0, const FVector& T0, const FVector& P1);

	// A segment: cubic Hermite P0->P1 with UNIT tangents T0/T1 (magnitude is derived to match a
	// circular arc), the un-rolled Up at the start, and roll (deg) at each end, interpolated.
	struct FSegment
	{
		FVector P0 = FVector::ZeroVector;
		FVector T0 = FVector::ForwardVector;
		FVector P1 = FVector::ZeroVector;
		FVector T1 = FVector::ForwardVector;
		FVector StartUp = FVector::UpVector;
		float   Roll0Deg = 0.0f;
		float   Roll1Deg = 0.0f;
	};

	// The end of a segment, which is everything the next chained segment needs to start exactly on it.
	struct FSegmentEnd
	{
		FVector Location = FVector::ZeroVector;
		FVector Tangent = FVector::ForwardVector;
		FVector UpNoRoll = FVector::UpVector;
		float   RollDeg = 0.0f;
	};

	// Sample the segment (~SampleSpacing cm, at least 8 steps) with rotation-minimizing frames
	// (double reflection, Wang et al. 2008) carried from StartUp, then rolled. No flips through vertical.
	TArray<FRampFrame> MakeSegmentPath(const FSegment& Seg, float SampleSpacing = 100.0f);
	FSegmentEnd    GetSegmentEnd(const FSegment& Seg, float SampleSpacing = 100.0f);

	// Next segment continuing Prev (same point, tangent, un-rolled Up and roll) to P1, T1 by the arc rule.
	FSegment ChainSegment(const FSegmentEnd& Prev, const FVector& P1, float Roll1Deg);

	// Start Up for a fresh ramp: world up made perpendicular to T0 (FallbackForward when T0 is ~vertical).
	FVector MakeFreshStartUp(const FVector& T0, const FVector& FallbackForward);

	// Start frame for a ramp drawn along a wall: Up as close to world up as possible with the profile's
	// Right along the wall normal; bMirrored set so a one-sided ramp's face slopes AWAY from the wall.
	struct FWallStart
	{
		FVector StartUp = FVector::UpVector;
		bool    bMirrored = false;
	};
	FWallStart MakeWallStart(const FVector& WallNormal, const FVector& T0);

	// --- Placement (what the hologram uses) ----------------------------------------------------

	// Drawing-plane normal: the plane contains tangent T and is turned about T to face the camera
	// (ViewDir with its T component removed). Fallback when looking along T.
	FVector DrawPlaneNormal(const FVector& T, const FVector& ViewDir, const FVector& Fallback = FVector::UpVector);

	// Aim ray onto plane (P, N). If the ray is parallel to the plane or the hit is behind the ray
	// start (or beyond MaxReach), returns the point MaxReach along the ray instead.
	FVector AimOnPlane(const FVector& RayStart, const FVector& RayDir, const FVector& P, const FVector& N, float MaxReach = 6000.0f);

	enum class ESegmentError : uint8 { None, TooShort, TooLong, BendTooSharp, PastVertical };

	// Keeps each segment within a quarter circle in a vertical plane (loops = chained quarters):
	// - Flat/pitched start (|T0.z| <= ~0.94): if the arc to P1 would end steeper than ~70 deg, P1 moves
	//   onto the start's vertical plane and the arc is cut where it points exactly vertical (clamping
	//   ends that would curve past vertical).
	// - Steep start (a loop's vertical end): needs StartUp (the start frame's up; its horizontal part
	//   names the loop plane). P1 is projected into that plane and the arc may not pass horizontal,
	//   so the top/bottom of a loop is the next quarter. Without StartUp, P1 is returned unchanged.
	FVector ConstrainSteepEnd(const FVector& P0, const FVector& T0, const FVector& P1, const FVector& StartUp = FVector::ZeroVector);

	// Chord length in [MinChord, MaxChord], bend <= MaxBendDeg, and the end not behind the start.
	ESegmentError ValidateSegment(const FSegment& S, float MinChord = 200.0f, float MaxChord = 6000.0f, float MaxBendDeg = 180.0f);

	// Arc length of the sampled segment (cm).
	float SegmentLength(const FSegment& S, float SampleSpacing = 100.0f);

	// The end to chain from when extending a segment backwards from its START: location P0, tangent
	// -T0, the start's un-rolled Up, roll negated (same physical bank). A one-sided ramp chained from
	// here must flip bMirrored to keep its face on the same side.
	FSegmentEnd ReverseStart(const FSegment& S);

	// Line O + t*D (D unit): the t of the point nearest the aim ray (RayStart, RayDir unit). Looking along the
	// line (no unique nearest point) returns Fallback.
	float LineAimParam(const FVector& O, const FVector& D, const FVector& RayStart, const FVector& RayDir, float Fallback = 0.0f);

	// A point on a building's face snapped to that building's grid (Grid cm, measured from its origin) in the
	// face's plane: the two local axes across the face are rounded, the one along Normal (into the face) kept.
	// Used for wall starts (FG's own grid helper only handles floors).
	FVector SnapToFaceGrid(const FTransform& Building, const FVector& Point, const FVector& Normal, float Grid);

	// Of a building's four horizontal axes (+-Forward, +-Right, flattened), the one closest to View (flattened).
	FVector NearestAxis(const FVector& Forward, const FVector& Right, const FVector& View);

	// Distance from Point to the aim ray (Start + t*Dir, 0 <= t <= MaxReach); huge if behind or out of reach.
	float RayPointDistance(const FVector& Point, const FVector& Start, const FVector& Dir, float MaxReach);

	// Build cost / dismantle refund multiplier: 1 per 4 m of length (min 1) x 1/2/4 for 2/4/8 m ramps.
	int32 CostUnits(float Length, float Height);

	// The ramp's cross-section choice (variant + size + which side a one-sided face is on).
	struct FRampShape
	{
		bool  bOneSided = false;
		float FaceAngleDeg = 55.0f;
		float Height = 400.0f;
		bool  bMirrored = false;
	};

	// The full ramp mesh for one segment (what the buildable and the hologram preview both render).
	FMeshData MakeRampMesh(const FRampShape& Shape, const FSegment& S, bool bCapStart = true, bool bCapEnd = true);

	// --- Visible-mesh texturing (FG concrete ramp trim sheet) -------------------------------------

	// One texture axis of the trim mapping. Distance d across a face (or along a segment) of total
	// width W maps to a texture coordinate: within BorderCm of either side it runs EdgeUV -> InnerUV
	// (the border trim); further in it ping-pongs InnerUV <-> CenterUV every HalfPeriodCm (mirrored
	// plain concrete), so borders only ever appear at the real edges.
	struct FTrimAxis
	{
		float EdgeUV = 0.0f;
		float InnerUV = 0.0f;
		float CenterUV = 0.0f;
		float BorderCm = 40.0f;
		float HalfPeriodCm = 360.0f;
	};

	// Layout of TX_ConcreteRamp_BC (2048x1024, ~0.909 cm/px): the left strip is one ramp surface,
	// mirrored at x=0 (centre), border at the outer edge (x 395..440) and at both ends (y 20..110),
	// panel joint at y 510. Caps use a plain region.
	struct FTrimLayout
	{
		FTrimAxis Across { 440.0f / 2048.0f, 395.0f / 2048.0f, 2.0f / 2048.0f, 40.9f, 357.2f };
		FTrimAxis Along  { 20.0f / 1024.0f, 110.0f / 1024.0f, 510.0f / 1024.0f, 81.8f, 363.6f };
		FVector2D CapUVMin { 680.0f / 2048.0f, 610.0f / 1024.0f };
		FVector2D CapUVMax { 1050.0f / 2048.0f, 990.0f / 1024.0f };
	};

	// FG's ramp trim sheets come in two layouts:
	// - Concrete / Asphalt / Polished concrete (2048x1024): FTrimLayout's defaults above.
	// - FICSIT (512x1024) and Grip metal (1024x2048): portrait sheets whose top-left block is the ramp
	//   surface (mirrored at x=0), with a dark frame to its right (thin) and below it (the end trim).
	//   The rest of those sheets are striped side panels, so faces must stay inside that block.
	FTrimLayout ConcreteRampLayout();
	FTrimLayout FicsitRampLayout();
	FTrimLayout GripMetalRampLayout();

	float TrimCoord(const FTrimAxis& Axis, float D, float Width);
	// Every distance where TrimCoord has a kink (plus 0, W and W/2), strictly increasing.
	TArray<float> TrimBreakpoints(const FTrimAxis& Axis, float Width);

	// The VISIBLE mesh: same surface as Sweep (vertices on its faces), split into quads at the trim
	// breakpoints (unshared vertices per quad, exact UVs/tangents). Collision keeps using Sweep.
	FMeshData SweepTrimmed(const FProfile& Profile, const TArray<FRampFrame>& Path, const FTrimLayout& Layout,
		bool bCapStart = true, bool bCapEnd = true);

	// The VISIBLE ramp mesh (trim-sheet mapped, finer quads) for a shape/segment; MakeRampMesh stays the
	// collision mesh.
	FMeshData MakeRampVisualMesh(const FRampShape& Shape, const FSegment& S, const FTrimLayout& Layout = FTrimLayout());

	// --- Boosters ---------------------------------------------------------------------------------

	// The path frame at arc distance D (clamped to the path), interpolated between samples.
	FRampFrame FrameAtDistance(const TArray<FRampFrame>& Path, float D);

	// The path frame nearest to Point (interpolated between samples): its Forward is the ramp's direction there.
	FRampFrame NearestFrame(const TArray<FRampFrame>& Path, const FVector& Point);

	// The profile edges a player surfs on (outward normal pointing up): both faces of a prism, the face of
	// a half prism; not the base or a one-sided ramp's vertical back. Pairs of profile point indices.
	TArray<TPair<int32, int32>> SurfFaceEdges(const FProfile& Profile);

	// Booster chevrons: a row of ">" marks on every surf face, every Spacing cm, pointing along the
	// segment (against it when bReversed), floating Offset cm above the face. UV.X = arc distance in the
	// push direction (m), UV.Y = across the face (0..1), for a panning material.
	FMeshData MakeChevronMesh(const FRampShape& Shape, const FSegment& S, bool bReversed,
		float Spacing = 400.0f, float Offset = 1.5f);

	// Sweep Profile along Path: one flat-shaded strip per profile edge (welded along the path), plus
	// fan-triangulated end caps (profiles here are star-shaped from point 0), each optional so chained
	// joins can omit them. Triangles are wound for UE's convention (front face where (C-A)x(B-A)
	// points along the normal).
	FMeshData Sweep(const FProfile& Profile, const TArray<FRampFrame>& Path, bool bCapStart = true, bool bCapEnd = true);
}
