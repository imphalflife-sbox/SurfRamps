#include "SurfRampGeometry.h"

namespace SurfRampGeometry
{
	namespace
	{
		FVector ToWorld(const FRampFrame& F, const FVector2D& P)
		{
			return F.Location + F.Right * P.X + F.Up * P.Y;
		}

		// Add triangle (A,B,C) wound so its front face points along N (UE: (C-A)x(B-A) along normal,
		// matching UKismetProceduralMeshLibrary::GenerateBoxMesh).
		void AddTri(FMeshData& M, int32 A, int32 B, int32 C, const FVector& N)
		{
			const FVector& PA = M.Vertices[A];
			const FVector& PB = M.Vertices[B];
			const FVector& PC = M.Vertices[C];
			if (FVector::DotProduct(FVector::CrossProduct(PC - PA, PB - PA), N) >= 0.0f)
			{
				M.Triangles.Append({ A, B, C });
			}
			else
			{
				M.Triangles.Append({ A, C, B });
			}
		}

		void ApplyBank(FRampFrame& F, float BankDeg)
		{
			if (FMath::IsNearlyZero(BankDeg)) { return; }
			const float B = FMath::DegreesToRadians(BankDeg);
			const FVector R = F.Right * FMath::Cos(B) + F.Up * FMath::Sin(B);
			const FVector U = F.Up * FMath::Cos(B) - F.Right * FMath::Sin(B);
			F.Right = R;
			F.Up = U;
		}
	}

	FProfile MakePrismProfile(float FaceAngleDeg, float Height)
	{
		const float A = FMath::DegreesToRadians(FMath::Clamp(FaceAngleDeg, 5.0f, 85.0f));
		const float HalfWidth = Height / FMath::Tan(A);
		FProfile P;
		P.Points = { { -HalfWidth, 0.0f }, { HalfWidth, 0.0f }, { 0.0f, Height } }; // CCW
		return P;
	}

	FProfile MakeLandingProfile(float FaceAngleDeg, float Height, float TransitionRadius, float ApronWidth, float Thickness)
	{
		const float A = FMath::DegreesToRadians(FMath::Clamp(FaceAngleDeg, 5.0f, 85.0f));
		// Arc tangent to the face line and to the horizontal. If the arc alone would drop more than
		// Height, shrink it so the whole face is one curve.
		float R = FMath::Max(TransitionRadius, 0.0f);
		const float ArcDropPerR = 1.0f - FMath::Cos(A);
		if (R * ArcDropPerR > Height) { R = Height / ArcDropPerR; }
		const float StraightDrop = Height - R * ArcDropPerR;
		const float StraightRun = StraightDrop / FMath::Tan(A);
		const float ArcRun = R * FMath::Sin(A);
		const float Xa = StraightRun + ArcRun;       // bottom of the curve (slope 0)
		const float Xend = Xa + FMath::Max(ApronWidth, 0.0f);
		const float T = FMath::Max(Thickness, 1.0f);

		FProfile P;
		// CCW: along the bottom left->right, up the apron edge, leftward along the top surface (apron,
		// curve, straight face), then down the back wall.
		P.Points.Add({ 0.0f, -T });
		P.Points.Add({ Xend, -T });
		P.Points.Add({ Xend, 0.0f });
		if (Xend - Xa > 1.0f) { P.Points.Add({ Xa, 0.0f }); }
		const int32 ArcSegments = FMath::Max(4, FMath::CeilToInt(R * A / 50.0f)); // ~50 cm facets
		for (int32 i = 1; i <= ArcSegments; ++i)
		{
			const float Phi = A * static_cast<float>(i) / static_cast<float>(ArcSegments);
			// Circle centre (Xa, R); phi = 0 is the bottom of the curve, phi = A the tangent point.
			P.Points.Add({ Xa - R * FMath::Sin(Phi), R - R * FMath::Cos(Phi) });
		}
		if (StraightDrop > 1.0f) { P.Points.Add({ 0.0f, Height }); }
		return P;
	}

	TArray<FRampFrame> MakeStraightPath(float Length, float PitchDeg, float BankDeg)
	{
		const float P = FMath::DegreesToRadians(PitchDeg);
		FRampFrame Start;
		Start.Forward = FVector(FMath::Cos(P), 0.0f, -FMath::Sin(P));
		Start.Right = FVector::RightVector;
		Start.Up = FVector::CrossProduct(Start.Forward, Start.Right);
		ApplyBank(Start, BankDeg);
		FRampFrame End = Start;
		End.Location = Start.Forward * Length;
		End.Distance = Length;
		return { Start, End }; // planar faces: two frames are exact, no tessellation seams at all
	}

	TArray<FRampFrame> MakeTurnPath(float TurnRadius, float TurnDeg, float BankDeg, float SampleSpacing)
	{
		const float S = TurnDeg >= 0.0f ? 1.0f : -1.0f;
		const float Total = FMath::DegreesToRadians(FMath::Abs(TurnDeg));
		const float R = FMath::Max(TurnRadius, 100.0f);
		const int32 Segments = FMath::Max(8, FMath::CeilToInt(R * Total / FMath::Max(SampleSpacing, 10.0f)));
		TArray<FRampFrame> Path;
		Path.Reserve(Segments + 1);
		for (int32 i = 0; i <= Segments; ++i)
		{
			const float T = Total * static_cast<float>(i) / static_cast<float>(Segments);
			FRampFrame F;
			F.Location = FVector(R * FMath::Sin(T), S * R * (1.0f - FMath::Cos(T)), 0.0f);
			F.Forward = FVector(FMath::Cos(T), S * FMath::Sin(T), 0.0f);
			F.Right = FVector(-F.Forward.Y, F.Forward.X, 0.0f);
			F.Up = FVector::UpVector;
			F.Distance = R * T;
			ApplyBank(F, BankDeg);
			Path.Add(F);
		}
		return Path;
	}

