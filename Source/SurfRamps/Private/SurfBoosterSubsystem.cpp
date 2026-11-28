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

namespace
{
	// How boosters push, to compare in game (no rebuild needed):
	//  1 = kick (default): a one-off speed boost each time you START touching a booster, like classic surf
	//      boosters. Leaving it (a gap of ~0.1 s, e.g. an air strafe off the face) and touching again kicks again.
	//  0 = continuous: accelerate the whole time you are on it.
	TAutoConsoleVariable<int32> CVarBoostMode(TEXT("Surf.BoostMode"), 1,
		TEXT("Surf boosters: 1 = kick on each new touch (default), 0 = continuous push while touching."));
	TAutoConsoleVariable<float> CVarBoostScale(TEXT("Surf.BoostScale"), 1.0f,
		TEXT("Multiplies every booster's kick / push (tuning)."));
}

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
		// Not touching a booster (HL's contact lingers ~0.1 s, so a real gap re-arms the kick).
		mWasBoosting = false;
		mLastBooster.Reset();
		return;
	}
	// A new touch: we weren't on a booster, or we moved onto a different one.
	const bool bNewTouch = !mWasBoosting || mLastBooster.Get() != Booster;
	mWasBoosting = true;
	mLastBooster = const_cast<ASurfBoosterBuildable*>(Booster);
	const bool bKick = CVarBoostMode.GetValueOnGameThread() != 0;
	if (bKick && !bNewTouch) { return; }

	if (mPathRamp.Get() != Ramp)
	{
		mPathRamp = const_cast<ASurfRampBuildable*>(Ramp);
		mPath = MakeSegmentPath(Ramp->GetWorldSegment());
	}
	// The ramp's direction where we touch it, along the face we touch (so it never pushes into or off it).
	const FVector Forward = NearestFrame(mPath, Hit.ImpactPoint).Forward * (Booster->IsReversed() ? -1.0 : 1.0);
	const FVector Dir = FVector::VectorPlaneProject(Forward, Hit.ImpactNormal).GetSafeNormal();
	if (Dir.IsNearlyZero()) { return; }

	// No cap either way: always adds speed, however fast you already are; the tier sets how much.
	const float Scale = CVarBoostScale.GetValueOnGameThread();
	const float Add = bKick ? Booster->GetKickSpeed() * Scale : Booster->GetAcceleration() * Scale * DeltaTime;
	const float Before = FVector::DotProduct(Char->GetCharacterMovement()->Velocity, Dir);
	HLMovementAPI::AddVelocity(Char, Dir * Add);
	if (bNewTouch)
	{
		UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Boost %s on %s (Mk%d): along %.0f%s"), bKick ? TEXT("kick") : TEXT("push"),
			*Ramp->GetName(), Booster->GetTier(), Before,
			*(bKick ? FString::Printf(TEXT(" -> %.0f"), Before + Add) : FString::Printf(TEXT(", +%.0f cm/s^2"), Booster->GetAcceleration() * Scale)));
	}
}
