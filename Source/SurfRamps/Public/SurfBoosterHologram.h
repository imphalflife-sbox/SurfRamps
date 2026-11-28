#pragma once

#include "CoreMinimal.h"
#include "Hologram/FGBuildableHologram.h"
#include "SurfBoosterHologram.generated.h"

class UProceduralMeshComponent;
class ASurfRampBuildable;
class ASurfBoosterBuildable;

/**
 * Build-gun hologram for boosters: aim at a surf ramp and build. Snaps to the whole ramp segment and
 * previews the chevrons; the wheel reverses the push. On a ramp that already has a booster of another
 * tier it is an upgrade (FG swaps the booster and refunds the old one); the same tier is refused.
 */
UCLASS()
class SURFRAMPS_API ASurfBoosterHologram : public AFGBuildableHologram
{
	GENERATED_BODY()

public:
	ASurfBoosterHologram();

	virtual void BeginPlay() override;
	virtual bool TryUpgrade(const FHitResult& HitResult) override;
	virtual AActor* GetUpgradedActor() const override;
	virtual void SetHologramLocationAndRotation(const FHitResult& HitResult) override;
	virtual void OnInvalidHitResult() override;
	virtual void Scroll(int32 Delta) override;
	virtual void ScrollRotate(int32 Delta, int32 Step) override;
	virtual int32 GetBaseCostMultiplier() const override;
	virtual void SerializeConstructMessage(FArchive& Ar, FNetConstructionID Id) override;
	virtual void SetPlacementMaterialState(EHologramMaterialState MaterialState) override;

protected:
	virtual void CheckValidPlacement() override;
	virtual void CheckValidFloor() override {}
	virtual void CheckClearance() override {}
	virtual void ConfigureActor(AFGBuildable* InBuildable) const override;

private:
	/** The ramp under the aim (hit on a ramp or on its booster). */
	static ASurfRampBuildable* RampFromHit(const FHitResult& HitResult);
	/** Target Ramp (null = nothing valid under the aim) and redraw the preview on it. */
	void Target(ASurfRampBuildable* Ramp);
	void UpdatePreview();
	/** The server's ramp for this construct: the targeted one, or found again by its location. */
	ASurfRampBuildable* ResolveRamp() const;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> mPreview;

	TWeakObjectPtr<ASurfRampBuildable> mTargetRamp;
	TWeakObjectPtr<ASurfBoosterBuildable> mUpgradeTarget;
	FVector mTargetRampLocation = FVector::ZeroVector; // sent with the construct message
	bool mReversed = false;
	bool mSameTier = false; // the ramp already has this tier
};
