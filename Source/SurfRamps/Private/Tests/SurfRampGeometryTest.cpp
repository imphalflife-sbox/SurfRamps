#include "Misc/AutomationTest.h"
#include "SurfRampGeometry.h"

using namespace SurfRampGeometry;

namespace
{
	constexpr EAutomationTestFlags SurfTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	bool Near(const FVector& A, const FVector& B, float Tol = 0.01f) { return (A - B).GetAbsMax() <= Tol; }

	bool IsFiniteVec(const FVector& V) { return FMath::IsFinite(V.X) && FMath::IsFinite(V.Y) && FMath::IsFinite(V.Z); }

	double SignedArea(const FProfile& P)
	{
		double A = 0.0;
		for (int32 i = 0; i < P.Points.Num(); ++i)
		{
			const FVector2D& U = P.Points[i];
			const FVector2D& V = P.Points[(i + 1) % P.Points.Num()];
			A += U.X * V.Y - V.X * U.Y;
		}
		return 0.5 * A;
	}

	bool ContainsPoint(const FProfile& P, const FVector2D& Q)
	{
		for (const FVector2D& X : P.Points) { if ((X - Q).GetAbsMax() <= 0.01) { return true; } }
		return false;
	}

	// The quarter circle used by several tests: flat (+X) start bending up to vertical, radius 1000.
	FSegment QuarterCircle()
	{
		FSegment S;
		S.P0 = FVector::ZeroVector;
		S.T0 = FVector(1, 0, 0);
		S.P1 = FVector(1000, 0, 1000);
		S.T1 = ArcEndTangent(S.P0, S.T0, S.P1);
		S.StartUp = FVector(0, 0, 1);
		return S;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomHalfPrismTest, "SurfRamps.Geometry.HalfPrism", SurfTestFlags)
bool FSurfGeomHalfPrismTest::RunTest(const FString&)
{
	const float W = 400.0f / FMath::Tan(FMath::DegreesToRadians(55.0f));
	const FProfile P = MakeHalfPrismProfile(55.0f, 400.0f, false);
	TestEqual(TEXT("half prism has 3 points"), P.Points.Num(), 3);
	TestTrue(TEXT("back-bottom corner (0,0)"), ContainsPoint(P, FVector2D(0, 0)));
	TestTrue(TEXT("face foot (W,0)"), ContainsPoint(P, FVector2D(W, 0)));
	TestTrue(TEXT("top of back (0,H)"), ContainsPoint(P, FVector2D(0, 400)));
	TestTrue(TEXT("half prism is CCW"), SignedArea(P) > 0.0);

	const FProfile M = MakeHalfPrismProfile(55.0f, 400.0f, true);
	TestTrue(TEXT("mirrored face foot (-W,0)"), ContainsPoint(M, FVector2D(-W, 0)));
	TestTrue(TEXT("mirrored keeps (0,H)"), ContainsPoint(M, FVector2D(0, 400)));
	TestTrue(TEXT("mirrored is still CCW"), SignedArea(M) > 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomArcTangentTest, "SurfRamps.Geometry.ArcTangent", SurfTestFlags)
bool FSurfGeomArcTangentTest::RunTest(const FString&)
{
	const FVector T0(1, 0, 0);
	TestTrue(TEXT("up-and-ahead ends vertical (quarter circle)"),
		Near(ArcEndTangent(FVector::ZeroVector, T0, FVector(1000, 0, 1000)), FVector(0, 0, 1)));
	TestTrue(TEXT("straight above is a half circle ending backwards"),
		Near(ArcEndTangent(FVector::ZeroVector, T0, FVector(0, 0, 1000)), FVector(-1, 0, 0)));
	TestTrue(TEXT("straight ahead stays straight"),
		Near(ArcEndTangent(FVector::ZeroVector, T0, FVector(1000, 0, 0)), FVector(1, 0, 0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomSegmentPathTest, "SurfRamps.Geometry.SegmentPath", SurfTestFlags)
bool FSurfGeomSegmentPathTest::RunTest(const FString&)
{
	const TArray<FRampFrame> Path = MakeSegmentPath(QuarterCircle());
	TestTrue(TEXT("has samples"), Path.Num() >= 9);
	bool bOrtho = true, bHanded = true, bOnCircle = true;
	for (const FRampFrame& F : Path)
	{
		bOrtho &= FMath::Abs(F.Forward | F.Right) < 1e-3f && FMath::Abs(F.Forward | F.Up) < 1e-3f && FMath::Abs(F.Right | F.Up) < 1e-3f;
		bOrtho &= FMath::IsNearlyEqual(F.Forward.Size(), 1.0, 1e-3) && FMath::IsNearlyEqual(F.Right.Size(), 1.0, 1e-3) && FMath::IsNearlyEqual(F.Up.Size(), 1.0, 1e-3);
		bHanded &= Near(F.Up, FVector::CrossProduct(F.Forward, F.Right), 1e-3f);
		bOnCircle &= FMath::Abs((F.Location - FVector(0, 0, 1000)).Size() - 1000.0) <= 20.0;
	}
	TestTrue(TEXT("frames orthonormal"), bOrtho);
	TestTrue(TEXT("Up = Forward x Right"), bHanded);
	TestTrue(TEXT("samples within 2% of the circle"), bOnCircle);
	TestTrue(TEXT("first Forward +X"), Near(Path[0].Forward, FVector(1, 0, 0)));
	TestTrue(TEXT("last Forward +Z"), Near(Path.Last().Forward, FVector(0, 0, 1)));
	TestTrue(TEXT("last Up -X (no twist)"), Near(Path.Last().Up, FVector(-1, 0, 0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomNoFlipTest, "SurfRamps.Geometry.NoFlipThroughVertical", SurfTestFlags)
bool FSurfGeomNoFlipTest::RunTest(const FString&)
{
	FSegment S;
	S.T0 = FVector(1, 0, 0);
	S.P1 = FVector(0, 0, 2000);
	S.T1 = ArcEndTangent(S.P0, S.T0, S.P1);
	S.StartUp = FVector(0, 0, 1);
	const TArray<FRampFrame> Path = MakeSegmentPath(S);
	bool bSmooth = true;
	for (int32 i = 1; i < Path.Num(); ++i) { bSmooth &= (Path[i - 1].Up | Path[i].Up) > 0.9f; }
	TestTrue(TEXT("no sudden Up flip between samples"), bSmooth);
	TestTrue(TEXT("ends facing back (-X)"), Near(Path.Last().Forward, FVector(-1, 0, 0)));
	TestTrue(TEXT("ends upside-down Up (-Z)"), Near(Path.Last().Up, FVector(0, 0, -1)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomRollTest, "SurfRamps.Geometry.Roll", SurfTestFlags)
bool FSurfGeomRollTest::RunTest(const FString&)
{
	FSegment S;
	S.T0 = FVector(1, 0, 0);
	S.P1 = FVector(1000, 0, 0);
	S.T1 = FVector(1, 0, 0);
	S.StartUp = FVector(0, 0, 1);
	S.Roll0Deg = 0.0f;
	S.Roll1Deg = 90.0f;
	const TArray<FRampFrame> Path = MakeSegmentPath(S);
	TestTrue(TEXT("odd sample count so there is an exact midpoint"), Path.Num() % 2 == 1);
	const FRampFrame& Mid = Path[(Path.Num() - 1) / 2];
	// Banking +45 about +X (ApplyBank convention): Up' = Up*cos - Right*sin, Right = +Y.
	TestTrue(TEXT("midpoint Up rolled 45 deg"), Near(Mid.Up, FVector(0, -UE_INV_SQRT_2, UE_INV_SQRT_2), 1e-3f));
	TestTrue(TEXT("start not rolled"), Near(Path[0].Up, FVector(0, 0, 1), 1e-3f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomChainTest, "SurfRamps.Geometry.ChainContinuity", SurfTestFlags)
bool FSurfGeomChainTest::RunTest(const FString&)
{
	// Non-zero rolls: a join must not apply A's end roll twice (GetSegmentEnd returns the UN-rolled Up).
	FSegment A = QuarterCircle();
	A.Roll1Deg = 30.0f;
	const TArray<FRampFrame> PA = MakeSegmentPath(A);
	const FSegmentEnd EndA = GetSegmentEnd(A);
	const FSegment B = ChainSegment(EndA, EndA.Location + FVector(0, 1500, 800), -20.0f);
	const TArray<FRampFrame> PB = MakeSegmentPath(B);
	const FRampFrame& L = PA.Last();
	const FRampFrame& F = PB[0];
	TestTrue(TEXT("join Location"), Near(L.Location, F.Location));
	TestTrue(TEXT("join Forward"), Near(L.Forward, F.Forward));
	TestTrue(TEXT("join Right"), Near(L.Right, F.Right));
	TestTrue(TEXT("join Up"), Near(L.Up, F.Up));
	TestTrue(TEXT("B is tangent-continuous"), Near(B.T0, A.T1));
	// Cross-sections at the join are identical.
	const FProfile Prism = MakePrismProfile(55.0f, 400.0f);
	bool bSame = true;
	for (const FVector2D& P : Prism.Points)
	{
		bSame &= Near(L.Location + L.Right * P.X + L.Up * P.Y, F.Location + F.Right * P.X + F.Up * P.Y);
	}
	TestTrue(TEXT("join cross-sections identical"), bSame);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomFreshStartContinuityTest, "SurfRamps.Geometry.FreshStartNoFlip", SurfTestFlags)
bool FSurfGeomFreshStartContinuityTest::RunTest(const FString&)
{
	// A fresh ramp drawn steeply up (or down) along +X, with the player facing +X: the start Up must
	// not turn 180 degrees as the pitch crosses the near-vertical fallback threshold.
	for (const float Sign : { 1.0f, -1.0f })
	{
		FVector Prev = FVector::ZeroVector;
		for (float Pitch = 60.0f; Pitch <= 89.5f; Pitch += 0.5f)
		{
			const float P = FMath::DegreesToRadians(Pitch);
			const FVector T(FMath::Cos(P), 0.0f, Sign * FMath::Sin(P));
			const FVector Up = MakeFreshStartUp(T, FVector(1, 0, 0));
			if (!Prev.IsZero())
			{
				TestTrue(*FString::Printf(TEXT("no Up flip at pitch %.1f (sign %.0f)"), Pitch, Sign), (Prev | Up) > 0.9f);
			}
			Prev = Up;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomStartFramesTest, "SurfRamps.Geometry.StartFrames", SurfTestFlags)
bool FSurfGeomStartFramesTest::RunTest(const FString&)
{
	TestTrue(TEXT("fresh flat start: Up is world up"),
		Near(MakeFreshStartUp(FVector(1, 0, 0), FVector(0, 1, 0)), FVector(0, 0, 1)));
	const FVector VUp = MakeFreshStartUp(FVector(0, 0, 1), FVector(1, 0, 0));
	TestTrue(TEXT("fresh vertical start: finite"), IsFiniteVec(VUp));
	TestTrue(TEXT("fresh vertical start: unit"), FMath::IsNearlyEqual(VUp.Size(), 1.0, 1e-3));
	TestTrue(TEXT("fresh vertical start: perpendicular"), FMath::Abs(VUp.Z) < 1e-3f);

	const FVector Walls[] = { FVector(0, -1, 0), FVector(0, -0.97, 0.25).GetSafeNormal(), FVector(0, -0.97, -0.25).GetSafeNormal() };
	for (const FVector& N : Walls)
	{
		for (const FVector& T0 : { FVector(1, 0, 0), FVector(-1, 0, 0) })
		{
			const FWallStart W = MakeWallStart(N, T0);
			const FVector Right = FVector::CrossProduct(W.StartUp, T0);
			const FVector FaceDir = W.bMirrored ? -Right : Right;
			TestTrue(*FString::Printf(TEXT("wall N=%s T0=%s: Up.Z >= 0"), *N.ToString(), *T0.ToString()), W.StartUp.Z >= -1e-3f);
			TestTrue(*FString::Printf(TEXT("wall N=%s T0=%s: face slopes away from wall"), *N.ToString(), *T0.ToString()), (FaceDir | N) > 0.5f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomDegenerateTest, "SurfRamps.Geometry.Degenerate", SurfTestFlags)
bool FSurfGeomDegenerateTest::RunTest(const FString&)
{
	FSegment S;
	S.T0 = FVector(1, 0, 0);
	S.T1 = FVector(1, 0, 0);
	S.StartUp = FVector(0, 0, 1);
	S.P1 = S.P0; // zero length
	const TArray<FRampFrame> Path = MakeSegmentPath(S);
	bool bFinite = true;
	for (const FRampFrame& F : Path) { bFinite &= IsFiniteVec(F.Location) && IsFiniteVec(F.Forward) && IsFiniteVec(F.Right) && IsFiniteVec(F.Up); }
	TestTrue(TEXT("zero-length segment frames are finite"), bFinite);
	const FMeshData M = Sweep(MakePrismProfile(55.0f, 400.0f), Path);
	bool bMeshFinite = true;
	for (const FVector& V : M.Vertices) { bMeshFinite &= IsFiniteVec(V); }
	TestTrue(TEXT("zero-length sweep has no NaN"), bMeshFinite);
	TestTrue(TEXT("ArcEndTangent of zero chord returns T0"), Near(ArcEndTangent(FVector::ZeroVector, S.T0, FVector::ZeroVector), S.T0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomSweepCapsTest, "SurfRamps.Geometry.SweepCaps", SurfTestFlags)
bool FSurfGeomSweepCapsTest::RunTest(const FString&)
{
	const FProfile P = MakePrismProfile(55.0f, 400.0f);
	const TArray<FRampFrame> Path = MakeStraightPath(2000.0f, 0.0f, 0.0f);
	const int32 With = Sweep(P, Path).Triangles.Num() / 3;
	const int32 Without = Sweep(P, Path, false, false).Triangles.Num() / 3;
	TestEqual(TEXT("caps add 2*(NP-2) triangles"), With - Without, 2 * (P.Points.Num() - 2));
	return true;
}

// Texture tiling lines up across faces and chained segments: every strip spans a whole number of
// tiles along the path and across its width, so seams always fall on tile boundaries.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomWholeTileUVTest, "SurfRamps.Geometry.WholeTileUVs", SurfTestFlags)
bool FSurfGeomWholeTileUVTest::RunTest(const FString&)
{
	const FProfile P = MakePrismProfile(55.0f, 400.0f);
	const TArray<FRampFrame> Path = MakeStraightPath(1000.0f, 0.0f, 0.0f); // 2.5 tiles -> 3
	const FMeshData M = Sweep(P, Path, false, false);
	TestEqual(TEXT("uv per vertex"), M.UVs.Num(), M.Vertices.Num());
	bool bWhole = true, bStartsAtZero = true;
	for (int32 i = 0; i < M.UVs.Num(); ++i)
	{
		const FVector2D& UV = M.UVs[i];
		bWhole &= FMath::IsNearlyEqual(UV.X, FMath::RoundToDouble(UV.X), 1e-3) || UV.X < 1e-3;
		bWhole &= FMath::IsNearlyEqual(UV.Y, FMath::RoundToDouble(UV.Y), 1e-3);
		bStartsAtZero &= UV.X >= -1e-3;
	}
	TestTrue(TEXT("strip ends land on whole tiles (U at path ends, V at edge ends)"), bWhole);
	TestTrue(TEXT("U starts at zero"), bStartsAtZero);
	double MaxU = 0.0;
	for (const FVector2D& UV : M.UVs) { MaxU = FMath::Max(MaxU, UV.X); }
	TestTrue(TEXT("1000 cm path = 3 tiles"), FMath::IsNearlyEqual(MaxU, 3.0, 1e-3));
	return true;
}

// Tangents for normal-mapped materials: one per vertex, perpendicular to the normal.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomTangentsTest, "SurfRamps.Geometry.Tangents", SurfTestFlags)
bool FSurfGeomTangentsTest::RunTest(const FString&)
{
	FSegment S;
	S.T0 = FVector(1, 0, 0);
	S.P1 = FVector(1000, 0, 1000);
	S.T1 = ArcEndTangent(S.P0, S.T0, S.P1);
	S.StartUp = FVector(0, 0, 1);
	const FMeshData M = Sweep(MakePrismProfile(55.0f, 400.0f), MakeSegmentPath(S));
	TestEqual(TEXT("tangent per vertex"), M.Tangents.Num(), M.Vertices.Num());
	bool bPerp = M.Tangents.Num() == M.Normals.Num();
	for (int32 i = 0; bPerp && i < M.Tangents.Num(); ++i)
	{
		bPerp &= FMath::Abs(FVector::DotProduct(M.Tangents[i], M.Normals[i])) < 1e-3 && FMath::IsNearlyEqual(M.Tangents[i].Size(), 1.0, 1e-3);
	}
	TestTrue(TEXT("unit tangents perpendicular to normals"), bPerp);
	return true;
}

// Trim mapping (FG concrete ramp texture): edges of a face sample the border, the middle ping-pongs
// over the plain area (mirrored), never re-entering the border.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomTrimCoordTest, "SurfRamps.Geometry.TrimCoord", SurfTestFlags)
bool FSurfGeomTrimCoordTest::RunTest(const FString&)
{
	FTrimAxis A;
	A.EdgeUV = 0.20f; A.InnerUV = 0.18f; A.CenterUV = 0.0f; A.BorderCm = 40.0f; A.HalfPeriodCm = 300.0f;
	const float W = 1000.0f;
	TestTrue(TEXT("edge maps to EdgeUV"), FMath::IsNearlyEqual(TrimCoord(A, 0.0f, W), 0.20f, 1e-4f));
	TestTrue(TEXT("far edge maps to EdgeUV too (symmetric)"), FMath::IsNearlyEqual(TrimCoord(A, W, W), 0.20f, 1e-4f));
	TestTrue(TEXT("inside the border band maps to InnerUV"), FMath::IsNearlyEqual(TrimCoord(A, 40.0f, W), 0.18f, 1e-4f));
	TestTrue(TEXT("one half-period in reaches CenterUV"), FMath::IsNearlyEqual(TrimCoord(A, 340.0f, W), 0.0f, 1e-4f));
	TestTrue(TEXT("then ping-pongs back toward InnerUV"), FMath::IsNearlyEqual(TrimCoord(A, 490.0f, W), 0.09f, 1e-4f));
	bool bInterior = true;
	for (float D = 40.0f; D <= W - 40.0f; D += 7.0f)
	{
		const float C = TrimCoord(A, D, W);
		bInterior &= C >= -1e-4f && C <= 0.18f + 1e-4f;
	}
	TestTrue(TEXT("interior never re-enters the border"), bInterior);
	// A face narrower than two borders: no NaN, stays within [Inner, Edge] near both edges.
	const float Narrow = TrimCoord(A, 10.0f, 50.0f);
	TestTrue(TEXT("narrow face is finite and in range"), FMath::IsFinite(Narrow) && Narrow <= 0.20f + 1e-4f && Narrow >= 0.0f);

	// Breakpoints: every kink of the mapping is a vertex position (so UVs interpolate exactly).
	const TArray<float> B = TrimBreakpoints(A, W);
	TestTrue(TEXT("breakpoints start at 0 and end at W"), B.Num() >= 2 && FMath::IsNearlyZero(B[0]) && FMath::IsNearlyEqual(B.Last(), W));
	TestTrue(TEXT("breakpoints include both border bands"), B.Contains(40.0f) && B.Contains(960.0f));
	TestTrue(TEXT("breakpoints include the first turnaround and the middle"), B.Contains(340.0f) && B.Contains(500.0f));
	bool bSorted = true;
	for (int32 i = 1; i < B.Num(); ++i) { bSorted &= B[i] > B[i - 1]; }
	TestTrue(TEXT("breakpoints strictly increasing"), bSorted);
	return true;
}

// The visible (trimmed) mesh lies exactly on the collision surface and covers it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomTrimSweepTest, "SurfRamps.Geometry.TrimSweep", SurfTestFlags)
bool FSurfGeomTrimSweepTest::RunTest(const FString&)
{
	const FProfile P = MakePrismProfile(55.0f, 800.0f);
	const TArray<FRampFrame> Path = MakeStraightPath(3000.0f, 0.0f, 0.0f);
	const FMeshData M = SweepTrimmed(P, Path, FTrimLayout(), true, true);
	TestTrue(TEXT("has triangles"), M.Triangles.Num() > 0);
	TestEqual(TEXT("uv/normal/tangent per vertex"), M.UVs.Num() + M.Normals.Num() + M.Tangents.Num(), 3 * M.Vertices.Num());
	// Every vertex lies on a face plane of the prism (distance to the nearest face plane ~0).
	const FRampFrame& F = Path[0];
	bool bOnSurface = true;
	for (const FVector& V : M.Vertices)
	{
		const FVector L = V - F.Location;
		const FVector2D Q(FVector::DotProduct(L, F.Right), FVector::DotProduct(L, F.Up));
		bool bOnAny = false;
		for (int32 e = 0; e < P.Points.Num(); ++e)
		{
			const FVector2D A = P.Points[e], B = P.Points[(e + 1) % P.Points.Num()];
			const FVector2D D = (B - A).GetSafeNormal();
			const FVector2D Nn(D.Y, -D.X);
			bOnAny |= FMath::Abs(FVector2D::DotProduct(Q - A, Nn)) < 0.5;
		}
		const float Along = FVector::DotProduct(L, F.Forward);
		bOnAny |= FMath::Abs(Along) < 0.5f || FMath::Abs(Along - 3000.0f) < 0.5f; // caps
		bOnSurface &= bOnAny;
	}
	TestTrue(TEXT("all vertices on the ramp surface"), bOnSurface);
	return true;
}

// Placement rule: a ramp never rolls about its direction of travel. Right stays horizontal, so the
// ridge points up (faces keep their true slope) -- even on a path that climbs and turns at once.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomUprightTest, "SurfRamps.Geometry.UprightFrames", SurfTestFlags)
bool FSurfGeomUprightTest::RunTest(const FString&)
{
	FSegment S;
	S.T0 = FVector(1, 0, 0);
	S.P1 = FVector(2000, 2000, 1500); // climbing turn: rotation-minimizing frames would roll here
	S.T1 = ArcEndTangent(S.P0, S.T0, S.P1);
	S.StartUp = FVector(0, 0, 1);
	const TArray<FRampFrame> Path = MakeSegmentPath(S);
	bool bRightFlat = true, bUp = true;
	for (const FRampFrame& F : Path)
	{
		bRightFlat &= FMath::Abs(F.Right.Z) < 1e-3f;
		if (FMath::Abs(F.Forward.Z) < 0.99f) { bUp &= F.Up.Z > 0.0f; }
	}
	TestTrue(TEXT("Right stays horizontal (no roll)"), bRightFlat);
	TestTrue(TEXT("ridge points up while not vertical"), bUp);

	// Over the top (past vertical): stays rolled-free and comes out upside down, continuously.
	FSegment Over;
	Over.T0 = FVector(1, 0, 0);
	Over.P1 = FVector(0, 300, 2000); // half-circle up and back, with a sideways drift
	Over.T1 = ArcEndTangent(Over.P0, Over.T0, Over.P1);
	Over.StartUp = FVector(0, 0, 1);
	const TArray<FRampFrame> P2 = MakeSegmentPath(Over);
	bool bFlat2 = true, bSmooth = true;
	for (int32 i = 0; i < P2.Num(); ++i)
	{
		bFlat2 &= FMath::Abs(P2[i].Right.Z) < 1e-3f;
		if (i > 0) { bSmooth &= (P2[i - 1].Right | P2[i].Right) > 0.5f; }
	}
	TestTrue(TEXT("over the top: Right stays horizontal"), bFlat2);
	TestTrue(TEXT("over the top: no sudden flip"), bSmooth);
	// A loop drawn exactly through vertical comes out upside down (a drifting one turns around instead).
	FSegment Loop;
	Loop.T0 = FVector(1, 0, 0);
	Loop.P1 = FVector(0, 0, 2000);
	Loop.T1 = ArcEndTangent(Loop.P0, Loop.T0, Loop.P1);
	Loop.StartUp = FVector(0, 0, 1);
	TestTrue(TEXT("true vertical loop: ends upside down"), MakeSegmentPath(Loop).Last().Up.Z < 0.0f);
	return true;
}

// Each material set's layout keeps every face inside its texture's surface block (+ its border band):
// FICSIT / grip metal sheets have striped side panels right next to it, so a stray UV shows as stripes.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomSheetLayoutsTest, "SurfRamps.Geometry.SheetLayouts", SurfTestFlags)
bool FSurfGeomSheetLayoutsTest::RunTest(const FString&)
{
	struct FCase { const TCHAR* Name; FTrimLayout L; FVector2D Min, Max; };
	const FCase Cases[] = {
		{ TEXT("concrete"), ConcreteRampLayout(), { 0.0, 0.0 }, { 1051.0 / 2048.0, 1.0 } }, // caps use a plain patch further right
		{ TEXT("ficsit"),   FicsitRampLayout(),   { 0.0, 0.0 }, { 237.0 / 512.0, 397.0 / 1024.0 } },
		{ TEXT("grip"),     GripMetalRampLayout(), { 0.0, 0.0 }, { 596.0 / 1024.0, 771.0 / 2048.0 } },
	};
	for (const FCase& C : Cases)
	{
		bool bInside = true;
		for (const float W : { 50.0f, 283.0f, 800.0f, 1700.0f, 6000.0f })
		{
			for (float D = 0.0f; D <= W; D += W / 97.0f)
			{
				const float U = TrimCoord(C.L.Across, D, W), V = TrimCoord(C.L.Along, D, W);
				bInside &= U >= C.Min.X && U <= C.Max.X && V >= C.Min.Y && V <= C.Max.Y;
			}
		}
		bInside &= C.L.CapUVMin.X >= C.Min.X && C.L.CapUVMax.X <= C.Max.X && C.L.CapUVMin.Y >= C.Min.Y && C.L.CapUVMax.Y <= C.Max.Y;
		TestTrue(FString::Printf(TEXT("%s: faces and caps stay in the surface block"), C.Name), bInside);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomSurfFacesTest, "SurfRamps.Geometry.SurfFaces", SurfTestFlags)
bool FSurfGeomSurfFacesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("prism: both faces"), SurfFaceEdges(MakePrismProfile(55.0f, 400.0f)).Num(), 2);
	TestEqual(TEXT("half prism: the face only"), SurfFaceEdges(MakeHalfPrismProfile(55.0f, 400.0f, false)).Num(), 1);
	TestEqual(TEXT("mirrored half prism: the face only"), SurfFaceEdges(MakeHalfPrismProfile(55.0f, 400.0f, true)).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomNearestFrameTest, "SurfRamps.Geometry.NearestFrame", SurfTestFlags)
bool FSurfGeomNearestFrameTest::RunTest(const FString& Parameters)
{
	FSegment Straight;
	Straight.P1 = FVector(2000, 0, 0);
	const TArray<FRampFrame> Path = MakeSegmentPath(Straight);
	const FRampFrame F = NearestFrame(Path, FVector(500, 300, 200));
	TestTrue(TEXT("straight: forward +X"), Near(F.Forward, FVector(1, 0, 0), 0.001f));
	TestTrue(TEXT("straight: nearest location"), Near(F.Location, FVector(500, 0, 0), 1.0f));
	TestTrue(TEXT("clamped past the end"), Near(NearestFrame(Path, FVector(5000, 0, 0)).Location, FVector(2000, 0, 0), 1.0f));

	// Quarter circle from flat (+X) up to vertical: halfway round it points 45 degrees up.
	const TArray<FRampFrame> Quarter = MakeSegmentPath(QuarterCircle());
	const FVector Mid(1000.0 * FMath::Sin(UE_PI / 4), 0.0, 1000.0 * (1.0 - FMath::Cos(UE_PI / 4)));
	const FRampFrame Q = NearestFrame(Quarter, Mid + FVector(0, 0, 50)); // a little off the path
	TestTrue(TEXT("quarter: 45 degrees up halfway"), Near(Q.Forward, FVector(UE_INV_SQRT_2, 0, UE_INV_SQRT_2), 0.03f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomChevronsTest, "SurfRamps.Geometry.Chevrons", SurfTestFlags)
bool FSurfGeomChevronsTest::RunTest(const FString& Parameters)
{
	FSegment S;
	S.P1 = FVector(2000, 0, 0);
	FRampShape Prism;
	Prism.Height = 400.0f;
	for (const bool bReversed : { false, true })
	{
		const FMeshData M = MakeChevronMesh(Prism, S, bReversed);
		TestTrue(TEXT("has chevrons"), M.Triangles.Num() > 0);
		TestEqual(TEXT("whole quads"), M.Vertices.Num() % 8, 0); // 2 arms x 4 vertices per mark
		TestEqual(TEXT("parallel arrays"), M.Normals.Num(), M.Vertices.Num());
		bool bUp = true, bInside = true, bPoints = true;
		for (int32 v = 0; v < M.Vertices.Num(); ++v)
		{
			bUp &= M.Normals[v].Z > 0.3; // on the up-facing surf faces of a flat ramp
			bInside &= M.Vertices[v].X >= -1.0 && M.Vertices[v].X <= 2001.0 && M.Vertices[v].Z >= 0.0;
		}
		for (int32 q = 0; q < M.Vertices.Num(); q += 4) // tip -> apex along the push
		{
			const double Along = M.Vertices[q + 1].X - M.Vertices[q].X;
			bPoints &= bReversed ? Along < 0.0 : Along > 0.0;
		}
		TestTrue(TEXT("normals face up"), bUp);
		TestTrue(TEXT("within the segment"), bInside);
		TestTrue(TEXT("marks point along the push"), bPoints);
		// Front faces along the normal (UE winding).
		bool bWinding = true;
		for (int32 t = 0; t < M.Triangles.Num(); t += 3)
		{
			const FVector& A = M.Vertices[M.Triangles[t]];
			const FVector& B = M.Vertices[M.Triangles[t + 1]];
			const FVector& C = M.Vertices[M.Triangles[t + 2]];
			bWinding &= FVector::DotProduct(FVector::CrossProduct(C - A, B - A), M.Normals[M.Triangles[t]]) > 0.0;
		}
		TestTrue(TEXT("winding faces out"), bWinding);
	}
	FRampShape OneSided = Prism;
	OneSided.bOneSided = true;
	TestEqual(TEXT("one face: half the marks"), MakeChevronMesh(OneSided, S, false).Vertices.Num() * 2,
		MakeChevronMesh(Prism, S, false).Vertices.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomLineAimTest, "SurfRamps.Geometry.LineAimParam", SurfTestFlags)
bool FSurfGeomLineAimTest::RunTest(const FString& Parameters)
{
	// Line along +X from the origin; looking straight down at x = 700 from above.
	TestEqual(TEXT("looking down at the line"), LineAimParam(FVector::ZeroVector, FVector(1, 0, 0), FVector(700, 0, 500), FVector(0, 0, -1)), 700.0f, 0.01f);
	// Looking across the line from the side at x = -300 (behind the start): negative.
	TestEqual(TEXT("behind the start"), LineAimParam(FVector::ZeroVector, FVector(1, 0, 0), FVector(-300, -1000, 0), FVector(0, 1, 0)), -300.0f, 0.01f);
	// A pitched line (45 deg up): the aim ray crossing it at (400, 0, 400).
	const FVector D = FVector(1, 0, 1).GetSafeNormal();
	TestEqual(TEXT("pitched line"), LineAimParam(FVector::ZeroVector, D, FVector(400, -800, 400), FVector(0, 1, 0)), 400.0f * UE_SQRT_2, 0.05f);
	// Looking along the line: no unique point, the fallback.
	TestEqual(TEXT("looking along: fallback"), LineAimParam(FVector::ZeroVector, FVector(1, 0, 0), FVector(-100, 0, 0), FVector(1, 0, 0), 123.0f), 123.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomNearestAxisTest, "SurfRamps.Geometry.NearestAxis", SurfTestFlags)
bool FSurfGeomNearestAxisTest::RunTest(const FString& Parameters)
{
	// A building turned 30 degrees: its axes are 30 / 120 / 210 / 300 deg.
	const FVector F = FVector(1, 0, 0).RotateAngleAxis(30.0, FVector::UpVector);
	const FVector R = FVector(0, 1, 0).RotateAngleAxis(30.0, FVector::UpVector);
	TestTrue(TEXT("view 10 deg -> forward (30)"), Near(NearestAxis(F, R, FVector(1, 0, 0).RotateAngleAxis(10.0, FVector::UpVector)), F, 0.001f));
	TestTrue(TEXT("view 100 deg -> right (120)"), Near(NearestAxis(F, R, FVector(1, 0, 0).RotateAngleAxis(100.0, FVector::UpVector)), R, 0.001f));
	TestTrue(TEXT("view 200 deg -> back (210)"), Near(NearestAxis(F, R, FVector(1, 0, 0).RotateAngleAxis(200.0, FVector::UpVector)), -F, 0.001f));
	TestTrue(TEXT("pitched view is flattened"), Near(NearestAxis(F, R, FVector(0.2, 0.05, -0.9)), F, 0.001f));
	TestTrue(TEXT("result is horizontal"), FMath::IsNearlyZero(NearestAxis(F + FVector(0, 0, 0.5), R, FVector(1, 0, 0)).Z));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfGeomFaceGridTest, "SurfRamps.Geometry.SnapToFaceGrid", SurfTestFlags)
bool FSurfGeomFaceGridTest::RunTest(const FString& Parameters)
{
	// A wall at (1000, 2000, 0) turned 90 degrees; its face looks along local X (world +Y after the turn).
	const FTransform Wall(FRotator(0, 90, 0), FVector(1000, 2000, 0));
	const FVector Normal = Wall.TransformVectorNoScale(FVector(1, 0, 0));
	const FVector OnFace = Wall.TransformPosition(FVector(20, 137, 263)); // 20 cm out on the face
	const FVector Snapped = SnapToFaceGrid(Wall, OnFace, Normal, 100.0f);
	TestTrue(TEXT("across the face: rounded to 1 m; out of it: kept"), Near(Wall.InverseTransformPosition(Snapped), FVector(20, 100, 300), 0.01f));
	// A floor (face looking up): X/Y rounded, height kept.
	const FTransform Floor(FRotator(0, 30, 0), FVector(50, 50, 400));
	const FVector OnTop = Floor.TransformPosition(FVector(-149, 251, 100));
	TestTrue(TEXT("floor: X/Y rounded, Z kept"), Near(Floor.InverseTransformPosition(SnapToFaceGrid(Floor, OnTop, FVector::UpVector, 100.0f)), FVector(-100, 300, 100), 0.01f));
	TestTrue(TEXT("no grid: unchanged"), Near(SnapToFaceGrid(Wall, OnFace, Normal, 0.0f), OnFace));
	return true;
}
