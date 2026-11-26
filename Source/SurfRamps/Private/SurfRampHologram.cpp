#include "SurfRampHologram.h"
#include "SurfRampBuildable.h"
#include "ProceduralMeshComponent.h"
#include "FGConstructDisqualifier.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"

using namespace SurfRampGeometry;

namespace
{
	constexpr float SnapRadius = 300.0f;      // cm: aim this close to an open ramp end to extend it
	constexpr float MaxReach = 6000.0f;       // cm: drawing-plane aim clamp (= max segment chord)
	constexpr float ScrollStep = 100.0f;      // cm per wheel notch (end point out of the plane)
	constexpr float RollStep = 5.0f;          // deg per rotate notch
	constexpr double ChainRespawnWindow = 1.0; // s: a hologram spawned this soon after a build continues from it

	// The end of the last segment this client built, so a hologram the build gun re-spawns right
	// after constructing keeps chaining. Client/local only, like the hologram itself.
	TOptional<FSegmentEnd> GLastBuiltEnd;
	bool   GLastBuiltMirrored = false;
	double GLastBuiltTime = -1000.0;
}

ASurfRampHologram::ASurfRampHologram()
{
	mPreview = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RampPreview"));
	if (RootComponent)
	{
		mPreview->SetupAttachment(RootComponent);
	}
	else
	{
		SetRootComponent(mPreview);
	}
	ASurfRampBuildable::SetupRampMeshComponent(mPreview, /*bCollision*/ false);
	mPreview->SetCastShadow(false);
}

void ASurfRampHologram::BeginPlay()
{
	Super::BeginPlay();
	if (GLastBuiltEnd.IsSet() && FPlatformTime::Seconds() - GLastBuiltTime < ChainRespawnWindow)
	{
		ChainFrom(GLastBuiltEnd.GetValue(), GLastBuiltMirrored);
	}
}

const ASurfRampBuildable* ASurfRampHologram::GetRampCDO() const
{
	const UClass* Cls = GetBuildClass();
	return Cls ? Cast<ASurfRampBuildable>(Cls->GetDefaultObject()) : nullptr;
}

FRampShape ASurfRampHologram::GetShape() const
{
	FRampShape Shape;
	if (const ASurfRampBuildable* CDO = GetRampCDO())
	{
		Shape = CDO->GetShape();
	}
	Shape.bMirrored = mMirrored;
	return Shape;
}

bool ASurfRampHologram::IsValidHitResult(const FHitResult& HitResult) const
{
	// Ramps are drawn in the air: after the start is picked every aim is usable (we intersect our
	// own drawing plane). The start itself needs something to start from.
	return mStep != EStep::Start || HitResult.bBlockingHit || mSnapCandidate.IsSet();
}

bool ASurfRampHologram::GetView(const FHitResult& Hit, FVector& OutLoc, FVector& OutDir) const
{
	if (const APawn* Pawn = GetConstructionInstigator())
	{
		if (const APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			FRotator Rot;
			PC->GetPlayerViewPoint(OutLoc, Rot);
			OutDir = Rot.Vector();
			return true;
		}
	}
	const FVector D = Hit.TraceEnd - Hit.TraceStart;
	if (D.IsNearlyZero()) { return false; }
	OutLoc = Hit.TraceStart;
	OutDir = D.GetUnsafeNormal();
	return true;
}

void ASurfRampHologram::ChainFrom(const FSegmentEnd& End, bool bMirrored)
{
	mChain = End;
	mMirrored = bMirrored;
	mWallNormal = FVector::ZeroVector;
	mScrollOffset = 0.0f;
	mEndRoll = End.RollDeg; // keep the bank continuous unless the player changes it
	mHasStart = true;
	mStep = EStep::End;
}

