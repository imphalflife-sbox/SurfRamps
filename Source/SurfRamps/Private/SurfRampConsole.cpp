#include "SurfRampConsole.h"
#include "SurfRamps.h"
#include "SurfRampGeometry.h"
#include "SurfRampTestActor.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "CollisionQueryParams.h"
#include "Misc/OutputDevice.h"

namespace
{
	using namespace SurfRampGeometry;

	// key=value argument lookup (case-insensitive), falling back to Default.
	float ArgFloat(const TArray<FString>& Args, const TCHAR* Key, float Default)
	{
		const FString Prefix = FString(Key) + TEXT("=");
		for (const FString& A : Args)
		{
			if (A.StartsWith(Prefix, ESearchCase::IgnoreCase))
			{
				return FCString::Atof(*A.Mid(Prefix.Len()));
			}
		}
		return Default;
	}

	FString ArgString(const TArray<FString>& Args, const TCHAR* Key, const TCHAR* Default)
	{
		const FString Prefix = FString(Key) + TEXT("=");
		for (const FString& A : Args)
		{
			if (A.StartsWith(Prefix, ESearchCase::IgnoreCase))
			{
				return A.Mid(Prefix.Len()).ToLower();
			}
		}
		return FString(Default);
	}

	void PrintUsage(FOutputDevice& Ar)
	{
		Ar.Log(TEXT("Surf.SpawnTestRamp <prism|half|curve|chain|wall|landing> [key=value ...]  (lengths in cm, angles in degrees)"));
		Ar.Log(TEXT("  common:  angle=55 (face angle)  height=600  elev=0 (raise above aim point)  nowalk=0 (1 = never walkable)"));
		Ar.Log(TEXT("  prism:   length=6000 pitch=0 (downhill along the ramp) bank=0"));
		Ar.Log(TEXT("  half:    one-sided ramp. length=6000 pitch=0 mirror=0 (1 = face on the other side)"));
		Ar.Log(TEXT("  curve:   turnradius=3000 turn=90 (negative = left) bank=0"));
		Ar.Log(TEXT("  chain:   3 SEPARATE joined segments: straight 20 m, 90-deg right turn, bend up to vertical. profile=two|one capjoins=1 (0 = no caps at joins)"));
		Ar.Log(TEXT("  wall:    aim at a wall; ramp runs along it. length=4000 dir=right|left profile=one|two"));
		Ar.Log(TEXT("  landing: (old test shape) length=6000 pitch=0 radius=800 apron=800 thick=50"));
		Ar.Log(TEXT("Ramps start at the point you aim at (or 20 m ahead) and run away from you. Surf.ClearTestRamps removes them."));
	}

	// One test-ramp actor = one mesh, the way one buildable will be one segment.
	struct FPiece
	{
		FProfile Profile;
		TArray<FRampFrame> Path;
		bool bCapStart = true;
		bool bCapEnd = true;
	};

	int32 SpawnPieces(UWorld* World, const FTransform& Xform, const TArray<FPiece>& Pieces, bool bNoWalk, FOutputDevice& Ar)
	{
		int32 Tris = 0;
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (const FPiece& P : Pieces)
		{
			ASurfRampTestActor* Ramp = World->SpawnActor<ASurfRampTestActor>(ASurfRampTestActor::StaticClass(), Xform, SpawnParams);
			if (Ramp == nullptr)
			{
				Ar.Log(TEXT("[Surf] Spawn failed."));
				continue;
			}
			Ramp->BuildRamp(Sweep(P.Profile, P.Path, P.bCapStart, P.bCapEnd), bNoWalk);
			Tris += Ramp->GetTriangleCount();
		}
		return Tris;
	}

	FVector RightOf(const FSegmentEnd& E) { return FVector::CrossProduct(E.UpNoRoll, E.Tangent); }