	FProfile MakeHalfPrismProfile(float FaceAngleDeg, float Height, bool bMirrored)
	{
		const float A = FMath::DegreesToRadians(FMath::Clamp(FaceAngleDeg, 5.0f, 85.0f));
		const float Run = Height / FMath::Tan(A);
		FProfile P;
		if (!bMirrored)
		{
			P.Points = { { 0.0f, 0.0f }, { Run, 0.0f }, { 0.0f, Height } }; // CCW
		}
		else
		{
			// X negated and order reversed so the polygon stays CCW.
			P.Points = { { 0.0f, 0.0f }, { 0.0f, Height }, { -Run, 0.0f } };
		}
		return P;
	}

	FVector ArcEndTangent(const FVector& P0, const FVector& T0, const FVector& P1)
	{
		const FVector Chord = P1 - P0;
		if (Chord.SizeSquared() < 1e-4) { return T0.GetSafeNormal(); }
		const FVector C = Chord.GetUnsafeNormal();
		const FVector T1 = 2.0 * FVector::DotProduct(T0, C) * C - T0;
		return T1.GetSafeNormal(UE_SMALL_NUMBER, T0.GetSafeNormal());
	}

	namespace
	{
		// Hermite tangent magnitude that makes the curve track a circular arc of bend Theta over Chord.
		double HermiteMagnitude(double Chord, double Theta)
		{
			if (Theta < 1e-3) { return Chord; }
			const double R = Chord / (2.0 * FMath::Sin(Theta * 0.5));
			return 4.0 * FMath::Tan(Theta * 0.25) * R;
		}

		FVector HermitePos(const FVector& P0, const FVector& M0, const FVector& P1, const FVector& M1, double T)
		{
			const double T2 = T * T, T3 = T2 * T;
			return (2 * T3 - 3 * T2 + 1) * P0 + (T3 - 2 * T2 + T) * M0 + (-2 * T3 + 3 * T2) * P1 + (T3 - T2) * M1;
		}

		FVector HermiteDir(const FVector& P0, const FVector& M0, const FVector& P1, const FVector& M1, double T)
		{
			const double T2 = T * T;
			return (6 * T2 - 6 * T) * P0 + (3 * T2 - 4 * T + 1) * M0 + (-6 * T2 + 6 * T) * P1 + (3 * T2 - 2 * T) * M1;
		}

		// Up made perpendicular to Forward; Fallback (then any perpendicular) if Up is ~parallel.
		FVector Orthogonalize(const FVector& Up, const FVector& Forward, const FVector& Fallback)
		{
			FVector U = Up - FVector::DotProduct(Up, Forward) * Forward;
			if (U.SizeSquared() < 1e-6)
			{
				U = Fallback - FVector::DotProduct(Fallback, Forward) * Forward;
			}
			if (U.SizeSquared() < 1e-6)
			{
				FVector A, B;
				Forward.FindBestAxisVectors(A, B);
				U = A;
			}
			return U.GetSafeNormal();
		}

		// Samples without roll: Location, Forward, Up (un-rolled), Distance.
		TArray<FRampFrame> SampleUnrolled(const FSegment& S, float SampleSpacing)
		{
			const FVector T0 = S.T0.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
			const FVector T1 = S.T1.GetSafeNormal(UE_SMALL_NUMBER, T0);
			const double Chord = (S.P1 - S.P0).Size();
			const double Theta = FMath::Acos(FMath::Clamp(FVector::DotProduct(T0, T1), -1.0, 1.0));
			const double Mag = HermiteMagnitude(Chord, Theta);
			const FVector M0 = T0 * Mag, M1 = T1 * Mag;
			const double ArcEstimate = Theta < 1e-3 ? Chord : Chord * (Theta * 0.5) / FMath::Max(FMath::Sin(Theta * 0.5), 1e-6);
			const int32 N = FMath::Max(8, FMath::CeilToInt(ArcEstimate / FMath::Max(SampleSpacing, 10.0f)));

			TArray<FRampFrame> Out;
			Out.Reserve(N + 1);
			// Upright frames (placement rule): a ramp never rolls about its direction of travel. Right is
			// always the HORIZONTAL direction perpendicular to Forward, so the ridge points up and the
			// faces keep their true slope. Its sign is kept continuous along the path (and chosen at the
			// start to agree with StartUp, so chained segments join exactly); going past vertical
			// therefore turns the ramp upside down smoothly. At exactly-vertical samples Right is
			// undefined, so the previous one is kept.
			const FVector StartUp = Orthogonalize(S.StartUp, T0, FVector::UpVector);
			FVector PrevRight = FVector::CrossProduct(StartUp, T0); // fallback if the path starts vertical
			PrevRight.Z = 0.0;
			PrevRight = PrevRight.GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
			for (int32 i = 0; i <= N; ++i)
			{
				const double T = static_cast<double>(i) / N;
				FRampFrame F;
				F.Location = HermitePos(S.P0, M0, S.P1, M1, T);
				F.Forward = i == 0 ? T0 : i == N ? T1 : HermiteDir(S.P0, M0, S.P1, M1, T).GetSafeNormal(UE_SMALL_NUMBER, Out.Last().Forward);
				if (i > 0)
				{
					const FRampFrame& Prev = Out.Last();
					F.Distance = Prev.Distance + (F.Location - Prev.Location).Size();
				}
				FVector Right = FVector::CrossProduct(FVector::UpVector, F.Forward); // horizontal, perpendicular
				if (Right.SizeSquared() > 1e-6)
				{
					Right = Right.GetUnsafeNormal();
					const bool bAgree = i == 0
						? FVector::DotProduct(FVector::CrossProduct(F.Forward, Right), StartUp) >= 0.0
						: FVector::DotProduct(Right, PrevRight) >= 0.0;
					if (!bAgree) { Right = -Right; }
				}
				else
				{
					Right = PrevRight; // vertical sample: horizontal and perpendicular to Forward already
				}
				F.Right = Right;
				F.Up = FVector::CrossProduct(F.Forward, F.Right);
				PrevRight = Right;
				Out.Add(F);
			}
			return Out;
		}
	}

