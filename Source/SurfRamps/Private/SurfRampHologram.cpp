#include "SurfRampHologram.h"
#include "SurfRamps.h"
#include "SurfRampBuildable.h"
#include "ProceduralMeshComponent.h"
#include "FGConstructDisqualifier.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "EngineUtils.h"
#include "Hologram/HologramHelpers.h"
#include "SurfBoosterBuildable.h"

using namespace SurfRampGeometry;

namespace
{
	constexpr float SnapRadius = 300.0f;        // cm: aim this close to an open ramp end to extend it
	constexpr float MaxReach = 6000.0f;         // cm: height-step aim clamp (= max segment chord)
	constexpr float YawStep = 15.0f;            // deg per wheel notch (start or end direction)
	constexpr float NoFloor = -1.0e9f;          // "no minimum height" (clicked a wall, not a floor)
	constexpr double ChainRespawnWindow = 1.0;  // s: a hologram spawned this soon after a build continues from it

	// The end of the last segment this client built, so a hologram the build gun re-spawns right
	// after constructing keeps chaining. Client/local only, like the hologram itself.
	TOptional<FSegmentEnd> GLastBuiltEnd;
	bool   GLastBuiltMirrored = false;
	double GLastBuiltTime = -1000.0;

	// A segment may be at most 60 m (ValidateSegment): the drawn end stops there instead of the whole
	// preview turning invalid when the aim runs further.
	FVector ClampReach(const FVector& P0, const FVector& P1)
	{
		return P0 + (P1 - P0).GetClampedToMaxSize(5990.0);
	}

	// FG's hologram material draws a pattern from the mesh UVs; the ramp's trim-sheet UVs repeat every few
	// metres and showed as big diagonal stripes. The hologram needs no texture: one constant UV.
	FMeshData HologramMesh(FMeshData Mesh)
	{
		for (FVector2D& UV : Mesh.UVs) { UV = FVector2D(0.5, 0.5); }
		return Mesh;
	}

	FVector Flat(const FVector& V)
	{
		return FVector(V.X, V.Y, 0.0f).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	}

	// Horizontal direction along a wall, oriented with the view.
	FVector AlongWall(const FVector& WallNormal, const FVector& ViewFlat)
	{
		FVector Along = FVector::CrossProduct(WallNormal, FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, ViewFlat);
		return (Along | ViewFlat) < 0.0 ? -Along : Along;
	}
}

ASurfRampHologram::ASurfRampHologram()
{
	if (RootComponent == nullptr)
	{
		SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("HologramRoot")));
	}
	mPreview = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RampPreview"));
	mPreview->SetupAttachment(RootComponent);
	// The build gun rotates/snaps the hologram actor on its own; the preview is pinned in world space
	// (we place it every update) so it can't drift from the aim.
	mPreview->SetUsingAbsoluteLocation(true);
	mPreview->SetUsingAbsoluteRotation(true);
	mPreview->SetUsingAbsoluteScale(true);
	ASurfRampBuildable::SetupRampMeshComponent(mPreview, /*bCollision*/ false);
	mPreview->SetCastShadow(false);
}

void ASurfRampHologram::BeginPlay()
{
	Super::BeginPlay();
	// FG holograms only accept hits on some building types by default; aiming at an FG wall counted as
	// aiming at nothing and hid the preview. Ramps start on (and end at) any building surface.
	AddValidHitClass(AFGBuildable::StaticClass());
	UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Hologram %s BeginPlay (material set %s, recipe %s)"), *GetName(),
		*GetNameSafe(mCustomizationData.MaterialDesc), *GetNameSafe(GetRecipe()));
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
	// While drawing, the segment's own side (it may be flipped); before that, the chosen side.
	Shape.bMirrored = (mStep == EStep::EndPos || mStep == EStep::EndHeight) ? mSegMirrored : mMirrored;
	return Shape;
}

bool ASurfRampHologram::IsValidHitResult(const FHitResult& HitResult) const
{
	// Keep FG's contract: only real hits are "valid" (the build gun feeds valid hits into its own
	// snapping/lightweight-instance code; claiming a miss was valid crashed it). Aiming at nothing
	// during the height steps is handled in OnInvalidHitResult.
	return Super::IsValidHitResult(HitResult);
}

