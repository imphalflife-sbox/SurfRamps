#pragma once

#include "CoreMinimal.h"
#include "Hologram/FGBuildableHologram.h"
#include "SurfRampGeometry.h"
#include "SurfRampHologram.generated.h"

class UProceduralMeshComponent;
class ASurfRampBuildable;

/**
 * Build-gun hologram for surf ramps. Steps: Start (aim at ground, a wall, or an existing ramp's open
 * end) -> Height (fresh ground starts: look up/down to lift the start) -> End (draw the segment on a
 * plane through the start that contains the current direction and faces the camera; wheel nudges
 * the end out of that plane, the rotate input rolls it). Clicking in End builds the segment and the
 * hologram keeps going from its end (chaining) until the build gun is put away.
 */
UCLASS()
class SURFRAMPS_API ASurfRampHologram : public AFGBuildableHologram
{
	GENERATED_BODY()

public:
	ASurfRampHologram();

	virtual void BeginPlay() override;
	virtual bool IsValidHitResult(const FHitResult& HitResult) const override;
	virtual void SetHologramLocationAndRotation(const FHitResult& HitResult) override;
	virtual bool DoMultiStepPlacement(bool bIsInputFromARelease) override;
	virtual void Scroll(int32 Delta) override;
	virtual void ScrollRotate(int32 Delta, int32 Step) override;
	virtual int32 GetBaseCostMultiplier() const override;
	virtual void SerializeConstructMessage(FArchive& Ar, FNetConstructionID Id) override;
	virtual void SetPlacementMaterialState(EHologramMaterialState MaterialState) override;
	/** Right-click: step back (End -> Height -> Start) and stop chaining. */
	virtual bool IsChanged() const override;
	virtual bool HandleReset() override;

protected:
	virtual void CheckValidPlacement() override;
	virtual void CheckValidFloor() override {}  // ramps float
	virtual void CheckClearance() override {}   // ramps may pass through terrain and buildings
	virtual void ConfigureActor(AFGBuildable* InBuildable) const override;

private:
	enum class EStep : uint8 { Start, Height, End };

	const ASurfRampBuildable* GetRampCDO() const;
	SurfRampGeometry::FRampShape GetShape() const;
	bool GetView(const FHitResult& Hit, FVector& OutLoc, FVector& OutDir) const;
	void UpdateEnd(const FVector& ViewLoc, const FVector& ViewDir);
	void UpdatePreview(bool bShowSegment);
	/** Start/Height steps: a short stub of the ramp at the start so the player sees where it begins. */
	void ShowMarker(const FVector& At, const FVector& Dir, const FVector& Up);
	bool IsRollModifierDown() const;
	void ChainFrom(const SurfRampGeometry::FSegmentEnd& End, bool bMirrored);

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> mPreview;

	EStep mStep = EStep::Start;
	bool  mHasStart = false;                   // Start step: a usable start is under the aim
	FVector mStart = FVector::ZeroVector;      // start point (fresh)
	float mGroundZ = 0.0f;                     // Height step: the start can't go below where it was picked
	TOptional<TPair<SurfRampGeometry::FSegmentEnd, bool>> mPendingChain; // applied next update (after FG constructs)
	FVector mWallNormal = FVector::ZeroVector; // non-zero for a wall start
	TOptional<SurfRampGeometry::FSegmentEnd> mChain; // set when continuing from a ramp end
	TOptional<SurfRampGeometry::FSegmentEnd> mSnapCandidate; // Start step: an open end under the aim
	bool  mSnapMirrored = false;
	float mScrollOffset = 0.0f;  // End step: cm along the drawing-plane normal
	float mEndRoll = 0.0f;       // End step: roll at the end (deg)
	bool  mMirrored = false;     // one-sided face side

	// The segment being drawn (world space) and its validity; this is what gets constructed.
	SurfRampGeometry::FSegment mSeg;
	SurfRampGeometry::ESegmentError mError = SurfRampGeometry::ESegmentError::TooShort;
};