	void SpawnTestRamp(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (World == nullptr || Args.Num() == 0)
		{
			PrintUsage(Ar);
			return;
		}
		APlayerController* PC = World->GetFirstPlayerController();
		if (PC == nullptr)
		{
			Ar.Log(TEXT("[Surf] No local player controller."));
			return;
		}

		const FString Shape = Args[0].ToLower();
		const float Angle  = ArgFloat(Args, TEXT("angle"), 55.0f);
		const float Height = ArgFloat(Args, TEXT("height"), 600.0f);
		const float Elev   = ArgFloat(Args, TEXT("elev"), 0.0f);
		const bool  bNoWalk = ArgFloat(Args, TEXT("nowalk"), 0.0f) != 0.0f;
		const bool  bCapJoins = ArgFloat(Args, TEXT("capjoins"), 1.0f) != 0.0f;

		// Aim point (or 20 m ahead).
		FVector ViewLoc;
		FRotator ViewRot;
		PC->GetPlayerViewPoint(ViewLoc, ViewRot);
		const FVector ViewDir = ViewRot.Vector();
		FVector Origin = ViewLoc + ViewDir * 2000.0f;
		FCollisionQueryParams Params(FName(TEXT("SurfTestRampPlace")), false, PC->GetPawn());
		FHitResult Hit;
		const bool bHit = World->LineTraceSingleByChannel(Hit, ViewLoc, ViewLoc + ViewDir * 20000.0f, ECC_Visibility, Params);
		if (bHit) { Origin = Hit.ImpactPoint; }
		Origin.Z += Elev;
		// Default placement: yawed to the view, ramp running away from the player (local +X).
		FTransform Xform(FRotator(0.0f, ViewRot.Yaw, 0.0f), Origin);

		TArray<FPiece> Pieces;
		if (Shape == TEXT("prism") || Shape == TEXT("half"))
		{
			FPiece P;
			P.Profile = Shape == TEXT("prism")
				? MakePrismProfile(Angle, Height)
				: MakeHalfPrismProfile(Angle, Height, ArgFloat(Args, TEXT("mirror"), 0.0f) != 0.0f);
			P.Path = MakeStraightPath(ArgFloat(Args, TEXT("length"), 6000.0f), ArgFloat(Args, TEXT("pitch"), 0.0f),
				Shape == TEXT("prism") ? ArgFloat(Args, TEXT("bank"), 0.0f) : 0.0f);
			Pieces.Add(P);
		}
		else if (Shape == TEXT("landing"))
		{
			FPiece P;
			P.Profile = MakeLandingProfile(Angle, Height, ArgFloat(Args, TEXT("radius"), 800.0f),
				ArgFloat(Args, TEXT("apron"), 800.0f), ArgFloat(Args, TEXT("thick"), 50.0f));
			P.Path = MakeStraightPath(ArgFloat(Args, TEXT("length"), 6000.0f), ArgFloat(Args, TEXT("pitch"), 0.0f), 0.0f);
			Pieces.Add(P);
		}
		else if (Shape == TEXT("curve"))
		{
			FPiece P;
			P.Profile = MakePrismProfile(Angle, Height);
			P.Path = MakeTurnPath(ArgFloat(Args, TEXT("turnradius"), 3000.0f), ArgFloat(Args, TEXT("turn"), 90.0f),
				ArgFloat(Args, TEXT("bank"), 0.0f));
			Pieces.Add(P);
		}
		else if (Shape == TEXT("chain"))
		{
			// Built with the REAL chaining rules (ChainSegment / arc tangent / RMF frames), one actor each.
			const FProfile Profile = ArgString(Args, TEXT("profile"), TEXT("two")) == TEXT("one")
				? MakeHalfPrismProfile(Angle, Height, false)
				: MakePrismProfile(Angle, Height);
			FSegment S1;
			S1.P0 = FVector::ZeroVector;
			S1.T0 = FVector::ForwardVector;
			S1.P1 = FVector(2000.0f, 0.0f, 0.0f);
			S1.T1 = FVector::ForwardVector;
			S1.StartUp = MakeFreshStartUp(S1.T0, FVector::RightVector);
			const FSegmentEnd E1 = GetSegmentEnd(S1);
			const FSegment S2 = ChainSegment(E1, E1.Location + 1500.0f * E1.Tangent + 1500.0f * RightOf(E1), 0.0f); // 90 deg right
			const FSegmentEnd E2 = GetSegmentEnd(S2);
			const FSegment S3 = ChainSegment(E2, E2.Location + 1000.0f * E2.Tangent + FVector(0.0f, 0.0f, 1000.0f), 0.0f); // up to vertical
			const FSegment Segs[] = { S1, S2, S3 };
			for (int32 i = 0; i < 3; ++i)
			{
				FPiece P;
				P.Profile = Profile;
				P.Path = MakeSegmentPath(Segs[i]);
				P.bCapStart = (i == 0) || bCapJoins;
				P.bCapEnd = (i == 2) || bCapJoins;
				Pieces.Add(P);
			}
		}
		else if (Shape == TEXT("wall"))
		{
			if (!bHit || FMath::Abs(Hit.ImpactNormal.Z) > 0.3f)
			{
				Ar.Log(TEXT("[Surf] Aim at a wall."));
				return;
			}
			const FVector N = Hit.ImpactNormal.GetSafeNormal();
			FVector Along = FVector::CrossProduct(N, FVector::UpVector).GetSafeNormal();
			const FVector ViewRight = FRotationMatrix(ViewRot).GetUnitAxis(EAxis::Y);
			if ((Along | ViewRight) < 0.0) { Along = -Along; }
			if (ArgString(Args, TEXT("dir"), TEXT("right")) == TEXT("left")) { Along = -Along; }
			const FWallStart W = MakeWallStart(N, Along);
			const bool bOneSided = ArgString(Args, TEXT("profile"), TEXT("one")) != TEXT("two");
			FSegment S;
			S.P0 = Hit.ImpactPoint + N * 1.0f + FVector(0.0f, 0.0f, Elev); // 1 cm off the wall
			S.T0 = Along;
			S.P1 = S.P0 + Along * ArgFloat(Args, TEXT("length"), 4000.0f);
			S.T1 = Along;
			S.StartUp = W.StartUp;
			FPiece P;
			P.Profile = bOneSided ? MakeHalfPrismProfile(Angle, Height, W.bMirrored) : MakePrismProfile(Angle, Height);
			P.Path = MakeSegmentPath(S);
			Pieces.Add(P);
			Xform = FTransform::Identity; // built in world space
			Origin = S.P0;
		}
		else
		{
			PrintUsage(Ar);
			return;
		}

		const int32 Tris = SpawnPieces(World, Xform, Pieces, bNoWalk, Ar);
		const FString Msg = FString::Printf(TEXT("[Surf] Spawned %s: segments=%d tris=%d nowalk=%d capjoins=%d angle=%.0f height=%.0f at (%.0f, %.0f, %.0f)"),
			*Shape, Pieces.Num(), Tris, bNoWalk ? 1 : 0, bCapJoins ? 1 : 0, Angle, Height, Origin.X, Origin.Y, Origin.Z);
		Ar.Log(Msg);
		UE_LOG(LogSurfRamps, Warning, TEXT("%s"), *Msg);
	}

	void ClearTestRamps(UWorld* World, FOutputDevice& Ar)
	{
		if (World == nullptr) { return; }
		int32 Count = 0;
		for (TActorIterator<ASurfRampTestActor> It(World); It; ++It)
		{
			It->Destroy();
			++Count;
		}
		Ar.Logf(TEXT("[Surf] Removed %d test ramp(s)."), Count);
	}
}

namespace SurfRampConsole
{
	void RegisterCommands()
	{
		static FAutoConsoleCommandWithWorldArgsAndOutputDevice CmdSpawn(
			TEXT("Surf.SpawnTestRamp"),
			TEXT("Spawn a TEST surf ramp at the aim point. Run with no arguments for usage."),
			FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&SpawnTestRamp));
		static FAutoConsoleCommandWithWorldArgsAndOutputDevice CmdClear(
			TEXT("Surf.ClearTestRamps"),
			TEXT("Remove all test surf ramps."),
			FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda(
				[](const TArray<FString>&, UWorld* World, FOutputDevice& Ar) { ClearTestRamps(World, Ar); }));
	}
}