	TArray<FRampFrame> MakeSegmentPath(const FSegment& Seg, float SampleSpacing)
	{
		TArray<FRampFrame> Path = SampleUnrolled(Seg, SampleSpacing);
		const int32 N = Path.Num() - 1;
		for (int32 i = 0; i <= N; ++i)
		{
			ApplyBank(Path[i], FMath::Lerp(Seg.Roll0Deg, Seg.Roll1Deg, static_cast<float>(i) / FMath::Max(N, 1)));
		}
		return Path;
	}

	FSegmentEnd GetSegmentEnd(const FSegment& Seg, float SampleSpacing)
	{
		const TArray<FRampFrame> Path = SampleUnrolled(Seg, SampleSpacing);
		FSegmentEnd E;
		E.Location = Path.Last().Location;
		E.Tangent = Path.Last().Forward;
		E.UpNoRoll = Path.Last().Up;
		E.RollDeg = Seg.Roll1Deg;
		return E;
	}

	FSegment ChainSegment(const FSegmentEnd& Prev, const FVector& P1, float Roll1Deg)
	{
		FSegment S;
		S.P0 = Prev.Location;
		S.T0 = Prev.Tangent;
		S.P1 = P1;
		S.T1 = ArcEndTangent(S.P0, S.T0, P1);
		S.StartUp = Prev.UpNoRoll;
		S.Roll0Deg = Prev.RollDeg;
		S.Roll1Deg = Roll1Deg;
		return S;
	}

	FVector MakeFreshStartUp(const FVector& T0, const FVector& FallbackForward)
	{
		const FVector T = T0.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		if (FMath::Abs(FVector::DotProduct(T, FVector::UpVector)) > 0.98)
		{
			// Match the limit of "world up made perpendicular" as T approaches vertical: climbing
			// along the facing direction that limit is -Facing, diving it is +Facing. Using +Facing
			// for both would flip the ramp 180 degrees across the threshold.
			const double Side = T.Z > 0.0 ? -1.0 : 1.0;
			return Orthogonalize(FallbackForward * Side, T, FVector::ForwardVector);
		}
		return Orthogonalize(FVector::UpVector, T, FallbackForward);
	}

	FWallStart MakeWallStart(const FVector& WallNormal, const FVector& T0)
	{
		const FVector T = T0.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		const FVector N = WallNormal.GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
		FVector Up = Orthogonalize(FVector::CrossProduct(T, N), T, FVector::UpVector);
		if (Up.Z < 0.0) { Up = -Up; }
		FWallStart W;
		W.StartUp = Up;
		const FVector Right = FVector::CrossProduct(Up, T);
		W.bMirrored = FVector::DotProduct(Right, N) < 0.0;
		return W;
	}

	FMeshData Sweep(const FProfile& Profile, const TArray<FRampFrame>& Path, bool bCapStart, bool bCapEnd)
	{
		FMeshData M;
		const int32 NP = Profile.Points.Num();
		const int32 NF = Path.Num();
		if (NP < 3 || NF < 2) { return M; }

		// Texture tiles are ~400 cm, rounded so every strip spans a WHOLE number of tiles along the path
		// and across its width: seams between faces and between chained segments then land on tile
		// boundaries and the concrete pattern lines up.
		const double TotalDist = Path.Last().Distance;
		const double UTiles = FMath::Max(1.0, FMath::RoundToDouble(TotalDist / 400.0));

		// Side strips: each profile edge gets its own vertices (flat shading, sharp profile corners)
		// but shares them between consecutive frames (welded along the path).
		for (int32 e = 0; e < NP; ++e)
		{
			const FVector2D P0 = Profile.Points[e];
			const FVector2D P1 = Profile.Points[(e + 1) % NP];
			const FVector2D D = P1 - P0;
			// Outward normal of a CCW polygon edge in 2D is (dy, -dx).
			const FVector2D N2 = FVector2D(D.Y, -D.X).GetSafeNormal();
			const double VTiles = FMath::Max(1.0, FMath::RoundToDouble(D.Size() / 400.0));
			const int32 Base = M.Vertices.Num();
			for (int32 f = 0; f < NF; ++f)
			{
				const FRampFrame& F = Path[f];
				const FVector N = (F.Right * N2.X + F.Up * N2.Y).GetSafeNormal();
				M.Vertices.Add(ToWorld(F, P0));
				M.Vertices.Add(ToWorld(F, P1));
				M.Normals.Add(N);
				M.Normals.Add(N);
				const double U = TotalDist > 0.0 ? F.Distance / TotalDist * UTiles : 0.0;
				M.UVs.Add(FVector2D(U, 0.0));
				M.UVs.Add(FVector2D(U, VTiles));
				M.Tangents.Add(F.Forward); // along the path (perpendicular to the strip normal)
				M.Tangents.Add(F.Forward);
			}
			for (int32 f = 0; f + 1 < NF; ++f)
			{
				const int32 A0 = Base + f * 2, A1 = A0 + 1;  // this frame: P0, P1
				const int32 B0 = A0 + 2, B1 = A0 + 3;        // next frame:  P0, P1
				const FVector N = (M.Normals[A0] + M.Normals[B0]).GetSafeNormal();
				AddTri(M, A0, B0, B1, N);
				AddTri(M, A0, B1, A1, N);
			}
		}

		// End caps (fan from point 0; our profiles are star-shaped from it).
		for (int32 Cap = 0; Cap < 2; ++Cap)
		{
			if ((Cap == 0 && !bCapStart) || (Cap == 1 && !bCapEnd)) { continue; }
			const FRampFrame& F = Cap == 0 ? Path[0] : Path[NF - 1];
			const FVector N = Cap == 0 ? -F.Forward : F.Forward;
			const int32 Base = M.Vertices.Num();
			for (const FVector2D& P : Profile.Points)
			{
				M.Vertices.Add(ToWorld(F, P));
				M.Normals.Add(N);
				M.UVs.Add(P / 400.0f);
				M.Tangents.Add(F.Right); // in the cap plane
			}
			for (int32 i = 1; i + 1 < NP; ++i)
			{
				AddTri(M, Base, Base + i, Base + i + 1, N);
			}
		}
		return M;
	}
}

