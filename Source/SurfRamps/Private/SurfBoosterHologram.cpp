#include "SurfBoosterHologram.h"
#include "SurfBoosterBuildable.h"
#include "SurfRampBuildable.h"
#include "SurfRamps.h"
#include "ProceduralMeshComponent.h"
#include "FGConstructDisqualifier.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstance.h"
#include "EngineUtils.h"

using namespace SurfRampGeometry;

ASurfBoosterHologram::ASurfBoosterHologram()
{
	if (RootComponent == nullptr)
	{
		SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("HologramRoot")));
	}
	mPreview = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BoosterPreview"));
	mPreview->SetupAttachment(RootComponent);
	// Pinned in world space on the targeted ramp (the build gun moves/rotates the hologram actor itself).
	mPreview->SetUsingAbsoluteLocation(true);
	mPreview->SetUsingAbsoluteRotation(true);
	mPreview->SetUsingAbsoluteScale(true);
	ASurfBoosterBuildable::SetupChevronComponent(mPreview);
}

void ASurfBoosterHologram::BeginPlay()
{
	Super::BeginPlay();
	// FG holograms only accept hits on static geometry by default ("buildings are not valid hits"), so
	// aiming at a ramp counted as aiming at nothing and the hologram stayed hidden. A booster is placed
	// on a ramp: make ramps (and boosters, to aim at an existing one) valid hits.
	AddValidHitClass(ASurfRampBuildable::StaticClass());
	AddValidHitClass(ASurfBoosterBuildable::StaticClass());
}

ASurfRampBuildable* ASurfBoosterHologram::RampFromHit(const FHitResult& HitResult)
{
	AActor* Actor = HitResult.GetActor();
	if (ASurfRampBuildable* Ramp = Cast<ASurfRampBuildable>(Actor)) { return Ramp; }
	if (const ASurfBoosterBuildable* Booster = Cast<ASurfBoosterBuildable>(Actor)) { return Booster->GetRamp(); }
	return nullptr;
}

bool ASurfBoosterHologram::TryUpgrade(const FHitResult& HitResult)
{
	// Upgrade mode only for a ramp whose booster is a DIFFERENT tier; everything else (bare ramp, same
	// tier, no ramp) goes through SetHologramLocationAndRotation.
	ASurfRampBuildable* Ramp = RampFromHit(HitResult);
	ASurfBoosterBuildable* Existing = Ramp ? Ramp->GetBooster() : nullptr;
	if (Existing == nullptr || Existing->GetClass() == GetBuildClass())
	{
		mUpgradeTarget.Reset();
		return false;
	}
	if (mUpgradeTarget.Get() != Existing) { mReversed = Existing->IsReversed(); } // keep its direction
	mUpgradeTarget = Existing;
	Target(Ramp);
	return true;
}

AActor* ASurfBoosterHologram::GetUpgradedActor() const
{
	return mUpgradeTarget.Get();
}

void ASurfBoosterHologram::SetHologramLocationAndRotation(const FHitResult& HitResult)
{
	mUpgradeTarget.Reset();
	Target(RampFromHit(HitResult));
}

void ASurfBoosterHologram::OnInvalidHitResult()
{
	Super::OnInvalidHitResult();
	mUpgradeTarget.Reset();
	Target(nullptr);
}

void ASurfBoosterHologram::Target(ASurfRampBuildable* Ramp)
{
	if (Ramp != mTargetRamp.Get())
	{
		UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Booster hologram target: %s%s"), *GetNameSafe(Ramp),
			mUpgradeTarget.IsValid() ? TEXT(" (upgrade)") : TEXT(""));
		if (!mUpgradeTarget.IsValid()) { mReversed = false; } // a new bare ramp
	}
	mTargetRamp = Ramp;
	const ASurfBoosterBuildable* Existing = Ramp ? Ramp->GetBooster() : nullptr;
	mSameTier = Existing != nullptr && Existing->GetClass() == GetBuildClass();
	if (Ramp)
	{
		mTargetRampLocation = Ramp->GetActorLocation();
		SetActorLocationAndRotation(mTargetRampLocation, FRotator::ZeroRotator);
	}
	UpdatePreview();
}