void ASurfRampHologram::OnInvalidHitResult()
{
	if (mStep == EStep::Start)
	{
		// Aiming past a ramp's end (at the sky) should still snap to it, like pipe/belt connections.
		FVector ViewLoc, ViewDir;
		FSegmentEnd SnapEnd;
		bool bSnapMirrored = false;
		if (GetView(ViewLoc, ViewDir) && FindSnapEnd(ViewLoc, ViewDir, FHitResult(), SnapEnd, bSnapMirrored))
		{
			SetActorHiddenInGame(false);
			mAimInvalid = false;
			ShowSnap(SnapEnd, bSnapMirrored);
			return;
		}
		mSnapCandidate.Reset();
		Super::OnInvalidHitResult(); // nothing to start from: FG hides the hologram as usual
		return;
	}
	// Mid-placement, aiming at the sky is normal (height steps follow the view): stay visible.
	SetActorHiddenInGame(false);
	UpdateFromAim(FHitResult());
}

bool ASurfRampHologram::GetView(FVector& OutLoc, FVector& OutDir) const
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
	return false;
}

void ASurfRampHologram::ChainFrom(const FSegmentEnd& End, bool bMirrored)
{
	mEndSnap.Reset();
	mChain = End;
	mMirrored = bMirrored;
	mWallNormal = FVector::ZeroVector;
	mEndYaw = 0.0f; // each new segment's end starts on the smooth arc
	mAimInvalid = true;
	mStep = EStep::EndPos;
}

FVector ASurfRampHologram::StartDir() const
{
	if (!mWallNormal.IsZero())
	{
		const FVector Along = AlongWall(mWallNormal, mStartView);
		return mWallReverse ? -Along : Along; // along the wall, so the flat back stays flush
	}
	return mStartView.RotateAngleAxis(mStartYaw, FVector::UpVector);
}

bool ASurfRampHologram::FindSnapEnd(const FVector& ViewLoc, const FVector& ViewDir, const FHitResult& Hit,
	FSegmentEnd& OutEnd, bool& bOutMirrored, const FVector* ExcludeNear) const
{
	UWorld* World = GetWorld();
	if (World == nullptr) { return false; }

	struct FEndInfo { const ASurfRampBuildable* Ramp; FSegmentEnd End; bool bIsEnd; };
	TArray<FEndInfo, TInlineAllocator<64>> Ends;
	for (TActorIterator<ASurfRampBuildable> It(World); It; ++It)
	{
		Ends.Add({ *It, It->GetOpenEnd(true), true });
		Ends.Add({ *It, It->GetOpenEnd(false), false });
	}

	float Best = TNumericLimits<float>::Max();
	for (int32 i = 0; i < Ends.Num(); ++i)
	{
		const FEndInfo& E = Ends[i];
		// Never snap to the ramp(s) the segment being drawn starts from: joining a ramp's own other end
		// would need far more than a quarter turn.
		if (ExcludeNear)
		{
			bool bOwnRamp = false;
			for (const FEndInfo& O : Ends)
			{
				bOwnRamp |= O.Ramp == E.Ramp && FVector::DistSquared(O.End.Location, *ExcludeNear) < 25.0f;
			}
			if (bOwnRamp) { continue; }
		}
		// An end joined to another ramp's end isn't open.
		bool bJoined = false;
		for (int32 j = 0; j < Ends.Num() && !bJoined; ++j)
		{
			bJoined = j != i && Ends[j].Ramp != E.Ramp && FVector::DistSquared(Ends[j].End.Location, E.End.Location) < 25.0f;
		}
		if (bJoined) { continue; }

		// Aim at the middle of the end face, not its base; bigger ramps get a bigger snap zone.
		const float Height = E.Ramp->GetProfileHeight();
		const FVector Center = E.End.Location + E.End.UpNoRoll * (Height * 0.4f);
		const float Radius = FMath::Max(SnapRadius, Height * 0.6f);
		float Score = RayPointDistance(Center, ViewLoc, ViewDir, MaxReach);
		// Hitting this ramp near the end also counts (aiming at the end face / the last stretch).
		if (Hit.bBlockingHit && Hit.GetActor() == E.Ramp && FVector::Dist(Hit.ImpactPoint, Center) <= Radius + Height)
		{
			Score = FMath::Min(Score, Radius * 0.5f);
		}
		if (Score <= Radius && Score < Best)
		{
			Best = Score;
			OutEnd = E.End;
			// Extending from the START runs the other way, so a one-sided face must flip to stay put.
			bOutMirrored = E.Ramp->IsMirrored() != !E.bIsEnd;
		}
	}
	return Best < TNumericLimits<float>::Max();
}

