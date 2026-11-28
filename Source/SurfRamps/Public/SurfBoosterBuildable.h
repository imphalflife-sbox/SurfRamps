#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "SurfRampGeometry.h"
#include "SurfBoosterBuildable.generated.h"

class UProceduralMeshComponent;
class ASurfRampBuildable;

/**
 * A booster laid over a surf ramp: chevrons on its faces, and a push along the ramp for a player surfing
 * it (USurfBoosterSubsystem). Its own buildable rather than a ramp variant, so building one costs only the
 * booster (belt ingredients x length), and FG's upgrade between tiers refunds exactly the old booster.
 * It sits at the ramp's location and draws from the ramp's own segment and shape, so it always matches.
 * Dismantling the ramp takes the booster with it.
 */
UCLASS(Abstract)
class SURFRAMPS_API ASurfBoosterBuildable : public AFGBuildable
{
	GENERATED_BODY()

public:
	ASurfBoosterBuildable(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual bool DoesContainLightweightInstances_Native() const override { return false; }
	/** Refund what the booster cost (same length multiplier as the hologram's cost). */
	virtual int32 GetDismantleRefundReturnsMultiplier() const override;

	/** Set by the hologram before the booster begins play (server). */
	void SetRamp(ASurfRampBuildable* Ramp, bool bReversed);
	ASurfRampBuildable* GetRamp() const { return mRamp; }
	bool IsReversed() const { return mReversed; }

	int32 GetTier() const { return mTier; }
	/** Push of this tier (cm/s^2): always added while surfing it, whatever the speed. */
	float GetAcceleration() const;
	/** Kick of this tier (cm/s): added once each time the player starts touching it (Surf.BoostMode 1). */
	float GetKickSpeed() const;
	/** Tier colour of the chevrons (linear). */
	FLinearColor GetTierColor() const;

	/** Belt-style cost multiplier for a booster on Ramp: 1 per started metre of the ramp's length. */
	static int32 CostMultiplierFor(const ASurfRampBuildable* Ramp);

	/** The chevron material for a tier, with its colour (shared by the hologram preview). */
	static void SetupChevronComponent(UProceduralMeshComponent* Mesh);
	static void ApplyChevronLook(UProceduralMeshComponent* Mesh, const FLinearColor& Color);

protected:
	UFUNCTION()
	void OnRep_Ramp();
	void RebuildChevrons();

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> mChevrons;

	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Ramp)
	TObjectPtr<ASurfRampBuildable> mRamp;
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Ramp)
	bool mReversed = false;

	// Tier (set by the subclasses).
	UPROPERTY(EditDefaultsOnly, Category = "Surf Booster")
	int32 mTier = 1;
};

UCLASS() class SURFRAMPS_API ASurfBooster_Mk1 : public ASurfBoosterBuildable { GENERATED_BODY() public: ASurfBooster_Mk1(const FObjectInitializer& OI = FObjectInitializer::Get()); };
UCLASS() class SURFRAMPS_API ASurfBooster_Mk2 : public ASurfBoosterBuildable { GENERATED_BODY() public: ASurfBooster_Mk2(const FObjectInitializer& OI = FObjectInitializer::Get()); };
UCLASS() class SURFRAMPS_API ASurfBooster_Mk3 : public ASurfBoosterBuildable { GENERATED_BODY() public: ASurfBooster_Mk3(const FObjectInitializer& OI = FObjectInitializer::Get()); };
UCLASS() class SURFRAMPS_API ASurfBooster_Mk4 : public ASurfBoosterBuildable { GENERATED_BODY() public: ASurfBooster_Mk4(const FObjectInitializer& OI = FObjectInitializer::Get()); };