// --- Placement ---------------------------------------------------------------------------------
namespace SurfRampGeometry
{
	FVector DrawPlaneNormal(const FVector& T, const FVector& ViewDir, const FVector& Fallback)
	{
		const FVector Tn = T.GetSafeNormal();
		const FVector N = ViewDir - FVector::DotProduct(ViewDir, Tn) * Tn;
		return N.SizeSquared() < 1e-6 ? Fallback.GetSafeNormal() : N.GetUnsafeNormal();
	}

	FVector AimOnPlane(const FVector& RayStart, const FVector& RayDir, const FVector& P, const FVector& N, float MaxReach)
	{
		const FVector D = RayDir.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		const FVector Clamped = RayStart + D * MaxReach;
		const double Denom = FVector::DotProduct(D, N);
		if (FMath::Abs(Denom) < 1e-4) { return Clamped; }
		const double T = FVector::DotProduct(P - RayStart, N) / Denom;
		if (T < 0.0 || T > MaxReach) { return Clamped; }
		return RayStart + D * T;
	}

	ESegmentError ValidateSegment(const FSegment& S, float MinChord, float MaxChord, float MaxBendDeg)
	{
		const FVector Chord = S.P1 - S.P0;
		const float Len = Chord.Size();
		if (Len < MinChord) { return ESegmentError::TooShort; }
		if (Len > MaxChord) { return ESegmentError::TooLong; }
		// End behind the start: the arc rule would need more than a half circle (and acos of the
		// tangents underestimates that), so reject on the chord direction itself.
		if (FVector::DotProduct(Chord / Len, S.T0.GetSafeNormal()) < -1e-3) { return ESegmentError::BendTooSharp; }
		const double Bend = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(S.T0.GetSafeNormal(), S.T1.GetSafeNormal()), -1.0, 1.0)));
		if (Bend > MaxBendDeg + 0.5) { return ESegmentError::BendTooSharp; }
		// No curving past vertical in one segment: the steepest point must be an end (chain quarter
		// circles for loops). Otherwise the upright frames would have to twist near vertical.
		{
			const TArray<FRampFrame> Path = MakeSegmentPath(S);
			const double EndSteep = FMath::Max(FMath::Abs(Path[0].Forward.Z), FMath::Abs(Path.Last().Forward.Z));
			for (int32 i = 1; i + 1 < Path.Num(); ++i)
			{
				const double Z = FMath::Abs(Path[i].Forward.Z);
				if (Z > 0.94 && Z > EndSteep + 1e-3) { return ESegmentError::PastVertical; }
			}
			// Anything steep turns at most a quarter in total (loops = chained quarters), however it was
			// drawn (e.g. snapped onto an end that would need a wrap-around curve).
			double Turn = 0.0, Steep = 0.0;
			for (int32 i = 0; i < Path.Num(); ++i)
			{
				Steep = FMath::Max(Steep, FMath::Abs(Path[i].Forward.Z));
				if (i > 0) { Turn += FMath::Acos(FMath::Clamp(FVector::DotProduct(Path[i - 1].Forward, Path[i].Forward), -1.0, 1.0)); }
			}
			if (Steep > 0.94 && FMath::RadiansToDegrees(Turn) > 100.0) { return ESegmentError::PastVertical; }
		}
		return ESegmentError::None;
	}

	float SegmentLength(const FSegment& S, float SampleSpacing)
	{
		const TArray<FRampFrame> Path = MakeSegmentPath(S, SampleSpacing);
		return Path.Num() > 0 ? Path.Last().Distance : 0.0f;
	}

	FSegmentEnd ReverseStart(const FSegment& S)
	{
		const FVector T0 = S.T0.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		FSegmentEnd E;
		E.Location = S.P0;
		E.Tangent = -T0;
		E.UpNoRoll = Orthogonalize(S.StartUp, T0, FVector::UpVector);
		E.RollDeg = -S.Roll0Deg;
		return E;
	}

	FMeshData MakeRampMesh(const FRampShape& Shape, const FSegment& S, bool bCapStart, bool bCapEnd)
	{
		const FProfile Profile = Shape.bOneSided
			? MakeHalfPrismProfile(Shape.FaceAngleDeg, Shape.Height, Shape.bMirrored)
			: MakePrismProfile(Shape.FaceAngleDeg, Shape.Height);
		return Sweep(Profile, MakeSegmentPath(S), bCapStart, bCapEnd);
	}
}

namespace SurfRampGeometry
{
	int32 CostUnits(float Length, float Height)
	{
		const int32 Lengths = FMath::Max(1, FMath::RoundToInt(Length / 400.0f));
		const int32 Size = FMath::Max(1, FMath::RoundToInt(Height / 200.0f));
		return Lengths * Size;
	}
}

namespace SurfRampGeometry
{
	float RayPointDistance(const FVector& Point, const FVector& Start, const FVector& Dir, float MaxReach)
	{
		const FVector D = Dir.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		const double T = FVector::DotProduct(Point - Start, D);
		if (T < 0.0 || T > MaxReach) { return TNumericLimits<float>::Max(); }
		return static_cast<float>(FVector::Dist(Point, Start + D * T));
	}
}