void ASurfRampHologram::ShowSnap(const FSegmentEnd& End, bool bMirrored)
{
	mSnapCandidate = End;
	mSnapMirrored = bMirrored;
	const bool bSavedMirrored = mMirrored;
	mMirrored = bMirrored; // preview the stub with the face on the side it will have
	SetActorLocationAndRotation(End.Location, FRotator::ZeroRotator);
	ShowMarker(End.Location, End.Tangent, End.UpNoRoll);
	mMirrored = bSavedMirrored;
}

bool ASurfRampHologram::IsModifierDown() const
{
	if (const APawn* Pawn = GetConstructionInstigator())
	{
		if (const APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			return PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl);
		}
	}
	return false;
}

FVector ASurfRampHologram::AimHeight(const FVector& Base, float MinZ, const FVector& ViewLoc, const FVector& ViewDir) const
{
	// Vertical plane through Base facing the camera: looking up/down moves the point up/down.
	const FVector P = AimOnPlane(ViewLoc, ViewDir, Base, Flat(ViewDir), MaxReach);
	return FVector(Base.X, Base.Y, FMath::Max<double>(P.Z, MinZ));
}

void ASurfRampHologram::RebuildSegment(const FVector& P1)
{
	// Joining another ramp's open end: end exactly there, arriving heading into it.
	if (mEndSnap.IsSet())
	{
		const FVector P0 = mChain.IsSet() ? mChain->Location : mStart;
		FVector T0 = mChain.IsSet() ? mChain->Tangent : StartDir();
		const bool bFlip = !mChain.IsSet() && FVector::DotProduct(mEndSnap->Location - P0, T0) < 0.0;
		if (bFlip) { T0 = -T0; }
		mSeg = FSegment();
		mSeg.P0 = P0;
		mSeg.T0 = T0;
		mSeg.P1 = mEndSnap->Location;
		mSeg.T1 = -mEndSnap->Tangent;
		mSeg.StartUp = mChain.IsSet() ? mChain->UpNoRoll : MakeFreshStartUp(T0, mStartView);
		mSeg.Roll0Deg = mChain.IsSet() ? mChain->RollDeg : 0.0f;
		mSegMirrored = mChain.IsSet() ? mMirrored : (mMirrored != bFlip);
		mError = ValidateSegment(mSeg);
		return;
	}
	if (mChain.IsSet())
	{
		// Steep ends snap into the vertical plane of the start direction (no twisting climbs).
		const FVector P1c = ConstrainSteepEnd(mChain->Location, mChain->Tangent, ClampReach(mChain->Location, P1), mChain->UpNoRoll);
		mSeg = ChainSegment(mChain.GetValue(), P1c, 0.0f); // leaves in the direction the previous one ended
		mSegMirrored = mMirrored;
	}
	else
	{
		// A fresh ramp leaves its start in the chosen start direction and curves to the end. Pulling
		// the end to the other side of the start flips the direction (no restart needed); a one-sided
		// face keeps the side the player chose with the wheel.
		FVector T0 = StartDir();
		const bool bFlip = FVector::DotProduct(P1 - mStart, T0) < 0.0;
		if (bFlip) { T0 = -T0; }
		const FVector P1c = ConstrainSteepEnd(mStart, T0, ClampReach(mStart, P1)); // steep ends: no twisting climbs
		mSeg = FSegment();
		mSeg.P0 = mStart;
		mSeg.T0 = T0;
		mSeg.P1 = P1c;
		mSeg.T1 = ArcEndTangent(mStart, T0, P1c);
		if (!mWallNormal.IsZero())
		{
			const FWallStart W = MakeWallStart(mWallNormal, T0);
			mSeg.StartUp = W.StartUp;
			mSegMirrored = W.bMirrored; // a one-sided wall ramp's flat back goes on the wall
		}
		else
		{
			mSeg.StartUp = MakeFreshStartUp(T0, mStartView);
			mSegMirrored = mMirrored != bFlip;
		}
	}
	// The wheel turns the direction the ramp is heading at its end (about the vertical).
	if (!mStraight) { mSeg.T1 = mSeg.T1.RotateAngleAxis(mEndYaw, FVector::UpVector); } // straight: the end stays on the line
	mError = ValidateSegment(mSeg);
}