void ASurfRampHologram::UpdateEnd(const FVector& ViewLoc, const FVector& ViewDir)
{
	FVector ViewFlat(ViewDir.X, ViewDir.Y, 0.0f);
	ViewFlat = ViewFlat.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);

	FVector P0, N;
	if (mChain.IsSet())
	{
		P0 = mChain->Location;
		N = DrawPlaneNormal(mChain->Tangent, ViewDir);
	}
	else if (!mWallNormal.IsZero())
	{
		P0 = mStart;
		N = mWallNormal; // the first segment of a wall ramp runs along the wall
	}
	else
	{
		P0 = mStart;
		N = FVector::UpVector; // the first segment of a fresh ramp is drawn level; the wheel lifts it
	}
	const FVector P1 = AimOnPlane(ViewLoc, ViewDir, P0, N, MaxReach) + N * mScrollOffset;

	if (mChain.IsSet())
	{
		mSeg = ChainSegment(mChain.GetValue(), P1, mEndRoll);
	}
	else
	{
		const FVector Dir = (P1 - P0).GetSafeNormal(UE_SMALL_NUMBER, ViewFlat);
		mSeg = FSegment();
		mSeg.P0 = P0;
		mSeg.T0 = Dir;
		mSeg.P1 = P1;
		mSeg.T1 = Dir;
		mSeg.Roll1Deg = mEndRoll;
		if (!mWallNormal.IsZero())
		{
			const FWallStart W = MakeWallStart(mWallNormal, Dir);
			mSeg.StartUp = W.StartUp;
			mMirrored = W.bMirrored; // a one-sided wall ramp's flat back goes on the wall
		}
		else
		{
			mSeg.StartUp = MakeFreshStartUp(Dir, ViewFlat);
		}
	}
	mError = ValidateSegment(mSeg);
}