// --- Visible-mesh texturing -------------------------------------------------------------------
namespace SurfRampGeometry
{
	FTrimLayout ConcreteRampLayout() { return FTrimLayout(); }

	FTrimLayout FicsitRampLayout()
	{
		// TX_Ficsit_Ramp_01_BC, 512x1024; surface block x 0..230, y 0..328 (half width ~ 400 cm -> ~1.74 cm/px).
		constexpr float W = 512.0f, H = 1024.0f, CmPerPx = 1.74f;
		FTrimLayout L;
		L.Across = { 236.0f / W, 228.0f / W, 2.0f / W, 8.0f * CmPerPx, 226.0f * CmPerPx };
		L.Along  = { 396.0f / H, 328.0f / H, 4.0f / H, 68.0f * CmPerPx, 324.0f * CmPerPx };
		L.CapUVMin = { 84.0f / W, 112.0f / H };
		L.CapUVMax = { 224.0f / W, 214.0f / H };
		return L;
	}

	FTrimLayout GripMetalRampLayout()
	{
		// TX_GripMetal_Ramp_01_BC, 1024x2048; surface block x 0..585, y 0..655 (half width ~ 400 cm -> ~0.69 cm/px).
		constexpr float W = 1024.0f, H = 2048.0f, CmPerPx = 0.69f;
		FTrimLayout L;
		L.Across = { 595.0f / W, 582.0f / W, 3.0f / W, 13.0f * CmPerPx, 579.0f * CmPerPx };
		L.Along  = { 770.0f / H, 655.0f / H, 6.0f / H, 115.0f * CmPerPx, 649.0f * CmPerPx };
		L.CapUVMin = { 40.0f / W, 40.0f / H };
		L.CapUVMax = { 540.0f / W, 600.0f / H };
		return L;
	}

	float TrimCoord(const FTrimAxis& Axis, float D, float Width)
	{
		const float Half = FMath::Max(Width, 0.0f) * 0.5f;
		const float Dn = FMath::Clamp(FMath::Min(D, Width - D), 0.0f, Half); // distance from the nearer side
		if (Dn <= Axis.BorderCm)
		{
			const float T = Axis.BorderCm > 0.0f ? Dn / Axis.BorderCm : 1.0f;
			return FMath::Lerp(Axis.EdgeUV, Axis.InnerUV, T);
		}
		// Ping-pong Inner -> Center -> Inner ... (mirrored tiling never re-enters the border).
		const float X = (Dn - Axis.BorderCm) / FMath::Max(Axis.HalfPeriodCm, 1.0f);
		const float P = FMath::Fmod(X, 2.0f);
		const float T = P <= 1.0f ? P : 2.0f - P;
		return FMath::Lerp(Axis.InnerUV, Axis.CenterUV, T);
	}

	TArray<float> TrimBreakpoints(const FTrimAxis& Axis, float Width)
	{
		TArray<float> B = { 0.0f, Width };
		const float Half = Width * 0.5f;
		if (Width > 0.0f) { B.Add(Half); }
		for (float D = Axis.BorderCm; D < Half; D += FMath::Max(Axis.HalfPeriodCm, 1.0f))
		{
			B.Add(D);
			B.Add(Width - D);
		}
		B.Sort();
		TArray<float> Out;
		for (const float V : B)
		{
			if (Out.Num() == 0 || V > Out.Last() + 0.01f) { Out.Add(V); }
		}
		return Out;
	}

	namespace
	{
		// Frame at arc distance S, interpolated between the path samples (positions stay on the same
		// chords the collision mesh uses, so the visible mesh lies exactly on the collision surface).
		FRampFrame FrameAt(const TArray<FRampFrame>& Path, float S)
		{
			int32 i = 0;
			while (i + 2 < Path.Num() && Path[i + 1].Distance < S) { ++i; }
			const FRampFrame& A = Path[i];
			const FRampFrame& B = Path[FMath::Min(i + 1, Path.Num() - 1)];
			const float Span = B.Distance - A.Distance;
			const float T = Span > 1e-3f ? FMath::Clamp((S - A.Distance) / Span, 0.0f, 1.0f) : 0.0f;
			FRampFrame F;
			F.Location = FMath::Lerp(A.Location, B.Location, T);
			F.Forward = FMath::Lerp(A.Forward, B.Forward, T).GetSafeNormal(UE_SMALL_NUMBER, A.Forward);
			F.Up = FMath::Lerp(A.Up, B.Up, T);
			F.Up = (F.Up - FVector::DotProduct(F.Up, F.Forward) * F.Forward).GetSafeNormal(UE_SMALL_NUMBER, A.Up);
			F.Right = FVector::CrossProduct(F.Up, F.Forward);
			F.Distance = S;
			return F;
		}
	}

