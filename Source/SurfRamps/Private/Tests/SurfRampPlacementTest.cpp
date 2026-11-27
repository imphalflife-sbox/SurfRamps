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

	FSegment Half;
	Half.T0 = FVector(1, 0, 0);
	Half.P1 = FVector(0, 0, 2000);
	Half.T1 = ArcEndTangent(Half.P0, Half.T0, Half.P1); // exactly -T0
	TestTrue(TEXT("exact 180 deg bend is allowed"), ValidateSegment(Half) == ESegmentError::None);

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