void ASurfRampHologram::UpdatePreview(bool bShowSegment)
{
	if (mPreview == nullptr) { return; }
	mPreview->ClearAllMeshSections();
	if (!bShowSegment) { return; }
	// Preview is pinned in world space at P0 (absolute transform), independent of the actor.
	mPreview->SetWorldLocationAndRotation(mSeg.P0, FRotator::ZeroRotator);
	FSegment Local = mSeg;
	Local.P0 -= mSeg.P0;
	Local.P1 -= mSeg.P0;
	const FMeshData Mesh = HologramMesh(MakeRampVisualMesh(GetShape(), Local));
	mPreview->CreateMeshSection_LinearColor(0, Mesh.Vertices, Mesh.Triangles, Mesh.Normals, Mesh.UVs,
		TArray<FLinearColor>(), ASurfRampBuildable::ToProcTangents(Mesh), /*bCreateCollision*/ false);
	SetPlacementMaterialState(GetHologramMaterialState());
}

void ASurfRampHologram::ShowMarker(const FVector& At, const FVector& Dir, const FVector& Up)
{
	if (mPreview == nullptr) { return; }
	// A 2 m stub of the actual ramp shape at At (preview pinned in world space there).
	FSegment Stub;
	Stub.T0 = Dir.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	Stub.P1 = Stub.T0 * 200.0f;
	Stub.T1 = Stub.T0;
	Stub.StartUp = Up;
	mPreview->SetWorldLocationAndRotation(At, FRotator::ZeroRotator);
	mPreview->ClearAllMeshSections();
	const FMeshData Mesh = HologramMesh(MakeRampVisualMesh(GetShape(), Stub));
	mPreview->CreateMeshSection_LinearColor(0, Mesh.Vertices, Mesh.Triangles, Mesh.Normals, Mesh.UVs,
		TArray<FLinearColor>(), ASurfRampBuildable::ToProcTangents(Mesh), /*bCreateCollision*/ false);
	SetPlacementMaterialState(GetHologramMaterialState());
}

void ASurfRampHologram::SetHologramLocationAndRotation(const FHitResult& HitResult)
{
	UpdateFromAim(HitResult);
}