	FMeshData SweepTrimmed(const FProfile& Profile, const TArray<FRampFrame>& Path, const FTrimLayout& Layout,
		bool bCapStart, bool bCapEnd)
	{
		FMeshData M;
		const int32 NP = Profile.Points.Num();
		if (NP < 3 || Path.Num() < 2) { return M; }
		const float Length = Path.Last().Distance;

		// Rows along the path: trim kinks plus every path sample (so we stay on the collision chords).
		TArray<float> Rows = TrimBreakpoints(Layout.Along, Length);
		for (const FRampFrame& F : Path) { Rows.Add(F.Distance); }
		Rows.Sort();
		TArray<FRampFrame> Frames;
		for (const float S : Rows)
		{
			if (Frames.Num() == 0 || S > Frames.Last().Distance + 0.01f) { Frames.Add(FrameAt(Path, S)); }
		}

		for (int32 e = 0; e < NP; ++e)
		{
			const FVector2D P0 = Profile.Points[e];
			const FVector2D P1 = Profile.Points[(e + 1) % NP];
			const FVector2D D = P1 - P0;
			const float W = D.Size();
			if (W < 0.01f) { continue; }
			const FVector2D Dn = D / W;
			const FVector2D N2 = FVector2D(D.Y, -D.X).GetSafeNormal(); // outward (CCW profile)
			const TArray<float> Cols = TrimBreakpoints(Layout.Across, W);

			for (int32 r = 0; r + 1 < Frames.Num(); ++r)
			{
				const FRampFrame& FA = Frames[r];
				const FRampFrame& FB = Frames[r + 1];
				const float VA = TrimCoord(Layout.Along, FA.Distance, Length);
				const float VB = TrimCoord(Layout.Along, FB.Distance, Length);
				const FVector N = ((FA.Right + FB.Right) * N2.X + (FA.Up + FB.Up) * N2.Y).GetSafeNormal();
				const FVector Across = ((FA.Right + FB.Right) * Dn.X + (FA.Up + FB.Up) * Dn.Y).GetSafeNormal();
				for (int32 c = 0; c + 1 < Cols.Num(); ++c)
				{
					const float C0 = Cols[c], C1 = Cols[c + 1];
					const float U0 = TrimCoord(Layout.Across, C0, W);
					const float U1 = TrimCoord(Layout.Across, C1, W);
					// Tangent follows +U on the surface; mirrored stretches flip it.
					const FVector Tangent = (U1 >= U0) ? Across : -Across;
					const int32 Base = M.Vertices.Num();
					const FVector2D Q0 = P0 + Dn * C0, Q1 = P0 + Dn * C1;
					M.Vertices.Append({ ToWorld(FA, Q0), ToWorld(FA, Q1), ToWorld(FB, Q0), ToWorld(FB, Q1) });
					M.UVs.Append({ FVector2D(U0, VA), FVector2D(U1, VA), FVector2D(U0, VB), FVector2D(U1, VB) });
					for (int32 k = 0; k < 4; ++k) { M.Normals.Add(N); M.Tangents.Add(Tangent); }
					AddTri(M, Base, Base + 2, Base + 3, N);
					AddTri(M, Base, Base + 3, Base + 1, N);
				}
			}
		}

		// End caps: the profile's bounding box mapped onto a plain region of the texture.
		FVector2D Min(TNumericLimits<float>::Max()), Max(-TNumericLimits<float>::Max());
		for (const FVector2D& P : Profile.Points) { Min = FVector2D::Min(Min, P); Max = FVector2D::Max(Max, P); }
		const FVector2D Size = (Max - Min).ComponentMax(FVector2D(1.0, 1.0));
		for (int32 Cap = 0; Cap < 2; ++Cap)
		{
			if ((Cap == 0 && !bCapStart) || (Cap == 1 && !bCapEnd)) { continue; }
			const FRampFrame& F = Cap == 0 ? Path[0] : Path.Last();
			const FVector N = Cap == 0 ? -F.Forward : F.Forward;
			const int32 Base = M.Vertices.Num();
			for (const FVector2D& P : Profile.Points)
			{
				M.Vertices.Add(ToWorld(F, P));
				M.Normals.Add(N);
				M.Tangents.Add(F.Right);
				M.UVs.Add(Layout.CapUVMin + (P - Min) / Size * (Layout.CapUVMax - Layout.CapUVMin));
			}
			for (int32 i = 1; i + 1 < NP; ++i) { AddTri(M, Base, Base + i, Base + i + 1, N); }
		}
		return M;
	}
}

namespace SurfRampGeometry
{
	FMeshData MakeRampVisualMesh(const FRampShape& Shape, const FSegment& S, const FTrimLayout& Layout)
	{
		const FProfile Profile = Shape.bOneSided
			? MakeHalfPrismProfile(Shape.FaceAngleDeg, Shape.Height, Shape.bMirrored)
			: MakePrismProfile(Shape.FaceAngleDeg, Shape.Height);
		return SweepTrimmed(Profile, MakeSegmentPath(S), Layout);
	}
}

