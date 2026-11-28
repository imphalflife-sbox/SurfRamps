#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SurfRampGeometry.h"
#include "SurfBoosterSubsystem.generated.h"

class ASurfRampBuildable;

/**
 * The booster push: while the local player surfs a ramp that has a booster (HalfLifeMovement's surf
 * contact), accelerate them along the ramp's direction at the contact point, projected onto the face,
 * always adding speed (no cap), more with each tier. Local player only, like HL's movement.
 */
UCLASS()
class SURFRAMPS_API USurfBoosterSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

private:
	// The last boosted ramp's sampled path in world space (rebuilt when the ramp changes).
	TWeakObjectPtr<ASurfRampBuildable> mPathRamp;
	TArray<SurfRampGeometry::FRampFrame> mPath;
	bool mWasBoosting = false;                         // touching a booster last tick
	TWeakObjectPtr<class ASurfBoosterBuildable> mLastBooster; // which one (moving to another is a new touch)
};
