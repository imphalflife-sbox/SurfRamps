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
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	/** Diagnostics (build effect on a procedural mesh is unverified): log, then FG's effect. */
	virtual void PlayBuildEffect() override;
	virtual bool DoesContainLightweightInstances_Native() const override { return false; }
	/** Painting + material sets: apply the swatch data to the generated ramp mesh too (FG only knows its
	 *  own meshes), and render the chosen foundation material set (the shape never changes). */
	virtual void ApplyCustomizationData_Native(const FFactoryCustomizationData& CustomizationData) override;
	/** Refund what the segment cost to build (same formula as the hologram's cost multiplier). */
	virtual int32 GetDismantleRefundReturnsMultiplier() const override;

	/** Set the segment in WORLD space (the actor must already be at WorldSeg.P0, identity rotation). */
	void SetSegment(const SurfRampGeometry::FSegment& WorldSeg, bool bMirrored);
	SurfRampGeometry::FSegment GetWorldSegment() const;
	/** The segment in actor space (the actor sits at P0 with identity rotation). */
	SurfRampGeometry::FSegment GetLocalSegment() const;

	/** The booster laid over this ramp, if any (registered by the booster; not saved here). */
	void SetBooster(class ASurfBoosterBuildable* Booster) { mBooster = Booster; }
	class ASurfBoosterBuildable* GetBooster() const { return mBooster.Get(); }
	/** Dismantling the ramp takes its booster along. */
	virtual void GetChildDismantleActors_Implementation(TArray<AActor*>& out_ChildDismantleActors) const override;

	/** The open end to chain from: bEnd = the drawn end, else the start (extending backwards). */
	SurfRampGeometry::FSegmentEnd GetOpenEnd(bool bEnd) const;

	bool  IsOneSided() const { return mOneSided; }
	bool  IsMirrored() const { return mMirrored; }
	float GetProfileHeight() const { return mProfileHeight; }
	float GetFaceAngleDeg() const { return mFaceAngleDeg; }
	SurfRampGeometry::FRampShape GetShape() const;

	/** Paint gun hover: FG hides the target (MaterialDesc_Invisible) and shows a preview copy of its static
	 *  meshes, which a ramp doesn't have. Instead the ramp renders this material set while it is hidden. */
	void SetPaintPreviewMaterial(TSubclassOf<class UFGFactoryCustomizationDescriptor_Material> Desc) { mPaintPreviewDesc = Desc; }
	/** After FG's preview setup (which also hides the target's meshes): render the ramp in that set, visible. */
	void ShowPaintPreview(TSubclassOf<class UFGFactoryCustomizationDescriptor_Material> Desc);

	/** The material set the player painted (server). Kept apart from the customization data, which the paint
	 *  gun's hover overwrites and restores; this always wins over that data's MaterialDesc. */
	void SetMaterialSet(TSubclassOf<class UFGFactoryCustomizationDescriptor_Material> Desc);
	TSubclassOf<class UFGFactoryCustomizationDescriptor_Material> GetMaterialSet() const { return mMaterialSet; }

	/** Pure: the mesh for a (local-space) segment + shape. What BeginPlay/OnRep render. */
	static SurfRampGeometry::FMeshData BuildMeshFromState(const SurfRampGeometry::FSegment& LocalSeg, const SurfRampGeometry::FRampShape& Shape);

	/** Mesh tangents in the form UProceduralMeshComponent wants. */
	static TArray<struct FProcMeshTangent> ToProcTangents(const SurfRampGeometry::FMeshData& Mesh);

	/** Configure a ramp mesh component the way every ramp collides (also used by the hologram preview). */
	static void SetupRampMeshComponent(UProceduralMeshComponent* Mesh, bool bCollision);

protected:
	UFUNCTION()
	void OnRep_Segment();
	UFUNCTION()
	void OnRep_MaterialSet();
	virtual void OnBuildEffectFinished() override;

	void RebuildMesh();
	/** The visible section for a material set (its texture's trim layout); the shape is the same for all. */
	void RebuildVisual(TSubclassOf<class UFGFactoryCustomizationDescriptor_Material> MaterialDesc);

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
	// Painted foundation material set (null = whatever the customization data says, e.g. from the build menu).
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_MaterialSet)
	TSubclassOf<class UFGFactoryCustomizationDescriptor_Material> mMaterialSet;

	// The material set currently rendered (diagnostics: log only when it changes).
	TSubclassOf<class UFGFactoryCustomizationDescriptor_Material> mRenderedMaterialDesc;
	bool mHasRenderedMaterial = false;
	TSubclassOf<class UFGFactoryCustomizationDescriptor_Material> mVisualMaterialDesc; // the set section 0 was laid out for
	TSubclassOf<class UFGFactoryCustomizationDescriptor_Material> mPaintPreviewDesc;   // shown instead of "invisible"
	TWeakObjectPtr<class ASurfBoosterBuildable> mBooster;
	TArray<float> mRealPrimitiveData; // the last non-hover customization data (colours etc.) on the mesh
	void ApplyRealPrimitiveData();

	// Build effect: the ramp grows from its start (FG's effect only knows static meshes).
	static constexpr float RevealSeconds = 1.5f;
	void TickReveal();
	void RebuildVisualPartial(float Fraction);
	FTimerHandle mRevealTimer;
	double mRevealStart = 0.0;
	bool mRevealDone = true;
	bool mRevealLogged = false;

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