namespace SurfRampGeometry
{
	FVector ConstrainSteepEnd(const FVector& P0, const FVector& T0, const FVector& P1, const FVector& StartUp)
	{
		constexpr double SteepZ = 0.94; // ~70 deg
		const FVector T = T0.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		const bool bSteepStart = FMath::Abs(T.Z) > SteepZ;
		const FVector D = P1 - P0;

		// The vertical plane to work in (heading H, up Z): a flat start's own heading, or for a steep start
		// the loop plane from its frame (H along the up's horizontal part, pointing the way the ramp leans,
		// or toward the aim when it is (nearly) exactly vertical).
		FVector H;
		if (!bSteepStart)
		{
			H = FVector(T.X, T.Y, 0.0).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		}
		else
		{
			const FVector Hu = FVector(StartUp.X, StartUp.Y, 0.0).GetSafeNormal();
			if (Hu.IsZero()) { return P1; }
			const double Lean = FVector::DotProduct(T, Hu);
			const double Side = FMath::Abs(Lean) > 0.05 ? Lean : FVector::DotProduct(D, Hu);
			H = Side < 0.0 ? -Hu : Hu;
		}
		const double X = FVector::DotProduct(D, H), Z = D.Z;
		const FVector InPlane = P0 + H * X + FVector::UpVector * Z; // sideways drift dropped
		const double Len = FMath::Sqrt(FMath::Square(FVector::DotProduct(T, H)) + T.Z * T.Z);
		const double C = Len > 0.0 ? FVector::DotProduct(T, H) / Len : 0.0, S = Len > 0.0 ? T.Z / Len : 1.0;
		const double Dot = C * X + S * Z, Cross = C * Z - S * X; // chord vs start direction (Cross>0: turning up)
		if (FMath::Abs(Cross) < 1e-3) { return bSteepStart ? InPlane : P1; } // straight
		const double Phi = FMath::Atan2(Cross, Dot); // half the turn of the circular arc
		const double A0 = FMath::Atan2(S, C), A1 = A0 + 2.0 * Phi; // start/end pitch
		const double Sigma = Cross > 0.0 ? 1.0 : -1.0;
		double R = (X * X + Z * Z) / (2.0 * FMath::Abs(Cross));
		// The point of the same circle (tangent to T at P0, turning toward the aim) where it pitches Theta.
		auto At = [&](double Theta)
		{
			return P0 + H * (Sigma * R * (FMath::Sin(Theta) - S)) + FVector::UpVector * (Sigma * R * (C - FMath::Cos(Theta)));
		};

		if (bSteepStart)
		{
			// A loop's vertical end: one quarter at most, so the arc stops at horizontal (top or bottom of
			// the loop). Aiming below/behind (the arc would wrap around) takes the quarter whose top
			// reaches the aim's distance along the plane.
			const bool bWraps = FMath::Abs(Phi) > UE_HALF_PI;
			if (bWraps || A0 * A1 < 0.0)
			{
				if (bWraps) { R = FMath::Abs(X); }
				if (R < 1.0) { return P1; } // nothing sensible: left to validation
				return At(0.0);
			}
			if (FMath::Abs(A1) > UE_HALF_PI) { return At(A1 > 0.0 ? UE_HALF_PI : -UE_HALF_PI); }
			return InPlane;
		}

		if (FMath::Abs(Phi) > FMath::DegreesToRadians(100.0)) { return P1; } // end far behind: left to validation
		const bool bSteep = FMath::Abs(FMath::Sin(A1)) > SteepZ || FMath::Abs(A1) > UE_HALF_PI;
		if (!bSteep) { return P1; }
		// Cut where the arc points exactly vertical: clamps over-reaching ends and makes steep ends land
		// exactly vertical, so quarters chain into loops.
		return At(Cross > 0.0 ? UE_HALF_PI : -UE_HALF_PI);
	}
}

namespace SurfRampGeometry
{
	FRampFrame FrameAtDistance(const TArray<FRampFrame>& Path, float D)
	{
		if (Path.Num() == 0) { return FRampFrame(); }
		if (Path.Num() == 1 || D <= Path[0].Distance) { return Path[0]; }
		for (int32 i = 1; i < Path.Num(); ++i)
		{
			const FRampFrame& A = Path[i - 1];
			const FRampFrame& B = Path[i];
			if (D <= B.Distance || i == Path.Num() - 1)
			{
				const float Span = FMath::Max(B.Distance - A.Distance, KINDA_SMALL_NUMBER);
				const float T = FMath::Clamp((D - A.Distance) / Span, 0.0f, 1.0f);
				FRampFrame F;
				F.Location = FMath::Lerp(A.Location, B.Location, T);
				F.Forward = FMath::Lerp(A.Forward, B.Forward, T).GetSafeNormal(UE_SMALL_NUMBER, A.Forward);
				F.Right = FMath::Lerp(A.Right, B.Right, T).GetSafeNormal(UE_SMALL_NUMBER, A.Right);
				F.Up = FMath::Lerp(A.Up, B.Up, T).GetSafeNormal(UE_SMALL_NUMBER, A.Up);
				F.Distance = FMath::Lerp(A.Distance, B.Distance, T);
				return F;
			}
		}
		return Path.Last();
	}

