#include "Misc/AutomationTest.h"
#include "SurfRampGeometry.h"

using namespace SurfRampGeometry;

namespace
{
	constexpr EAutomationTestFlags PlacementTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	bool NearV(const FVector& A, const FVector& B, float Tol = 0.01f) { return (A - B).GetAbsMax() <= Tol; }

	FSegment Straight(float Len)
	{
		FSegment S;
		S.T0 = FVector(1, 0, 0);
		S.P1 = FVector(Len, 0, 0);
		S.T1 = FVector(1, 0, 0);
		S.StartUp = FVector(0, 0, 1);
		return S;
	}

	FSegment Quarter()
	{
		FSegment S;
		S.T0 = FVector(1, 0, 0);
		S.P1 = FVector(1000, 0, 1000);
		S.T1 = ArcEndTangent(S.P0, S.T0, S.P1);
		S.StartUp = FVector(0, 0, 1);
		return S;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfPlaceDrawPlaneTest, "SurfRamps.Placement.DrawPlane", PlacementTestFlags)
bool FSurfPlaceDrawPlaneTest::RunTest(const FString&)
{
	TestTrue(TEXT("from above: horizontal plane"), NearV(DrawPlaneNormal(FVector(1, 0, 0), FVector(0, 0, -1)), FVector(0, 0, -1)));
	TestTrue(TEXT("from the side: vertical plane"), NearV(DrawPlaneNormal(FVector(1, 0, 0), FVector(0, 1, 0)), FVector(0, 1, 0)));
	TestTrue(TEXT("view along the tangent: fallback"), NearV(DrawPlaneNormal(FVector(1, 0, 0), FVector(1, 0, 0)), FVector::UpVector));

	const FVector N(0, 0, 1);
	TestTrue(TEXT("ray hits the plane 500 cm away"),
		NearV(AimOnPlane(FVector(0, 0, 500), FVector(0, 0, -1), FVector::ZeroVector, N), FVector::ZeroVector));
	TestTrue(TEXT("ray pointing away clamps to max reach"),
		NearV(AimOnPlane(FVector(0, 0, 500), FVector(0, 0, 1), FVector::ZeroVector, N), FVector(0, 0, 6500)));
	TestTrue(TEXT("ray parallel clamps to max reach"),
		NearV(AimOnPlane(FVector(0, 0, 500), FVector(1, 0, 0), FVector::ZeroVector, N), FVector(6000, 0, 500)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfPlaceValidateTest, "SurfRamps.Placement.Validate", PlacementTestFlags)
bool FSurfPlaceValidateTest::RunTest(const FString&)
{
	TestTrue(TEXT("150 cm is too short"), ValidateSegment(Straight(150.0f)) == ESegmentError::TooShort);
	TestTrue(TEXT("7000 cm is too long"), ValidateSegment(Straight(7000.0f)) == ESegmentError::TooLong);
	TestTrue(TEXT("3000 cm straight is fine"), ValidateSegment(Straight(3000.0f)) == ESegmentError::None);


	FSegment Behind;
	Behind.T0 = FVector(1, 0, 0);
	Behind.P1 = FVector(-1000, 0, 100);
	Behind.T1 = ArcEndTangent(Behind.P0, Behind.T0, Behind.P1);
	TestTrue(TEXT("end behind the start is too sharp"), ValidateSegment(Behind) == ESegmentError::BendTooSharp);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfPlaceLengthTest, "SurfRamps.Placement.Length", PlacementTestFlags)
bool FSurfPlaceLengthTest::RunTest(const FString&)
{
	TestTrue(TEXT("straight 3000"), FMath::Abs(SegmentLength(Straight(3000.0f)) - 3000.0f) <= 1.0f);
	TestTrue(TEXT("quarter circle r=1000 ~ 1571"), FMath::Abs(SegmentLength(Quarter()) - 1570.8f) <= 16.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfPlaceReverseTest, "SurfRamps.Placement.ReverseEnd", PlacementTestFlags)
bool FSurfPlaceReverseTest::RunTest(const FString&)
{
	FSegment A = Quarter();
	A.Roll0Deg = 20.0f;
	const FSegmentEnd R = ReverseStart(A);
	TestTrue(TEXT("reverse tangent is -T0"), NearV(R.Tangent, -A.T0));
	TestTrue(TEXT("reverse roll is negated"), FMath::IsNearlyEqual(R.RollDeg, -20.0f, 0.01f));
	TestTrue(TEXT("reverse starts at P0"), NearV(R.Location, A.P0));

	// Extend backwards; a one-sided face must stay on the same side (mirror flips with the direction).
	const FSegment B = ChainSegment(R, R.Location + FVector(-1500, 800, 0), 0.0f);
	const TArray<FRampFrame> PA = MakeSegmentPath(A);
	const TArray<FRampFrame> PB = MakeSegmentPath(B);
	TestTrue(TEXT("same Up at the join"), NearV(PA[0].Up, PB[0].Up));
	TestTrue(TEXT("Right flips at the join"), NearV(PA[0].Right, -PB[0].Right));
	const bool bMirroredA = false;
	const bool bMirroredB = !bMirroredA;
	const FVector FaceA = bMirroredA ? -PA[0].Right : PA[0].Right;
	const FVector FaceB = bMirroredB ? -PB[0].Right : PB[0].Right;
	TestTrue(TEXT("one-sided face stays on the same side"), NearV(FaceA, FaceB));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfPlaceRampMeshTest, "SurfRamps.Placement.RampMesh", PlacementTestFlags)
bool FSurfPlaceRampMeshTest::RunTest(const FString&)
{
	const FSegment S = Quarter();
	const TArray<FRampFrame> Path = MakeSegmentPath(S);
	FRampShape Two;
	Two.Height = 400.0f;
	TestEqual(TEXT("two-sided = prism sweep"), MakeRampMesh(Two, S).Triangles.Num(),
		Sweep(MakePrismProfile(55.0f, 400.0f), Path).Triangles.Num());
	FRampShape One = Two;
	One.bOneSided = true;
	One.bMirrored = true;
	const FMeshData M1 = MakeRampMesh(One, S);
	const FMeshData H1 = Sweep(MakeHalfPrismProfile(55.0f, 400.0f, true), Path);
	TestEqual(TEXT("one-sided = mirrored half-prism sweep (tris)"), M1.Triangles.Num(), H1.Triangles.Num());
	TestTrue(TEXT("one-sided = mirrored half-prism sweep (verts)"), M1.Vertices.Num() > 0 && NearV(M1.Vertices[0], H1.Vertices[0]) && NearV(M1.Vertices.Last(), H1.Vertices.Last()));
	return true;
}

// Build cost and dismantle refund share one formula: 1 Concrete per 4 m (min 1) x 1/2/4 for S/M/L.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfPlaceCostTest, "SurfRamps.Placement.CostUnits", PlacementTestFlags)
bool FSurfPlaceCostTest::RunTest(const FString&)
{
	TestEqual(TEXT("short small ramp costs at least 1"), CostUnits(150.0f, 200.0f), 1);
	TestEqual(TEXT("20 m small = 5"), CostUnits(2000.0f, 200.0f), 5);
	TestEqual(TEXT("20 m medium = 10"), CostUnits(2000.0f, 400.0f), 10);
	TestEqual(TEXT("60 m large = 60"), CostUnits(6000.0f, 800.0f), 60);
	return true;
}

// Snapping to ramp ends uses how close an end is to the aim line (like pipe/belt connections).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfPlaceRayDistTest, "SurfRamps.Placement.RayPointDistance", PlacementTestFlags)
bool FSurfPlaceRayDistTest::RunTest(const FString&)
{
	const FVector Start(0, 0, 0), Dir(1, 0, 0);
	TestTrue(TEXT("point beside the ray: perpendicular distance"),
		FMath::IsNearlyEqual(RayPointDistance(FVector(1000, 300, 0), Start, Dir, 6000.0f), 300.0f, 0.01f));
	TestTrue(TEXT("point on the ray: zero"),
		FMath::IsNearlyEqual(RayPointDistance(FVector(500, 0, 0), Start, Dir, 6000.0f), 0.0f, 0.01f));
	TestTrue(TEXT("point behind the viewer: never snaps"), RayPointDistance(FVector(-500, 10, 0), Start, Dir, 6000.0f) > 1.0e6f);
	TestTrue(TEXT("point beyond reach: never snaps"), RayPointDistance(FVector(7000, 10, 0), Start, Dir, 6000.0f) > 1.0e6f);
	return true;
}

// Upward/downward curves: a single segment may not curve past vertical (its steepest point must be an
// end), and a steep end is snapped into the start's vertical plane so the climb doesn't twist.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfPlaceVerticalRulesTest, "SurfRamps.Placement.VerticalRules", PlacementTestFlags)
bool FSurfPlaceVerticalRulesTest::RunTest(const FString&)
{
	// Snap: a steep end with sideways drift moves into the vertical plane of the start direction.
	const FVector Snapped = ConstrainSteepEnd(FVector::ZeroVector, FVector(1, 0, 0), FVector(1000, 300, 1000));
	TestTrue(TEXT("steep end: drift removed"), FMath::Abs(Snapped.Y) < 0.01f);
	TestTrue(TEXT("steep end: keeps its height"), FMath::IsNearlyEqual(Snapped.Z, 1000.0, 0.01));
	// Steep ends land EXACTLY vertical (so quarter circles always chain into a loop), up or down.
	const FVector Up1 = ConstrainSteepEnd(FVector::ZeroVector, FVector(1, 0, 0), FVector(1000, 300, 1150));
	TestTrue(TEXT("steep up: ends exactly vertical"), ArcEndTangent(FVector::ZeroVector, FVector(1, 0, 0), Up1).Z > 0.9999);
	TestTrue(TEXT("steep up: in the start's vertical plane"), FMath::Abs(Up1.Y) < 0.01f);
	const FVector Dn1 = ConstrainSteepEnd(FVector::ZeroVector, FVector(1, 0, 0), FVector(900, -200, -1100));
	TestTrue(TEXT("steep down: ends exactly straight down"), ArcEndTangent(FVector::ZeroVector, FVector(1, 0, 0), Dn1).Z < -0.9999);
	const FVector Pitched = ConstrainSteepEnd(FVector::ZeroVector, FVector(0.8, 0, 0.6), FVector(600, 100, 1500));
	TestTrue(TEXT("pitched start: ends exactly vertical"), ArcEndTangent(FVector::ZeroVector, FVector(0.8, 0, 0.6), Pitched).Z > 0.9999);
	// Aiming past the vertical limit clamps the segment where it reaches vertical (same arc), so the
	// preview never shows more than can be built.
	const FVector Over = ConstrainSteepEnd(FVector::ZeroVector, FVector(1, 0, 0), FVector(0, 0, 2000));
	TestTrue(TEXT("over the top: clamped to the quarter circle"), Over.Equals(FVector(1000, 0, 1000), 1.0));
	const FVector Under = ConstrainSteepEnd(FVector::ZeroVector, FVector(1, 0, 0), FVector(0, 0, -2000));
	TestTrue(TEXT("past straight-down: clamped to the quarter circle"), Under.Equals(FVector(1000, 0, -1000), 1.0));
	{
		FSegment Clamped;
		Clamped.T0 = FVector(1, 0, 0);
		Clamped.P1 = Over;
		Clamped.T1 = ArcEndTangent(Clamped.P0, Clamped.T0, Clamped.P1);
		TestTrue(TEXT("clamped segment is valid"), ValidateSegment(Clamped) == ESegmentError::None);
	}
	// A shallow end is left alone.
	const FVector Shallow(3000, 800, 300);
	TestTrue(TEXT("shallow end untouched"), ConstrainSteepEnd(FVector::ZeroVector, FVector(1, 0, 0), Shallow).Equals(Shallow, 0.01));
	// Starting vertical: nothing to snap to (any heading is a vertical plane already).
	const FVector FromVertical(-1000, 300, 1000);
	TestTrue(TEXT("vertical start untouched"), ConstrainSteepEnd(FVector::ZeroVector, FVector(0, 0, 1), FromVertical).Equals(FromVertical, 0.01));
	// A loop's vertical end (with its frame): stays in the loop plane and stops at horizontal.
	{
		const FVector Up(0, 0, 1), Down(0, 0, -1), LoopUp(-1, 0, 0); // loop plane = XZ
		auto EndZ = [](const FVector& T0, const FVector& P1) { return ArcEndTangent(FVector::ZeroVector, T0, P1).Z; };
		const FVector Ground = ConstrainSteepEnd(FVector::ZeroVector, Up, FVector(1000, 300, -2000), LoopUp);
		TestTrue(TEXT("vertical start, aim below: top of the loop at the aim's reach"), Ground.Equals(FVector(1000, 0, 1000), 1.0));
		TestTrue(TEXT("vertical start, aim below: ends level"), FMath::Abs(EndZ(Up, Ground)) < 1e-3);
		const FVector Beyond = ConstrainSteepEnd(FVector::ZeroVector, Up, FVector(3000, 0, 1000), LoopUp);
		TestTrue(TEXT("vertical start past horizontal: cut level"), FMath::Abs(EndZ(Up, Beyond)) < 1e-3 && Beyond.Z > 0.0);
		const FVector Mid = ConstrainSteepEnd(FVector::ZeroVector, Up, FVector(500, 400, 1500), LoopUp);
		TestTrue(TEXT("vertical start, part turn: drift dropped only"), Mid.Equals(FVector(500, 0, 1500), 0.01));
		const FVector Back = ConstrainSteepEnd(FVector::ZeroVector, Up, FVector(-1000, 0, -500), LoopUp);
		TestTrue(TEXT("vertical start, aim the other side: same plane, level"), FMath::Abs(Back.Y) < 0.01 && Back.X < 0.0 && FMath::Abs(EndZ(Up, Back)) < 1e-3);
		const FVector Bottom = ConstrainSteepEnd(FVector::ZeroVector, Down, FVector(2000, 0, -100), LoopUp);
		TestTrue(TEXT("vertical-down start: cut level at the bottom"), FMath::Abs(EndZ(Down, Bottom)) < 1e-3 && Bottom.Z < 0.0);
		const FVector Dive = ConstrainSteepEnd(FVector::ZeroVector, Down, FVector(1000, 0, -3000), LoopUp);
		TestTrue(TEXT("vertical-down start, part turn: untouched"), Dive.Equals(FVector(1000, 0, -3000), 0.01));
		FSegment Q;
		Q.T0 = Up;
		Q.P1 = Ground;
		Q.T1 = ArcEndTangent(Q.P0, Q.T0, Q.P1);
		Q.StartUp = LoopUp;
		TestTrue(TEXT("top-of-loop quarter is valid"), ValidateSegment(Q) == ESegmentError::None);
		// Joining a quarter's vertical end back to its own start (as a snap would) wraps around: refused.
		FSegment Wrap;
		Wrap.P0 = FVector(1000, 0, 1000);
		Wrap.T0 = Up;
		Wrap.P1 = FVector::ZeroVector;
		Wrap.T1 = FVector(-1, 0, 0);
		Wrap.StartUp = LoopUp;
		TestTrue(TEXT("steep wrap-around (snap to own other end) is refused"), ValidateSegment(Wrap) != ESegmentError::None);
		// A steep segment that turns more than a quarter, even without passing vertical, is refused.
		FSegment PastQuarter;
		PastQuarter.T0 = Up;
		PastQuarter.P1 = FVector(1500, 0, 300);
		PastQuarter.T1 = FVector(0.5, 0, -0.866);
		PastQuarter.StartUp = LoopUp;
		TestTrue(TEXT("steep segment turning past a quarter is refused"), ValidateSegment(PastQuarter) == ESegmentError::PastVertical);
	}

	auto Seg = [](const FVector& T0, const FVector& P1)
	{
		FSegment S;
		S.T0 = T0;
		S.P1 = P1;
		S.T1 = ArcEndTangent(S.P0, S.T0, S.P1);
		S.StartUp = FVector(0, 0, 1);
		return S;
	};
	TestTrue(TEXT("quarter circle up to vertical is fine"), ValidateSegment(Seg(FVector(1, 0, 0), FVector(1000, 0, 1000))) == ESegmentError::None);
	TestTrue(TEXT("over the top in one segment is refused"), ValidateSegment(Seg(FVector(1, 0, 0), FVector(0, 0, 2000))) == ESegmentError::PastVertical);
	TestTrue(TEXT("down past straight-down in one segment is refused"), ValidateSegment(Seg(FVector(1, 0, 0), FVector(0, 0, -2000))) == ESegmentError::PastVertical);
	TestTrue(TEXT("from vertical, over the top (chained quarter) is fine"), ValidateSegment(Seg(FVector(0, 0, 1), FVector(-1000, 0, 1000))) == ESegmentError::None);
	return true;
}