void ASurfRampHologram::UpdatePreview(bool bShowSegment)
{
	if (mPreview == nullptr) { return; }
	mPreview->ClearAllMeshSections();
	if (!bShowSegment) { return; }
	FSegment Local = mSeg;
	Local.P0 -= GetActorLocation();
	Local.P1 -= GetActorLocation();
	const FMeshData Mesh = MakeRampMesh(GetShape(), Local);
	mPreview->CreateMeshSection_LinearColor(0, Mesh.Vertices, Mesh.Triangles, Mesh.Normals, Mesh.UVs,
		TArray<FLinearColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
	SetPlacementMaterialState(GetHologramMaterialState());
}

void ASurfRampHologram::SetHologramLocationAndRotation(const FHitResult& HitResult)
{
	if (mPendingChain.IsSet())
	{
		ChainFrom(mPendingChain->Key, mPendingChain->Value);
		mPendingChain.Reset();
	}

	FVector ViewLoc, ViewDir;
	if (!GetView(HitResult, ViewLoc, ViewDir)) { return; }

	switch (mStep)
	{
	case EStep::Start:
	{
		mSnapCandidate.Reset();
		mWallNormal = FVector::ZeroVector;
		mHasStart = false;
		FVector Loc = HitResult.ImpactPoint;
		if (const ASurfRampBuildable* Ramp = Cast<ASurfRampBuildable>(HitResult.GetActor()))
		{
			const FSegmentEnd EndB = Ramp->GetOpenEnd(true);
			const FSegmentEnd EndA = Ramp->GetOpenEnd(false);
			const float DB = FVector::Dist(EndB.Location, HitResult.ImpactPoint);
			const float DA = FVector::Dist(EndA.Location, HitResult.ImpactPoint);
			const bool bUseEnd = DB <= DA;
			if (FMath::Min(DA, DB) <= SnapRadius)
			{
				mSnapCandidate = bUseEnd ? EndB : EndA;
				// Extending from the START runs the other way, so a one-sided face must flip to stay put.
				mSnapMirrored = Ramp->IsMirrored() != !bUseEnd;
				Loc = mSnapCandidate->Location;
				mHasStart = true;
			}
		}
		if (!mSnapCandidate.IsSet() && HitResult.bBlockingHit)
		{
			mStart = HitResult.ImpactPoint;
			if (FMath::Abs(HitResult.ImpactNormal.Z) <= 0.3f)
			{
				mWallNormal = HitResult.ImpactNormal.GetSafeNormal();
				mStart += mWallNormal * 1.0f; // 1 cm off the wall
			}
			Loc = mStart;
			mHasStart = true;
		}
		SetActorLocationAndRotation(Loc, FRotator::ZeroRotator);
		UpdatePreview(false);
		break;
	}
	case EStep::Height:
	{
		FVector Facing(ViewDir.X, ViewDir.Y, 0.0f);
		Facing = Facing.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		const FVector P = AimOnPlane(ViewLoc, ViewDir, mStart, Facing, MaxReach);
		mStart.Z = FMath::Max<double>(P.Z, mGroundZ);
		SetActorLocationAndRotation(mStart, FRotator::ZeroRotator);
		UpdatePreview(false);
		break;
	}
	case EStep::End:
	{
		UpdateEnd(ViewLoc, ViewDir);
		SetActorLocationAndRotation(mSeg.P0, FRotator::ZeroRotator);
		UpdatePreview(true);
		break;
	}
	}
}

bool ASurfRampHologram::DoMultiStepPlacement(bool bIsInputFromARelease)
{
	if (bIsInputFromARelease) { return false; }
	switch (mStep)
	{
	case EStep::Start:
		if (mSnapCandidate.IsSet())
		{
			ChainFrom(mSnapCandidate.GetValue(), mSnapMirrored);
			return false;
		}
		if (!mHasStart) { return false; }
		mGroundZ = mStart.Z;
		mChain.Reset();
		mScrollOffset = 0.0f;
		mEndRoll = 0.0f;
		mStep = mWallNormal.IsZero() ? EStep::Height : EStep::End; // a wall start's height is where you clicked
		return false;
	case EStep::Height:
		mStep = EStep::End;
		return false;
	case EStep::End:
		if (mError != ESegmentError::None) { return false; }
		{
			const FSegmentEnd Built = GetSegmentEnd(mSeg);
			GLastBuiltEnd = Built;
			GLastBuiltMirrored = mMirrored;
			GLastBuiltTime = FPlatformTime::Seconds();
			// Don't touch mSeg now: FG serializes/constructs from it after we return. Continue next update.
			mPendingChain = TPair<FSegmentEnd, bool>(Built, mMirrored);
		}
		return true;
	}
	return false;
}

void ASurfRampHologram::Scroll(int32 Delta)
{
	if (mStep == EStep::End)
	{
		mScrollOffset += Delta * ScrollStep;
		return;
	}
	Super::Scroll(Delta);
}

void ASurfRampHologram::ScrollRotate(int32 Delta, int32 Step)
{
	if (mStep == EStep::End)
	{
		mEndRoll += Delta * RollStep;
		return;
	}
	// Before drawing: flip which side a one-sided ramp's face is on.
	if (Delta != 0 && GetShape().bOneSided)
	{
		mMirrored = !mMirrored;
		return;
	}
	Super::ScrollRotate(Delta, Step);
}

int32 ASurfRampHologram::GetBaseCostMultiplier() const
{
	if (mStep != EStep::End) { return 1; }
	const int32 Lengths = FMath::Max(1, FMath::RoundToInt(SegmentLength(mSeg) / 400.0f)); // 1 per 4 m
	const int32 Size = FMath::Max(1, FMath::RoundToInt(GetShape().Height / 200.0f));       // S/M/L = 1/2/4
	return Lengths * Size;
}

void ASurfRampHologram::SerializeConstructMessage(FArchive& Ar, FNetConstructionID Id)
{
	Super::SerializeConstructMessage(Ar, Id);
	Ar << mSeg.P0 << mSeg.T0 << mSeg.P1 << mSeg.T1 << mSeg.StartUp << mSeg.Roll0Deg << mSeg.Roll1Deg << mMirrored;
	if (Ar.IsLoading())
	{
		// Server side: the segment arrives from the client; re-validate it before constructing.
		mStep = EStep::End;
		mHasStart = true;
		mError = ValidateSegment(mSeg);
	}
}

void ASurfRampHologram::CheckValidPlacement()
{
	Super::CheckValidPlacement();
	if (mStep == EStep::Start && !mHasStart)
	{
		AddConstructDisqualifier(UFGCDInvalidAimLocation::StaticClass());
	}
	else if (mStep == EStep::End && mError != ESegmentError::None)
	{
		AddConstructDisqualifier(UFGCDInvalidPlacement::StaticClass());
	}
}

void ASurfRampHologram::ConfigureActor(AFGBuildable* InBuildable) const
{
	Super::ConfigureActor(InBuildable);
	if (ASurfRampBuildable* Ramp = Cast<ASurfRampBuildable>(InBuildable))
	{
		Ramp->SetSegment(mSeg, mMirrored);
	}
}

void ASurfRampHologram::SetPlacementMaterialState(EHologramMaterialState MaterialState)
{
	Super::SetPlacementMaterialState(MaterialState);
	if (mPreview == nullptr) { return; }
	UMaterialInterface* Mat = MaterialState == EHologramMaterialState::HMS_ERROR
		? static_cast<UMaterialInterface*>(mInvalidPlacementMaterial.Get())
		: static_cast<UMaterialInterface*>(mValidPlacementMaterial.Get());
	mPreview->SetMaterial(0, Mat ? Mat : UMaterial::GetDefaultMaterial(MD_Surface));
}
