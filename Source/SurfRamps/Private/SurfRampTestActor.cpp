#include "SurfRampTestActor.h"
#include "ProceduralMeshComponent.h"
#include "Materials/Material.h"
#include "Engine/EngineTypes.h"

ASurfRampTestActor::ASurfRampTestActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	RampMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RampMesh"));
	SetRootComponent(RampMesh);

	// Collide against the exact render triangles (one welded trimesh), not convex approximations.
	RampMesh->bUseComplexAsSimpleCollision = true;
	RampMesh->bUseAsyncCooking = false;
	RampMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	RampMesh->SetCollisionObjectType(ECC_WorldStatic);
	// Block everything: the HL surf floor trace uses ECC_Visibility, the player capsule uses Pawn.
	RampMesh->SetCollisionResponseToAllChannels(ECR_Block);
	RampMesh->SetCanEverAffectNavigation(false);
}

void ASurfRampTestActor::BuildRamp(const SurfRampGeometry::FMeshData& Mesh, bool bNeverWalkable)
{
	const TArray<FLinearColor> NoColors;
	const TArray<FProcMeshTangent> NoTangents;
	RampMesh->ClearAllMeshSections();
	RampMesh->CreateMeshSection_LinearColor(0, Mesh.Vertices, Mesh.Triangles, Mesh.Normals, Mesh.UVs,
		NoColors, NoTangents, /*bCreateCollision*/ true);
	RampMesh->SetMaterial(0, UMaterial::GetDefaultMaterial(MD_Surface));

	if (bNeverWalkable)
	{
		RampMesh->SetWalkableSlopeOverride(FWalkableSlopeOverride(WalkableSlope_Unwalkable, 0.0f));
	}
	TriangleCount = Mesh.Triangles.Num() / 3;
}