void ASurfBoosterHologram::UpdatePreview()
{
	if (mPreview == nullptr) { return; }
	mPreview->ClearAllMeshSections();
	const ASurfRampBuildable* Ramp = mTargetRamp.Get();
	if (Ramp == nullptr) { return; }
	mPreview->SetWorldLocationAndRotation(Ramp->GetActorLocation(), FRotator::ZeroRotator);
	const FMeshData M = MakeChevronMesh(Ramp->GetShape(), Ramp->GetLocalSegment(), mReversed);
	mPreview->CreateMeshSection_LinearColor(0, M.Vertices, M.Triangles, M.Normals, M.UVs,
		TArray<FLinearColor>(), ASurfRampBuildable::ToProcTangents(M), /*bCreateCollision*/ false);
	SetPlacementMaterialState(GetHologramMaterialState());
}

void ASurfBoosterHologram::Scroll(int32 Delta)
{
	if (Delta == 0 || !mTargetRamp.IsValid()) { return; }
	mReversed = !mReversed;
	UpdatePreview();
}

void ASurfBoosterHologram::ScrollRotate(int32 Delta, int32 Step)
{
	Scroll(Delta);
}

int32 ASurfBoosterHologram::GetBaseCostMultiplier() const
{
	return ASurfBoosterBuildable::CostMultiplierFor(mTargetRamp.Get());
}

void ASurfBoosterHologram::CheckValidPlacement()
{
	// Our own rules only (no Super): a booster lies on a ramp, wherever the ramp is.
	if (!mTargetRamp.IsValid())
	{
		AddConstructDisqualifier(UFGCDInvalidAimLocation::StaticClass());
	}
	else if (mSameTier)
	{
		AddConstructDisqualifier(UFGCDInvalidPlacement::StaticClass());
	}
}

void ASurfBoosterHologram::SerializeConstructMessage(FArchive& Ar, FNetConstructionID Id)
{
	Super::SerializeConstructMessage(Ar, Id);
	Ar << mTargetRampLocation << mReversed;
}

ASurfRampBuildable* ASurfBoosterHologram::ResolveRamp() const
{
	if (ASurfRampBuildable* Ramp = mTargetRamp.Get()) { return Ramp; }
	// Server side of a client's construct: find the ramp again by where it starts.
	ASurfRampBuildable* Best = nullptr;
	double BestDistSq = FMath::Square(5.0);
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ASurfRampBuildable> It(World); It; ++It)
		{
			const double D = FVector::DistSquared(It->GetActorLocation(), mTargetRampLocation);
			if (D < BestDistSq) { BestDistSq = D; Best = *It; }
		}
	}
	return Best;
}

void ASurfBoosterHologram::ConfigureActor(AFGBuildable* InBuildable) const
{
	Super::ConfigureActor(InBuildable);
	if (ASurfBoosterBuildable* Booster = Cast<ASurfBoosterBuildable>(InBuildable))
	{
		ASurfRampBuildable* Ramp = ResolveRamp();
		UE_CLOG(Ramp == nullptr, LogSurfRamps, Warning, TEXT("[Surf] Booster built without a ramp at %s"), *mTargetRampLocation.ToString());
		Booster->SetRamp(Ramp, mReversed);
	}
}

void ASurfBoosterHologram::SetPlacementMaterialState(EHologramMaterialState MaterialState)
{
	Super::SetPlacementMaterialState(MaterialState);
	if (mPreview == nullptr) { return; }
	UMaterialInterface* Mat = MaterialState == EHologramMaterialState::HMS_ERROR
		? static_cast<UMaterialInterface*>(mInvalidPlacementMaterial.Get())
		: static_cast<UMaterialInterface*>(mValidPlacementMaterial.Get());
	mPreview->SetMaterial(0, Mat ? Mat : UMaterial::GetDefaultMaterial(MD_Surface));
	// FG colours holograms from the custom-depth stencil; our procedural preview sets it itself.
	mPreview->SetRenderCustomDepth(true);
	mPreview->SetCustomDepthStencilValue(GetStencilForHologramMaterialState(MaterialState));
}
