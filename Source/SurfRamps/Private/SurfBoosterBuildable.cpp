#include "SurfBoosterBuildable.h"
#include "SurfRampBuildable.h"
#include "SurfBoosterHologram.h"
#include "SurfRamps.h"
#include "ProceduralMeshComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "SurfRamps"

using namespace SurfRampGeometry;

namespace
{
	// Push per tier (cm/s^2), to tune in game. No speed cap: a booster always adds speed, more with each tier.
	constexpr float TierAccel[4] = { 1000.0f, 1600.0f, 2400.0f, 3500.0f };
	// Kick per touch (cm/s), to tune in game: added once each time the player starts touching the booster.
	constexpr float TierKick[4] = { 300.0f, 500.0f, 750.0f, 1000.0f };
	const FLinearColor TierColors[4] = {
		FLinearColor(0.15f, 1.0f, 0.25f),  // Mk1 green
		FLinearColor(0.1f, 0.85f, 1.0f),   // Mk2 cyan
		FLinearColor(1.0f, 0.45f, 0.05f),  // Mk3 orange
		FLinearColor(1.0f, 0.15f, 0.9f),   // Mk4 magenta
	};
	const TCHAR* const ChevronMaterialPath = TEXT("/SurfRamps/Materials/M_SurfBoosterChevron.M_SurfBoosterChevron");

	UMaterialInterface* ChevronBaseMaterial()
	{
		static TWeakObjectPtr<UMaterialInterface> Cached;
		if (!Cached.IsValid())
		{
			UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, ChevronMaterialPath);
			UE_CLOG(M == nullptr, LogSurfRamps, Warning, TEXT("[Surf] Chevron material missing: %s"), ChevronMaterialPath);
			if (M == nullptr) { M = UMaterial::GetDefaultMaterial(MD_Surface); }
			M->AddToRoot(); // only referenced from code
			Cached = M;
		}
		return Cached.Get();
	}
}

ASurfBoosterBuildable::ASurfBoosterBuildable(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	mChevrons = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Chevrons"));
	if (RootComponent)
	{
		mChevrons->SetupAttachment(RootComponent);
	}
	else
	{
		SetRootComponent(mChevrons);
	}
	SetupChevronComponent(mChevrons);
	mAllowColoring = false;
	mAllowPatterning = false;
}

void ASurfBoosterBuildable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASurfBoosterBuildable, mRamp);
	DOREPLIFETIME(ASurfBoosterBuildable, mReversed);
}

void ASurfBoosterBuildable::SetupChevronComponent(UProceduralMeshComponent* Mesh)
{
	if (Mesh == nullptr) { return; }
	Mesh->bUseAsyncCooking = false;
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); // the ramp collides; the booster only draws
	Mesh->SetCastShadow(false);
}

void ASurfBoosterBuildable::ApplyChevronLook(UProceduralMeshComponent* Mesh, const FLinearColor& Color)
{
	if (Mesh == nullptr) { return; }
	UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
	if (MID == nullptr)
	{
		MID = UMaterialInstanceDynamic::Create(ChevronBaseMaterial(), Mesh);
		Mesh->SetMaterial(0, MID);
	}
	MID->SetVectorParameterValue(TEXT("Color"), Color);
}

void ASurfBoosterBuildable::SetRamp(ASurfRampBuildable* Ramp, bool bReversed)
{
	mRamp = Ramp;
	mReversed = bReversed;
	if (HasActorBegunPlay()) { OnRep_Ramp(); }
}

void ASurfBoosterBuildable::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Ramp();
	UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Booster %s (Mk%d) BeginPlay on %s%s"), *GetName(), mTier, *GetNameSafe(mRamp),
		mReversed ? TEXT(", reversed") : TEXT(""));
}

void ASurfBoosterBuildable::EndPlay(const EEndPlayReason::Type Reason)
{
	if (mRamp && mRamp->GetBooster() == this) { mRamp->SetBooster(nullptr); }
	Super::EndPlay(Reason);
}

void ASurfBoosterBuildable::OnRep_Ramp()
{
	if (mRamp) { mRamp->SetBooster(this); }
	RebuildChevrons();
}

void ASurfBoosterBuildable::RebuildChevrons()
{
	if (mChevrons == nullptr) { return; }
	mChevrons->ClearAllMeshSections();
	if (mRamp == nullptr) { return; }
	// The booster sits where the ramp does (identity rotation, like the ramp), so the ramp's local segment
	// is ours too; keep it exact even if something moved us.
	if (!GetActorLocation().Equals(mRamp->GetActorLocation(), 0.1))
	{
		SetActorLocation(mRamp->GetActorLocation());
	}
	const FMeshData M = MakeChevronMesh(mRamp->GetShape(), mRamp->GetLocalSegment(), mReversed);
	mChevrons->CreateMeshSection_LinearColor(0, M.Vertices, M.Triangles, M.Normals, M.UVs,
		TArray<FLinearColor>(), ASurfRampBuildable::ToProcTangents(M), /*bCreateCollision*/ false);
	ApplyChevronLook(mChevrons, GetTierColor());
}

float ASurfBoosterBuildable::GetAcceleration() const { return TierAccel[FMath::Clamp(mTier, 1, 4) - 1]; }
float ASurfBoosterBuildable::GetKickSpeed() const { return TierKick[FMath::Clamp(mTier, 1, 4) - 1]; }
FLinearColor ASurfBoosterBuildable::GetTierColor() const { return TierColors[FMath::Clamp(mTier, 1, 4) - 1]; }

int32 ASurfBoosterBuildable::CostMultiplierFor(const ASurfRampBuildable* Ramp)
{
	if (Ramp == nullptr) { return 1; }
	return FMath::Max(1, FMath::CeilToInt(SegmentLength(Ramp->GetLocalSegment()) / 100.0f));
}

int32 ASurfBoosterBuildable::GetDismantleRefundReturnsMultiplier() const
{
	return CostMultiplierFor(mRamp);
}

#define SURF_BOOSTER_TIER(Class, Tier, Name) \
	Class::Class(const FObjectInitializer& OI) : Super(OI) \
	{ \
		mTier = Tier; \
		mDisplayName = Name; \
		mDescription = LOCTEXT("BoosterDesc", "Lay it over a surf ramp: pushes surfers along the ramp, faster with each tier. Scroll to reverse the direction."); \
		mHologramClass = ASurfBoosterHologram::StaticClass(); \
	}

SURF_BOOSTER_TIER(ASurfBooster_Mk1, 1, LOCTEXT("BoostMk1", "Surf Booster Mk.1"))
SURF_BOOSTER_TIER(ASurfBooster_Mk2, 2, LOCTEXT("BoostMk2", "Surf Booster Mk.2"))
SURF_BOOSTER_TIER(ASurfBooster_Mk3, 3, LOCTEXT("BoostMk3", "Surf Booster Mk.3"))
SURF_BOOSTER_TIER(ASurfBooster_Mk4, 4, LOCTEXT("BoostMk4", "Surf Booster Mk.4"))

#undef SURF_BOOSTER_TIER
#undef LOCTEXT_NAMESPACE
