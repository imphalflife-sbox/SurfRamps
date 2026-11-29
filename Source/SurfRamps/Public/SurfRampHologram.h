#pragma once

#include "CoreMinimal.h"
#include "Hologram/FGBuildableHologram.h"
#include "SurfRampGeometry.h"
#include "SurfRampHologram.generated.h"

class UProceduralMeshComponent;
class ASurfRampBuildable;

/**
 * Build-gun hologram for surf ramps. Every point is placed like a normal structure: click a surface
 * to set its position, then move the cursor up/down to set its height and click again.
 *   Start (surface, wall, or an existing ramp's open end) -> StartHeight -> EndPos -> EndHeight -> build,
 * then it keeps chaining from the new end (EndPos -> EndHeight -> build ...). Continuing an existing
 * ramp skips the start steps. Right-click steps back. The wheel turns the ramp like rotating a normal
 * building: the start direction before drawing, the end direction while drawing (Ctrl+wheel before
 * drawing flips a one-sided face).
 */
UCLASS()
class SURFRAMPS_API ASurfRampHologram : public AFGBuildableHologram
{
	GENERATED_BODY()

public:
	ASurfRampHologram();

	virtual void BeginPlay() override;
	virtual bool IsValidHitResult(const FHitResult& HitResult) const override;
	virtual void OnInvalidHitResult() override;
	virtual void SetHologramLocationAndRotation(const FHitResult& HitResult) override;
	virtual bool DoMultiStepPlacement(bool bIsInputFromARelease) override;
	virtual void Scroll(int32 Delta) override;
	virtual void ScrollRotate(int32 Delta, int32 Step) override;
	virtual int32 GetBaseCostMultiplier() const override;
	virtual void SerializeConstructMessage(FArchive& Ar, FNetConstructionID Id) override;
	virtual void SetPlacementMaterialState(EHologramMaterialState MaterialState) override;
	/** Right-click: step back (EndHeight -> EndPos -> StartHeight -> Start) and stop chaining. */
	virtual bool IsChanged() const override;
	virtual bool HandleReset() override;

protected:
	virtual void CheckValidPlacement() override;
	virtual void CheckValidFloor() override {}  // ramps float
	virtual void CheckClearance() override {}   // ramps may pass through terrain and buildings
	virtual void ConfigureActor(AFGBuildable* InBuildable) const override;

private:
	enum class EStep : uint8 { Start, StartHeight, EndPos, EndHeight };

	const ASurfRampBuildable* GetRampCDO() const;
	SurfRampGeometry::FRampShape GetShape() const;
	bool GetView(FVector& OutLoc, FVector& OutDir) const;
	/** Per-frame update; Hit may be empty (aiming at nothing). */
	void UpdateFromAim(const FHitResult& HitResult);
	/** Height steps: the point on the vertical line through Base under the aim, not below MinZ. */
	FVector AimHeight(const FVector& Base, float MinZ, const FVector& ViewLoc, const FVector& ViewDir) const;
	void RebuildSegment(const FVector& P1);
	void UpdatePreview(bool bShowSegment);
	/** Start steps: a short stub of the ramp at the start so the player sees where it begins. */
	void ShowMarker(const FVector& At, const FVector& Dir, const FVector& Up);
	void ChainFrom(const SurfRampGeometry::FSegmentEnd& End, bool bMirrored);
	/** The fresh ramp's start direction: the view (or along the wall) turned by the wheel. */
	FVector StartDir() const;
	bool IsModifierDown() const;
	/** The open ramp end the aim points at (near the aim line, or a hit on a ramp near an end). */
	bool FindSnapEnd(const FVector& ViewLoc, const FVector& ViewDir, const FHitResult& Hit,
		SurfRampGeometry::FSegmentEnd& OutEnd, bool& bOutMirrored, const FVector* ExcludeNear = nullptr) const;
	/** Start step: show/arm continuing from a snapped ramp end. */
	void ShowSnap(const SurfRampGeometry::FSegmentEnd& End, bool bMirrored);
	/** Start on the flat top of a building (not Ctrl): snap mStart to FG's building grid and the start
	 *  heading (mStartView) to the building's nearest axis. */
	void AlignStartToBuilding(const FHitResult& HitResult, const FVector& ViewFlat);
	/** Wall start on a building (not Ctrl): snap mStart to the building's 1 m grid in the wall's plane. */
	void SnapStartToWallGrid(const FHitResult& HitResult);
	/** Ctrl while drawing: the end on the line straight out of the start face (start heading, or the
	 *  chained end's tangent), at the point of that line nearest the aim. */
	FVector StraightLineEnd(const FVector& ViewLoc, const FVector& ViewDir) const;
	/** Build the segment being drawn and keep chaining from its end. */
	void CommitSegment();

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> mPreview;

	EStep mStep = EStep::Start;
	bool  mAimInvalid = true;                  // the current position step has nothing under the aim
	FVector mStart = FVector::ZeroVector;      // fresh start point
	float mStartMinZ = -1.0e9f;                // the start can't go below the floor it was clicked on
	FVector mStartView = FVector::ForwardVector; // start heading base: the view when the start was picked (or a building's axis)
	FVector mWallNormal = FVector::ZeroVector; // non-zero for a wall start
	FVector mEndBase = FVector::ZeroVector;    // EndPos: the clicked surface point (x/y of the end)
	float mEndMinZ = -1.0e9f;                  // the end can't go below the floor it was clicked on
	TOptional<SurfRampGeometry::FSegmentEnd> mChain;          // continuing from a ramp end
	TOptional<SurfRampGeometry::FSegmentEnd> mSnapCandidate;  // Start step: an open end under the aim
	TOptional<SurfRampGeometry::FSegmentEnd> mEndSnap;        // EndPos step: joining another ramp's open end
	bool  mStopAfterBuild = false; // the segment just built joined another ramp: start fresh next update
	bool  mSnapMirrored = false;
	TOptional<TPair<SurfRampGeometry::FSegmentEnd, bool>> mPendingChain; // applied next update (after FG constructs)
	float mStartYaw = 0.0f;      // wheel: start direction turned from the view (deg)
	bool  mWallReverse = false;  // wheel on a wall start: run the other way along the wall
	float mEndYaw = 0.0f;        // wheel: end direction turned from the smooth arc (deg)
	bool  mMirrored = false;     // one-sided face side chosen by the player (Ctrl+wheel) / inherited when chaining
	bool  mSegMirrored = false;  // the face side of the segment being drawn (mMirrored, flipped if the pull reversed direction)
	bool  mStraight = false;     // Ctrl held while drawing: the end is locked on the start line (no end yaw)

	// The segment being drawn (world space) and its validity; this is what gets constructed.
	SurfRampGeometry::FSegment mSeg;
	SurfRampGeometry::ESegmentError mError = SurfRampGeometry::ESegmentError::TooShort;
	int32 mLastRefusal = -1; // last logged placement refusal reason
};
