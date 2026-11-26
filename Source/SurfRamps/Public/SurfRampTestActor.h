#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurfRampGeometry.h"
#include "SurfRampTestActor.generated.h"

class UProceduralMeshComponent;

// TEST-ONLY ramp spawned by Surf.SpawnTestRamp. Not a buildable and not saved: it disappears on
// reload. Its job is to prove the generated mesh + trimesh collision surfs cleanly and to give us
// real ramps for the fall-damage experiments. The geometry code it uses carries over to the real
// buildable.
UCLASS(NotBlueprintable)
class SURFRAMPS_API ASurfRampTestActor : public AActor
{
	GENERATED_BODY()

public:
	ASurfRampTestActor();

	// Build the visible mesh and its collision from a sweep. bNeverWalkable marks the whole ramp as
	// unwalkable (engine per-component slope override), so the player can never "land" on it.
	void BuildRamp(const SurfRampGeometry::FMeshData& Mesh, bool bNeverWalkable);

	int32 GetTriangleCount() const { return TriangleCount; }

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> RampMesh;

	int32 TriangleCount = 0;
};