	FRampFrame NearestFrame(const TArray<FRampFrame>& Path, const FVector& Point)
	{
		if (Path.Num() < 2) { return Path.Num() == 1 ? Path[0] : FRampFrame(); }
		double BestDistSq = TNumericLimits<double>::Max();
		float BestD = 0.0f;
		for (int32 i = 1; i < Path.Num(); ++i)
		{
			const FVector A = Path[i - 1].Location;
			const FVector AB = Path[i].Location - A;
			const double Len2 = AB.SizeSquared();
			const double T = Len2 > 0.0 ? FMath::Clamp(FVector::DotProduct(Point - A, AB) / Len2, 0.0, 1.0) : 0.0;
			const double DistSq = FVector::DistSquared(Point, A + AB * T);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				BestD = FMath::Lerp(Path[i - 1].Distance, Path[i].Distance, float(T));
			}
		}
		return FrameAtDistance(Path, BestD);
	}

	namespace
	{
		// Outward normal of profile edge A->B in (Right, Up) coordinates (profiles are CCW).
		FVector2D EdgeOutward(const FVector2D& A, const FVector2D& B)
		{
			const FVector2D E = B - A;
			return FVector2D(E.Y, -E.X).GetSafeNormal();
		}

		// Appends quad Q0..Q3 (in order around it) facing along N.
		void AddQuad(FMeshData& M, const FVector Q[4], const FVector2D UV[4], const FVector& N, const FVector& Tangent)
		{
			const int32 Base = M.Vertices.Num();
			for (int32 k = 0; k < 4; ++k)
			{
				M.Vertices.Add(Q[k]);
				M.UVs.Add(UV[k]);
				M.Normals.Add(N);
				M.Tangents.Add(Tangent);
			}
			// UE front face: (C-A)x(B-A) along the normal.
			const bool bFlip = FVector::DotProduct(FVector::CrossProduct(Q[2] - Q[0], Q[1] - Q[0]), N) < 0.0;
			const int32 I[6] = { 0, 1, 2, 0, 2, 3 };
			for (int32 k = 0; k < 6; k += 3)
			{
				M.Triangles.Add(Base + I[k]);
				M.Triangles.Add(Base + (bFlip ? I[k + 2] : I[k + 1]));
				M.Triangles.Add(Base + (bFlip ? I[k + 1] : I[k + 2]));
			}
		}
	}

	TArray<TPair<int32, int32>> SurfFaceEdges(const FProfile& Profile)
	{
		TArray<TPair<int32, int32>> Out;
		const int32 N = Profile.Points.Num();
		for (int32 i = 0; i < N; ++i)
		{
			const int32 j = (i + 1) % N;
			if (EdgeOutward(Profile.Points[i], Profile.Points[j]).Y > 0.05) { Out.Emplace(i, j); }
		}
		return Out;
	}

	FMeshData MakeChevronMesh(const FRampShape& Shape, const FSegment& S, bool bReversed, float Spacing, float Offset)
	{
		const FProfile Profile = Shape.bOneSided
			? MakeHalfPrismProfile(Shape.FaceAngleDeg, Shape.Height, Shape.bMirrored)
			: MakePrismProfile(Shape.FaceAngleDeg, Shape.Height);
		const TArray<FRampFrame> Path = MakeSegmentPath(S);
		FMeshData M;
		if (Path.Num() < 2) { return M; }
		const float Length = Path.Last().Distance;

		// Chevron proportions, scaled with the face so small ramps get small marks.
		const float Depth = FMath::Clamp(Shape.Height * 0.35f, 60.0f, 250.0f);   // tip to apex along the path
		const float Thick = Depth * 0.35f;                                       // arm width along the path
		const float Sign = bReversed ? -1.0f : 1.0f;
		const float Step = FMath::Max(Spacing, Depth + Thick + 50.0f);
		const int32 Count = FMath::Max(1, FMath::FloorToInt((Length - Depth - Thick) / Step) + 1);
		const float Used = (Count - 1) * Step + Depth + Thick;
		const float Start = (Length - Used) * 0.5f; // centre the row along the segment

		for (const TPair<int32, int32>& Edge : SurfFaceEdges(Profile))
		{
			const FVector2D A = Profile.Points[Edge.Key];
			const FVector2D B = Profile.Points[Edge.Value];
			const FVector2D Out2 = EdgeOutward(A, B);
			// World point at arc distance D, fraction V across the face, lifted off the surface.
			auto At = [&](float D, float V, FVector* OutN = nullptr)
			{
				const FRampFrame F = FrameAtDistance(Path, D);
				const FVector2D P = FMath::Lerp(A, B, V);
				const FVector N = (F.Right * Out2.X + F.Up * Out2.Y).GetSafeNormal();
				if (OutN) { *OutN = N; }
				return F.Location + F.Right * P.X + F.Up * P.Y + N * Offset;
			};
			for (int32 c = 0; c < Count; ++c)
			{
				// Tail edge of the mark (along the push), the apex Depth further along.
				const float D0 = bReversed ? Start + Used - c * Step : Start + c * Step;
				for (int32 Arm = 0; Arm < 2; ++Arm)
				{
					const float VTip = Arm == 0 ? 0.2f : 0.8f;
					const float Ds[4] = { D0, D0 + Sign * Depth, D0 + Sign * (Depth + Thick), D0 + Sign * Thick };
					const float Vs[4] = { VTip, 0.5f, 0.5f, VTip };
					FVector Q[4];
					FVector2D UV[4];
					FVector N;
					for (int32 k = 0; k < 4; ++k)
					{
						Q[k] = At(Ds[k], Vs[k], k == 0 ? &N : nullptr);
						UV[k] = FVector2D(Sign * Ds[k] / 100.0f, Vs[k]);
					}
					const FVector Tangent = (FrameAtDistance(Path, D0).Forward * Sign).GetSafeNormal();
					AddQuad(M, Q, UV, N, Tangent);
				}
			}
		}
		return M;
	}
}

namespace SurfRampGeometry
{
	float LineAimParam(const FVector& O, const FVector& D, const FVector& RayStart, const FVector& RayDir, float Fallback)
	{
		// Closest points of two lines: minimise |O + t*D - (RayStart + s*RayDir)|.
		const FVector W0 = O - RayStart;
		const double B = FVector::DotProduct(D, RayDir);
		const double Dn = FVector::DotProduct(D, W0);
		const double E = FVector::DotProduct(RayDir, W0);
		const double Denom = 1.0 - B * B; // D and RayDir are unit
		if (Denom < 1e-6) { return Fallback; }
		return float((B * E - Dn) / Denom);
	}

	FVector NearestAxis(const FVector& Forward, const FVector& Right, const FVector& View)
	{
		const FVector F = FVector(Forward.X, Forward.Y, 0.0).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		const FVector R = FVector(Right.X, Right.Y, 0.0).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
		const FVector V = FVector(View.X, View.Y, 0.0).GetSafeNormal(UE_SMALL_NUMBER, F);
		const FVector Axes[4] = { F, -F, R, -R };
		FVector Best = F;
		double BestDot = -2.0;
		for (const FVector& A : Axes)
		{
			const double Dot = FVector::DotProduct(A, V);
			if (Dot > BestDot) { BestDot = Dot; Best = A; }
		}
		return Best;
	}
}

namespace SurfRampGeometry
{
	FVector SnapToFaceGrid(const FTransform& Building, const FVector& Point, const FVector& Normal, float Grid)
	{
		if (Grid <= 0.0f) { return Point; }
		FVector Local = Building.InverseTransformPosition(Point);
		const FVector N = Building.InverseTransformVectorNoScale(Normal).GetAbs();
		// The local axis the face looks along stays as it is (the point stays on the surface).
		const int32 Keep = (N.X >= N.Y && N.X >= N.Z) ? 0 : (N.Y >= N.Z ? 1 : 2);
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			if (Axis != Keep) { Local[Axis] = FMath::GridSnap(Local[Axis], double(Grid)); }
		}
		return Building.TransformPosition(Local);
	}
}
