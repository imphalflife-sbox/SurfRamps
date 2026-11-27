#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "SurfRampGeometry.h"
#include "SurfRampBuildable.generated.h"

class UProceduralMeshComponent;

/**
 * One surf-ramp segment: a prism (or half prism) swept along a cubic Hermite segment. The segment
 * is the only state (saved + replicated, actor-local); the mesh and its trimesh collision are
 * rebuilt from it on BeginPlay and on replication. Ramps are never walkable. The six build-menu
 * variants are the subclasses below (variant = one-sided or not + profile height).
 */
UCLASS(Abstract)
class SURFRAMPS_API ASurfRampBuildable : public AFGBuildable
{
	GENERATED_BODY()

public:
	ASurfRampBuildable(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual bool DoesContainLightweightInstances_Native() const override { return false; }
	/** Painting: apply the swatch data to the generated ramp mesh too (FG only knows its own meshes). */
	virtual void ApplyCustomizationData_Native(const FFactoryCustomizationData& CustomizationData) override;
	/** Refund what the segment cost to build (same formula as the hologram's cost multiplier). */
	virtual int32 GetDismantleRefundReturnsMultiplier() const override;

	/** Set the segment in WORLD space (the actor must already be at WorldSeg.P0, identity rotation). */
	void SetSegment(const SurfRampGeometry::FSegment& WorldSeg, bool bMirrored);
	SurfRampGeometry::FSegment GetWorldSegment() const;

	/** The open end to chain from: bEnd = the drawn end, else the start (extending backwards). */
	SurfRampGeometry::FSegmentEnd GetOpenEnd(bool bEnd) const;

	/** Default paint (set on the CDOs at content init): the concrete swatch, like FG's concrete foundations. */
	void SetDefaultSwatchOverride(TSubclassOf<class UFGFactoryCustomizationDescriptor_Swatch> Swatch) { mDefaultSwatchCustomizationOverride = Swatch; }

	bool  IsOneSided() const { return mOneSided; }
	bool  IsMirrored() const { return mMirrored; }
	float GetProfileHeight() const { return mProfileHeight; }
	float GetFaceAngleDeg() const { return mFaceAngleDeg; }
	SurfRampGeometry::FRampShape GetShape() const;

	/** Pure: the mesh for a (local-space) segment + shape. What BeginPlay/OnRep render. */
	static SurfRampGeometry::FMeshData BuildMeshFromState(const SurfRampGeometry::FSegment& LocalSeg, const SurfRampGeometry::FRampShape& Shape);

	/** Mesh tangents in the form UProceduralMeshComponent wants. */
	static TArray<struct FProcMeshTangent> ToProcTangents(const SurfRampGeometry::FMeshData& Mesh);

	/** Configure a ramp mesh component the way every ramp collides (also used by the hologram preview). */
	static void SetupRampMeshComponent(UProceduralMeshComponent* Mesh, bool bCollision);

protected:
	UFUNCTION()
	void OnRep_Segment();

	void RebuildMesh();
	SurfRampGeometry::FSegment GetLocalSegment() const;

	// Segment, actor-local (actor sits at P0 with identity rotation).
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Segment)
	FVector mP0 = FVector::ZeroVector;
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Segment)
	FVector mT0 = FVector::ForwardVector;
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Segment)
	FVector mP1 = FVector::ForwardVector;
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Segment)
	FVector mT1 = FVector::ForwardVector;
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Segment)
	FVector mStartUp = FVector::UpVector;
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Segment)
	float mRoll0 = 0.0f;
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Segment)
	float mRoll1 = 0.0f;
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Segment)
	bool mMirrored = false;

	// Variant (set by the subclasses).
	UPROPERTY(EditDefaultsOnly, Category = "Surf Ramp")
	bool mOneSided = false;
	UPROPERTY(EditDefaultsOnly, Category = "Surf Ramp")
	float mFaceAngleDeg = 55.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Surf Ramp")
	float mProfileHeight = 400.0f;

	UPROPERTY(VisibleAnywhere, Category = "Surf Ramp")
	TObjectPtr<UProceduralMeshComponent> mRampMesh;
};

// --- The six build-menu variants -----------------------------------------------------------------

UCLASS() class SURFRAMPS_API ASurfRamp_TwoSided_S : public ASurfRampBuildable { GENERATED_BODY() public: ASurfRamp_TwoSided_S(const FObjectInitializer& OI = FObjectInitializer::Get()); };
UCLASS() class SURFRAMPS_API ASurfRamp_TwoSided_M : public ASurfRampBuildable { GENERATED_BODY() public: ASurfRamp_TwoSided_M(const FObjectInitializer& OI = FObjectInitializer::Get()); };
UCLASS() class SURFRAMPS_API ASurfRamp_TwoSided_L : public ASurfRampBuildable { GENERATED_BODY() public: ASurfRamp_TwoSided_L(const FObjectInitializer& OI = FObjectInitializer::Get()); };
UCLASS() class SURFRAMPS_API ASurfRamp_OneSided_S : public ASurfRampBuildable { GENERATED_BODY() public: ASurfRamp_OneSided_S(const FObjectInitializer& OI = FObjectInitializer::Get()); };
UCLASS() class SURFRAMPS_API ASurfRamp_OneSided_M : public ASurfRampBuildable { GENERATED_BODY() public: ASurfRamp_OneSided_M(const FObjectInitializer& OI = FObjectInitializer::Get()); };
UCLASS() class SURFRAMPS_API ASurfRamp_OneSided_L : public ASurfRampBuildable { GENERATED_BODY() public: ASurfRamp_OneSided_L(const FObjectInitializer& OI = FObjectInitializer::Get()); };
