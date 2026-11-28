#include "SurfBoosterSubsystem.h"
#include "SurfBoosterBuildable.h"
#include "SurfRampBuildable.h"
#include "SurfRamps.h"
#include "HLMovementAPI.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

using namespace SurfRampGeometry;

bool USurfBoosterSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World != nullptr && World->IsGameWorld();
}

TStatId USurfBoosterSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(USurfBoosterSubsystem, STATGROUP_Tickables);
}

void USurfBoosterSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	ACharacter* Char = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (Char == nullptr || Char->GetCharacterMovement() == nullptr || DeltaTime <= 0.0f) { return; }

	FHitResult Hit;
	const ASurfRampBuildable* Ramp = nullptr;
	const ASurfBoosterBuildable* Booster = nullptr;
	if (HLMovementAPI::GetSurfContact(Char, Hit))
	{
		Ramp = Cast<ASurfRampBuildable>(Hit.GetActor());
		Booster = Ramp ? Ramp->GetBooster() : nullptr;
	}
	if (Booster == nullptr)
	{
		if (mWasBoosting) { UE_LOG(LogSurfRamps, Verbose, TEXT("[Surf] Boost off")); }
		mWasBoosting = false;
		return;
	}

	if (mPathRamp.Get() != Ramp)
	{
		mPathRamp = const_cast<ASurfRampBuildable*>(Ramp);
		mPath = MakeSegmentPath(Ramp->GetWorldSegment());
	}
	// The ramp's direction where we touch it, along the face we touch (so it never pushes into or off it).
	const FVector Forward = NearestFrame(mPath, Hit.ImpactPoint).Forward * (Booster->IsReversed() ? -1.0 : 1.0);
	const FVector Dir = FVector::VectorPlaneProject(Forward, Hit.ImpactNormal).GetSafeNormal();
	if (Dir.IsNearlyZero()) { return; }

	// No cap: always adds speed, however fast you already are; the tier sets how much.
	HLMovementAPI::AddVelocity(Char, Dir * (Booster->GetAcceleration() * DeltaTime));
	if (!mWasBoosting)
	{
		UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Boost on %s (Mk%d, +%.0f cm/s^2): along %.0f"), *Ramp->GetName(), Booster->GetTier(),
			Booster->GetAcceleration(), FVector::DotProduct(Char->GetCharacterMovement()->Velocity, Dir));
	}
	mWasBoosting = true;
}