void ASurfRampHologram::UpdateFromAim(const FHitResult& HitResult)
{
	if (mPendingChain.IsSet())
	{
		ChainFrom(mPendingChain->Key, mPendingChain->Value);
		mPendingChain.Reset();
	}
	if (mStopAfterBuild)
	{
		// The last segment joined another ramp: that end isn't open, so start a fresh ramp next.
		mStopAfterBuild = false;
		mEndSnap.Reset();
		mChain.Reset();
		mStep = EStep::Start;
		UpdatePreview(false);
	}

	FVector ViewLoc, ViewDir;
	if (!GetView(ViewLoc, ViewDir)) { return; }
	const FVector ViewFlat = Flat(ViewDir);

	switch (mStep)
	{
	case EStep::Start:
	{
		mSnapCandidate.Reset();
		mWallNormal = FVector::ZeroVector;
		mAimInvalid = !HitResult.bBlockingHit;
		if (mAimInvalid) { UpdatePreview(false); break; }

		{
			FSegmentEnd SnapEnd;
			bool bSnapMirrored = false;
			if (FindSnapEnd(ViewLoc, ViewDir, HitResult, SnapEnd, bSnapMirrored))
			{
				ShowSnap(SnapEnd, bSnapMirrored);
				break;
			}
		}
		mStart = HitResult.ImpactPoint;
		mStartView = ViewFlat;
		mStartMinZ = HitResult.ImpactNormal.Z > 0.3f ? HitResult.ImpactPoint.Z : NoFloor;
		if (FMath::Abs(HitResult.ImpactNormal.Z) <= 0.3f)
		{
			mWallNormal = HitResult.ImpactNormal.GetSafeNormal();
			SnapStartToWallGrid(HitResult); // on a building's wall: its 1 m grid (Ctrl: free)
			mStart += mWallNormal * 1.0f; // 1 cm off the wall
		}
		else
		{
			AlignStartToBuilding(HitResult, ViewFlat); // on a foundation: its grid and axes (Ctrl: free)
		}
		SetActorLocationAndRotation(mStart, FRotator::ZeroRotator);
		[[fallthrough]];
	}
	case EStep::StartHeight:
	{
		if (mStep == EStep::StartHeight)
		{
			mStart = AimHeight(mStart, mStartMinZ, ViewLoc, ViewDir);
			SetActorLocationAndRotation(mStart, FRotator::ZeroRotator);
		}
		// The marker points the way the ramp will leave its start (wheel turns it).
		const FVector Dir = StartDir();
		if (!mWallNormal.IsZero())
		{
			const FWallStart W = MakeWallStart(mWallNormal, Dir);
			mMirrored = W.bMirrored;
			ShowMarker(mStart, Dir, W.StartUp);
		}
		else
		{
			ShowMarker(mStart, Dir, MakeFreshStartUp(Dir, mStartView));
		}
		break;
	}
	case EStep::EndPos:
	{
		// Ctrl: the end rides the line straight out of the start face (no snapping, height follows the line).
		mStraight = IsModifierDown();
		if (mStraight)
		{
			mEndSnap.Reset();
			mAimInvalid = false;
			RebuildSegment(StraightLineEnd(ViewLoc, ViewDir));
			SetActorLocationAndRotation(mSeg.P0, FRotator::ZeroRotator);
			UpdatePreview(true);
			break;
		}
		// Aiming near another ramp's open end joins onto it (like the start snap).
		{
			const FVector Self = mChain.IsSet() ? mChain->Location : mStart;
			FSegmentEnd SnapEnd;
			bool bIgnored = false;
			if (FindSnapEnd(ViewLoc, ViewDir, HitResult, SnapEnd, bIgnored, &Self))
			{
				mEndSnap = SnapEnd;
				mAimInvalid = false;
				RebuildSegment(SnapEnd.Location);
				SetActorLocationAndRotation(mSeg.P0, FRotator::ZeroRotator);
				UpdatePreview(true);
				break;
			}
			mEndSnap.Reset();
		}
		// Click a surface to set where the end is; keep the last preview while aiming at nothing.
		mAimInvalid = !HitResult.bBlockingHit;
		if (mAimInvalid) { break; }
		mEndBase = HitResult.ImpactPoint;
		mEndMinZ = HitResult.ImpactNormal.Z > 0.3f ? HitResult.ImpactPoint.Z : NoFloor;
		RebuildSegment(mEndBase);
		SetActorLocationAndRotation(mSeg.P0, FRotator::ZeroRotator);
		UpdatePreview(true);
		break;
	}
	case EStep::EndHeight:
	{
		mStraight = IsModifierDown();
		RebuildSegment(mStraight ? StraightLineEnd(ViewLoc, ViewDir) : AimHeight(mEndBase, mEndMinZ, ViewLoc, ViewDir));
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
		if (mAimInvalid) { return false; }
		mChain.Reset();
		mEndYaw = 0.0f;
		mStep = EStep::StartHeight;
		return false;
	case EStep::StartHeight:
		mAimInvalid = true;
		mStep = EStep::EndPos;
		return false;
	case EStep::EndPos:
		if (mEndSnap.IsSet())
		{
			// Joined onto another ramp: build right away (no height step) and stop chaining there.
			if (mError != ESegmentError::None) { return false; }
			GLastBuiltEnd.Reset();
			mStopAfterBuild = true;
			return true;
		}
		if (mStraight)
		{
			// Straight: the line already fixes the height, so this click builds.
			if (mError != ESegmentError::None) { return false; }
			CommitSegment();
			return true;
		}
		if (mAimInvalid) { return false; }
		mStep = EStep::EndHeight;
		return false;
	case EStep::EndHeight:
		if (mError != ESegmentError::None) { return false; }
		CommitSegment();
		return true;
	}
	return false;
}

void ASurfRampHologram::CommitSegment()
{
	const FSegmentEnd Built = GetSegmentEnd(mSeg);
	GLastBuiltEnd = Built;
	GLastBuiltMirrored = mSegMirrored;
	GLastBuiltTime = FPlatformTime::Seconds();
	// Don't touch mSeg now: FG serializes/constructs from it after we return. Continue next update.
	mPendingChain = TPair<FSegmentEnd, bool>(Built, mSegMirrored);
}

FVector ASurfRampHologram::StraightLineEnd(const FVector& ViewLoc, const FVector& ViewDir) const
{
	// The line through the centre of the start face, along the way the ramp leaves it: a chained ramp's
	// end tangent (pitch and all), or a fresh ramp's start heading. Measured from the face centre so the
	// line runs where the player sees it; the segment itself runs from the start point, parallel.
	const bool bChain = mChain.IsSet();
	const FVector Origin = bChain ? mChain->Location : mStart;
	const FVector Dir = (bChain ? mChain->Tangent : StartDir()).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Up = bChain ? mChain->UpNoRoll : MakeFreshStartUp(Dir, mStartView);
	const FVector Centre = Origin + Up * (GetShape().Height * 0.4f);
	const float Current = FVector::DotProduct(mSeg.P1 - Origin, Dir); // keep the end where it was if looking along the line
	float T = LineAimParam(Centre, Dir, ViewLoc, ViewDir, Current);
	// A chained ramp only continues forward; a fresh ramp may run either way (pulling back flips it).
	const float MinT = 200.0f; // the shortest segment
	T = bChain ? FMath::Max(T, MinT) : (FMath::Abs(T) < MinT ? (T < 0.0f ? -MinT : MinT) : T);
	return Origin + Dir * T; // ClampReach in RebuildSegment caps it at the 60 m limit
}

void ASurfRampHologram::AlignStartToBuilding(const FHitResult& HitResult, const FVector& ViewFlat)
{
	// Only the flat top of a building, and never on Ctrl (FG's "place without snapping").
	AFGBuildable* Building = Cast<AFGBuildable>(HitResult.GetActor());
	if (Building == nullptr || IsModifierDown() || HitResult.ImpactNormal.Z < 0.7f) { return; }
	if (Building->IsA<ASurfRampBuildable>() || Building->IsA<ASurfBoosterBuildable>()) { return; } // ramps snap by their ends
	FVector Snapped = mStart;
	FHologramHelpers::SnapToFloor(Building, 100.0f, false, Snapped); // FG's 1 m building grid, as machines use
	static bool bLogged = false;
	if (!bLogged)
	{
		bLogged = true;
		UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Start grid snap on %s: %s -> %s"), *Building->GetName(), *mStart.ToString(), *Snapped.ToString());
	}
	// Trust the snap only if it stayed near the click (on this building's top).
	if (FVector::DistXY(Snapped, mStart) <= 100.0f && FMath::Abs(Snapped.Z - mStart.Z) <= 50.0f)
	{
		mStart = Snapped;
		mStartMinZ = mStart.Z;
	}
	const FRotator Rot = Building->GetActorRotation();
	mStartView = NearestAxis(FRotationMatrix(Rot).GetUnitAxis(EAxis::X), FRotationMatrix(Rot).GetUnitAxis(EAxis::Y), ViewFlat);
}

void ASurfRampHologram::Scroll(int32 Delta)
{
	// The build gun has a single wheel input. It turns the ramp's direction like rotating a normal
	// building: before drawing, the start direction (wall starts: which way along the wall); while
	// drawing, the direction at the end. Ctrl+wheel before drawing flips a one-sided ramp's face.
	if (Delta == 0) { return; }
	if (mStep == EStep::EndPos || mStep == EStep::EndHeight)
	{
		mEndYaw += Delta * YawStep;
		return;
	}
	if (IsModifierDown())
	{
		if (GetShape().bOneSided && mWallNormal.IsZero()) { mMirrored = !mMirrored; }
		return;
	}
	if (!mWallNormal.IsZero())
	{
		mWallReverse = !mWallReverse;
	}
	else
	{
		mStartYaw += Delta * YawStep;
	}
}

void ASurfRampHologram::ScrollRotate(int32 Delta, int32 Step)
{
	Scroll(Delta); // whichever of the two FG routes the wheel to, behave the same
}

bool ASurfRampHologram::IsChanged() const
{
	return mStep != EStep::Start;
}

bool ASurfRampHologram::HandleReset()
{
	// Any reset ends an automatic chain and forgets the "just built" end.
	GLastBuiltEnd.Reset();
	mPendingChain.Reset();
	switch (mStep)
	{
	case EStep::EndHeight:
		mStep = EStep::EndPos;
		return true;
	case EStep::EndPos:
		if (mChain.IsSet())
		{
			mChain.Reset(); // stop chaining: back to picking a fresh start
			mStep = EStep::Start;
		}
		else
		{
			mStep = EStep::StartHeight;
		}
		UpdatePreview(false);
		return true;
	case EStep::StartHeight:
		mStep = EStep::Start;
		return true;
	case EStep::Start:
		return false;
	}
	return false;
}

int32 ASurfRampHologram::GetBaseCostMultiplier() const
{
	if (mStep != EStep::EndPos && mStep != EStep::EndHeight) { return 1; }
	return CostUnits(SegmentLength(mSeg), GetShape().Height); // same formula as the dismantle refund
}

void ASurfRampHologram::SerializeConstructMessage(FArchive& Ar, FNetConstructionID Id)
{
	Super::SerializeConstructMessage(Ar, Id);
	Ar << mSeg.P0 << mSeg.T0 << mSeg.P1 << mSeg.T1 << mSeg.StartUp << mSeg.Roll0Deg << mSeg.Roll1Deg << mSegMirrored;
	if (Ar.IsLoading())
	{
		// Server side: the segment arrives from the client; re-validate it before constructing.
		mStep = EStep::EndHeight;
		mAimInvalid = false;
		mError = ValidateSegment(mSeg);
	}
}

void ASurfRampHologram::CheckValidPlacement()
{
	// Only our own rules (no Super): ramps float and may pass through terrain, poles, rocks and
	// buildings by design, so FG's generic placement checks only produced unexplained refusals.
	// Cost/affordability is checked separately by FG.
	int32 Reason = 0; // logged when it changes, so refusals show up in FactoryGame.log
	if ((mStep == EStep::Start || mStep == EStep::EndPos) && mAimInvalid)
	{
		AddConstructDisqualifier(UFGCDInvalidAimLocation::StaticClass());
		Reason = 1;
	}
	else if (mStep == EStep::EndHeight && mError != ESegmentError::None)
	{
		AddConstructDisqualifier(UFGCDInvalidPlacement::StaticClass());
		Reason = 10 + static_cast<int32>(mError);
	}
	if (Reason != mLastRefusal)
	{
		mLastRefusal = Reason;
		static const TCHAR* Names[] = { TEXT("ok"), TEXT("nothing under the aim") };
		const TCHAR* Text = Reason == 0 ? Names[0] : Reason == 1 ? Names[1]
			: mError == ESegmentError::TooShort ? TEXT("segment too short (< 2 m)")
			: mError == ESegmentError::TooLong ? TEXT("segment too long (> 60 m)")
			: mError == ESegmentError::PastVertical ? TEXT("curves past vertical -- chain a second segment")
			: TEXT("end is behind the start");
		UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Placement: %s (chord %.0f cm)"), Text, (mSeg.P1 - mSeg.P0).Size());
	}
}

void ASurfRampHologram::ConfigureActor(AFGBuildable* InBuildable) const
{
	Super::ConfigureActor(InBuildable);
	if (ASurfRampBuildable* Ramp = Cast<ASurfRampBuildable>(InBuildable))
	{
		Ramp->SetSegment(mSeg, mSegMirrored);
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
	// FG colours holograms in post-process from the custom-depth stencil (valid / invalid / ...); our
	// procedural preview isn't one of the meshes FG set up, so give it the stencil itself.
	mPreview->SetRenderCustomDepth(true);
	mPreview->SetCustomDepthStencilValue(GetStencilForHologramMaterialState(MaterialState));
	static bool bLogged = false;
	if (!bLogged)
	{
		bLogged = true;
		UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Hologram materials: valid %s, invalid %s, stencil %d"), *GetNameSafe(mValidPlacementMaterial),
			*GetNameSafe(mInvalidPlacementMaterial), int32(GetStencilForHologramMaterialState(MaterialState)));
	}
}

void ASurfRampHologram::SnapStartToWallGrid(const FHitResult& HitResult)
{
	// Like floors: on a building (not ramps/boosters), the start snaps to its 1 m grid, here in the wall's
	// plane (across and up), so ramps line up with what's mounted on the wall. Ctrl places freely.
	AFGBuildable* Building = Cast<AFGBuildable>(HitResult.GetActor());
	if (Building == nullptr || IsModifierDown()) { return; }
	if (Building->IsA<ASurfRampBuildable>() || Building->IsA<ASurfBoosterBuildable>()) { return; }
	const FVector Snapped = SnapToFaceGrid(Building->GetActorTransform(), mStart, mWallNormal, 100.0f);
	if (FVector::Dist(Snapped, mStart) <= 100.0f) // stayed near the click (on this face)
	{
		mStart = Snapped;
	}
}
