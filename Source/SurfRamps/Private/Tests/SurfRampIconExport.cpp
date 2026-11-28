#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SurfRampGeometry.h"

using namespace SurfRampGeometry;

/*
 * Tool, not a test: writes the six ramp variants (and booster chevrons) along one upward-curving path as OBJ files (FICSIT
 * trim-sheet UVs, exactly as the buildable maps them) for rendering the build-menu icons in Blender.
 * Outside the "SurfRamps." prefix so the normal test run skips it: "Automation RunTests Tools.SurfRampIconMeshes".
 * Output: <Project>/Saved/SurfRampIcons/*.obj. Converted to Blender's frame: metres, Y flipped (UE is
 * left-handed), winding reversed to match, V flipped.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfRampIconMeshesTool, "Tools.SurfRampIconMeshes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSurfRampIconMeshesTool::RunTest(const FString& Parameters)
{
	// Curving up: flat at the start, bending up to 45 degrees (a circular arc, radius 60 m, ~47 m long). The same
	// long path for every size, so the sizes read by thickness.
	const double R = 6000.0, Turn = FMath::DegreesToRadians(45.0);
	FSegment S;
	S.P0 = FVector::ZeroVector;
	S.T0 = FVector(1.0, 0.0, 0.0);
	S.P1 = FVector(R * FMath::Sin(Turn), 0.0, R * (1.0 - FMath::Cos(Turn)));
	S.T1 = ArcEndTangent(S.P0, S.T0, S.P1);
	S.StartUp = FVector::UpVector;

	struct FVariant { const TCHAR* Name; bool bOneSided; float Height; };
	const FVariant Variants[] = {
		{ TEXT("TwoSided_S"), false, 200.0f }, { TEXT("TwoSided_M"), false, 400.0f }, { TEXT("TwoSided_L"), false, 800.0f },
		{ TEXT("OneSided_S"), true,  200.0f }, { TEXT("OneSided_M"), true,  400.0f }, { TEXT("OneSided_L"), true,  800.0f },
	};
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("SurfRampIcons");
	auto WriteObj = [&](const FString& Name, const FMeshData& Mesh)
	{
		FString Obj = FString::Printf(TEXT("# SurfRamps icon mesh %s\no %s\n"), *Name, *Name);
		for (const FVector& P : Mesh.Vertices)  { Obj += FString::Printf(TEXT("v %.5f %.5f %.5f\n"), P.X / 100.0, -P.Y / 100.0, P.Z / 100.0); }
		for (const FVector2D& UV : Mesh.UVs)    { Obj += FString::Printf(TEXT("vt %.6f %.6f\n"), UV.X, 1.0 - UV.Y); }
		for (const FVector& N : Mesh.Normals)   { Obj += FString::Printf(TEXT("vn %.5f %.5f %.5f\n"), N.X, -N.Y, N.Z); }
		for (int32 i = 0; i + 2 < Mesh.Triangles.Num(); i += 3)
		{
			// 1-based; Y flip mirrors, so reverse the winding to keep faces pointing out.
			const int32 A = Mesh.Triangles[i] + 1, B = Mesh.Triangles[i + 2] + 1, C = Mesh.Triangles[i + 1] + 1;
			Obj += FString::Printf(TEXT("f %d/%d/%d %d/%d/%d %d/%d/%d\n"), A, A, A, B, B, B, C, C, C);
		}
		const FString File = Dir / FString::Printf(TEXT("%s.obj"), *Name);
		TestTrue(FString::Printf(TEXT("wrote %s"), *File), FFileHelper::SaveStringToFile(Obj, *File));
		AddInfo(FString::Printf(TEXT("%s: %d vertices, %d triangles"), *File, Mesh.Vertices.Num(), Mesh.Triangles.Num() / 3));
	};
	for (const FVariant& V : Variants)
	{
		FRampShape Shape;
		Shape.bOneSided = V.bOneSided;
		Shape.Height = V.Height;
		Shape.bMirrored = V.bOneSided; // one-sided: the sloped face toward the icon camera
		WriteObj(FString::Printf(TEXT("SurfRamp_%s"), V.Name), MakeRampVisualMesh(Shape, S, FicsitRampLayout()));
	}
	// Booster icons: the large two-sided ramp (SurfRamp_TwoSided_L) plus its chevrons, lifted a little more
	// than in game so they stay clear of the ramp at icon scale.
	FRampShape Booster;
	Booster.Height = 800.0f;
	WriteObj(TEXT("SurfBooster_Chevrons"), MakeChevronMesh(Booster, S, /*bReversed*/ false, 400.0f, 4.0f));
	return true;
}
