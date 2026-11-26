#include "Misc/AutomationTest.h"
#include "SurfRampBuildable.h"

using namespace SurfRampGeometry;

// The buildable's mesh must come from its saved/replicated segment + variant alone (never from
// hologram state), so a reload or a joining client rebuilds identical geometry.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfBuildableMeshFromStateTest, "SurfRamps.Buildable.RampMeshFromState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSurfBuildableMeshFromStateTest::RunTest(const FString&)
{
	FSegment S;
	S.T0 = FVector(1, 0, 0);
	S.P1 = FVector(1000, 0, 1000);
	S.T1 = ArcEndTangent(S.P0, S.T0, S.P1);
	S.StartUp = FVector(0, 0, 1);
	S.Roll1Deg = 15.0f;
	FRampShape Shape;
	Shape.bOneSided = true;
	Shape.Height = 800.0f;
	Shape.bMirrored = true;

	const FMeshData A = ASurfRampBuildable::BuildMeshFromState(S, Shape);
	const FMeshData B = MakeRampMesh(Shape, S);
	TestTrue(TEXT("mesh is not empty"), A.Vertices.Num() > 0);
	TestEqual(TEXT("same vertex count"), A.Vertices.Num(), B.Vertices.Num());
	TestEqual(TEXT("same triangle count"), A.Triangles.Num(), B.Triangles.Num());
	if (A.Vertices.Num() > 0 && B.Vertices.Num() > 0)
	{
		TestTrue(TEXT("same first vertex"), A.Vertices[0].Equals(B.Vertices[0], 0.01));
		TestTrue(TEXT("same last vertex"), A.Vertices.Last().Equals(B.Vertices.Last(), 0.01));
	}
	return true;
}
