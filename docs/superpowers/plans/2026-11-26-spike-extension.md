# Surf Ramps Spike Extension Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Retire the four architecture risks from the design ("Risks to retire before the hologram"), using the console test ramp, before any buildable or hologram work. The risks are: chained-segment joins, the unwalkable override, near-vertical surfing, and one-sided/wall ramps.

**Architecture:** The real segment math (arc-tangent rule, Hermite + rotation-minimizing frames, roll, wall/fresh start frames, half-prism profile) goes into the pure `SurfRampGeometry` namespace, unit-tested with UE automation. These are the same functions the buildable will use. `Surf.SpawnTestRamp` gets `half`, `chain` and `wall` shapes that build separate `ASurfRampTestActor`s with those functions. The user surfs them in-game and records the results.

**Tech Stack:** UE 5.6.1-CSS C++, SML 3.12, `ProceduralMeshComponent`, UE automation tests.

**Spec:** `Mods/SurfRamps/docs/superpowers/specs/2026-11-26-surf-ramp-buildable-design.md`

Paths below are relative to `D:\OldPC_Backup\bckup\SatisfactoryModding\SatisfactoryModLoader\Mods\SurfRamps\`.

## Global Constraints
- Units are cm and degrees. The face angle defaults to **55°**.
- Frame convention (already in `SurfRampGeometry.h`): `Up = Forward × Right`, so `Right = Up × Forward`. Profiles are CCW in (Right, Up) looking along +Forward.
- Triangle winding: front face where `(C−A)×(B−A)` points along the normal (existing `AddTri`).
- `SurfRampGeometry` stays pure: no `UWorld`, actors or components.
- HL hooks only run in the packaged game. Surf testing needs **Alpakit Dev** (close the game first, keep SML unticked, tick SurfRamps + HalfLifeMovement).
- The editor compile check is `Build.bat FactoryEditor Win64 Development -Project="...\FactoryGame.uproject" -WaitMutex`. It's blocked while the editor or Live Coding is open.
- Automation: `"C:\Program Files\Unreal Engine - CSS\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\OldPC_Backup\bckup\SatisfactoryModding\SatisfactoryModLoader\FactoryGame.uproject" -ExecCmds="Automation RunTests SurfRamps.Geometry; Quit" -unattended -nopause -nullrhi -log`. A pass shows `Test Completed. Result={Success}` for each test, and the log has no `Result={Fail}`.
- **SurfRamps has no git repo yet.** Task 1 creates one, but only with the user's go-ahead. Commit steps are skipped until then.

## Review Focus
1. **A zero-length or degenerate segment** (P1 == P0, or two duplicate samples) must not produce NaNs. The double-reflection step divides by `|v|²`. Pinned in Task 2 (`Degenerate`).
2. **A 180° bend** (end straight above or below a horizontal start) must give a clean half-circle, with `ArcEndTangent = −T0` and no NaN. Pinned in Task 2 (`ArcTangent`).
3. **A fresh start whose tangent is vertical** must still give a valid, finite Up. Pinned in Task 2 (`StartFrames`).
4. **A wall start drawn in either direction along the wall**, or on a slightly sloped wall (normal Z = ±0.25), must keep Up.Z ≥ 0 and the one-sided face sloping away from the wall. Pinned in Task 2 (`StartFrames`).
5. **A chained segment's start cross-section must equal the previous segment's end cross-section exactly.** If it doesn't, there's a step at the join, which is the snag the spike exists to test. Pinned in Task 2 (`ChainContinuity`).

---

### Task 1: Git repo for SurfRamps (only with the user's OK)

**Files:** existing `Mods/SurfRamps/` (has `.gitignore` copied from HalfLifeMovement).

- [ ] **Step 1:** Ask the user. If yes, run `git init -b main` in `Mods/SurfRamps`, `git add .`, and commit `chore: test-ramp spike + design docs`, with the session's attribution trailer.
- [ ] **Step 2:** `git status` is clean, and `git log --oneline` shows 1 commit.

### Task 2: Segment geometry (pure + tests)

**Files:**
- Modify: `Source/SurfRamps/Public/SurfRampGeometry.h`, `Source/SurfRamps/Private/SurfRampGeometry.cpp`
- Test: `Source/SurfRamps/Private/Tests/SurfRampGeometryTest.cpp` (new). Follow `HalfLifeMovement/Source/HalfLifeMovement/Private/Tests/HLMovementCoreTest.cpp`: `IMPLEMENT_SIMPLE_AUTOMATION_TEST`, `EditorContext | EngineFilter`.

**Interfaces (Produces; later tasks and the future buildable use exactly these):**
```cpp
namespace SurfRampGeometry {
  FProfile MakeHalfPrismProfile(float FaceAngleDeg, float Height, bool bMirrored);
  FVector  ArcEndTangent(const FVector& P0, const FVector& T0, const FVector& P1); // unit
  struct FSegment { FVector P0, T0, P1, T1; FVector StartUp; float Roll0Deg = 0, Roll1Deg = 0; }; // T0/T1 unit
  struct FSegmentEnd { FVector Location, Tangent, UpNoRoll; float RollDeg = 0; };
  TArray<FFrame> MakeSegmentPath(const FSegment& Seg, float SampleSpacing = 100.0f);
  FSegmentEnd    GetSegmentEnd(const FSegment& Seg, float SampleSpacing = 100.0f);
  FSegment       ChainSegment(const FSegmentEnd& Prev, const FVector& P1, float Roll1Deg); // T1 = ArcEndTangent
  FVector        MakeFreshStartUp(const FVector& T0, const FVector& FallbackForward);
  struct FWallStart { FVector StartUp; bool bMirrored = false; };
  FWallStart     MakeWallStart(const FVector& WallNormal, const FVector& T0);
  FMeshData Sweep(const FProfile& Profile, const TArray<FFrame>& Path, bool bCapStart = true, bool bCapEnd = true); // replaces the 2-arg version
}
```

- [ ] **Step 1: Write the failing tests** (one automation test each, names `SurfRamps.Geometry.<Name>`, all compared with a tolerance of 0.01 unless stated):
  - `HalfPrism`: for `(55, 400, false)`, points are `(0,0)`, `(400/tan55°, 0)`, `(0,400)`, and the signed area is > 0. For `mirrored = true`, the X values are negated and the signed area is still > 0.
  - `ArcTangent`: with `T0=(1,0,0)`:
    - `P1=(1000,0,1000)` gives `(0,0,1)` (quarter circle up);
    - `P1=(0,0,1000)` gives `(−1,0,0)` (half circle, no NaN);
    - `P1=(1000,0,0)` gives `(1,0,0)`.
  - `SegmentPath`: for the quarter-circle segment (`P0=0`, `T0=(1,0,0)`, `P1=(1000,0,1000)`, `T1` from `ArcEndTangent`, `StartUp=(0,0,1)`):
    - every frame is orthonormal (dot products < 1e-3, lengths 1 ± 1e-3);
    - every frame satisfies `Up ≈ Forward × Right`;
    - the first frame's Forward is `(1,0,0)` and the last frame's is `(0,0,1)`;
    - the last frame's Up is `(−1,0,0)` (rotation-minimizing: no twist);
    - every sample is within 2% of radius 1000 from centre `(0,0,1000)`.
  - `NoFlipThroughVertical`: the segment `T0=(1,0,0)` to `P1=(0,0,2000)` (a 180° bend):
    - consecutive frames' Up dot product is > 0.9 everywhere (no sudden flip);
    - the last frame's Forward is `(−1,0,0)` and its Up is `(0,0,−1)`.
  - `Roll`: a straight segment with `Roll0 = 0` and `Roll1 = 90`: the midpoint frame's Up has been rotated 45° about Forward from the un-rolled Up.
  - `ChainContinuity`: `ChainSegment(GetSegmentEnd(A), P1, 0)` gives segment B. B's first frame matches A's last frame in Location, Forward, Right and Up (< 0.01). The `Sweep` cross-section vertices at that boundary are equal.
  - `StartFrames`:
    - `MakeFreshStartUp((1,0,0), any)` is `(0,0,1)`.
    - `MakeFreshStartUp((0,0,1), (1,0,0))` is finite, unit length, and ⟂ T0.
    - `MakeWallStart(N=(0,−1,0), T0=(1,0,0))` and `T0=(−1,0,0)`: `StartUp.Z ≥ 0`, and the one-sided face direction (`±Right` depending on `bMirrored`) has a positive dot product with N.
    - Same for `N=(0,−0.97,0.25)` normalized.
  - `Degenerate`: a segment with `P1 == P0` and `MakeSegmentPath` on two identical samples both return finite frames (no NaN), and `Sweep` returns no triangles or a valid mesh, never NaN.
  - `SweepCaps`: on a prism, `Sweep(..., false, false)` has exactly `2·(NP−2)` fewer triangles than `Sweep(...)`.
- [ ] **Step 2:** Compile check (Global Constraints). The build fails on the missing symbols.
- [ ] **Step 3: Implement** in `SurfRampGeometry.cpp`:
  - `MakeHalfPrismProfile`: as in the design. Mirrored negates X **and reverses the point order** so it stays CCW.
  - `ArcEndTangent`: `C = (P1−P0).GetSafeNormal(); return (2·(T0·C)·C − T0).GetSafeNormal()`. If the chord is ~0, return T0.
  - `MakeSegmentPath`:
    - Hermite with tangent magnitude `M = |chord|` when the bend θ = acos(T0·T1) < 1e-3; otherwise `M = 4·tan(θ/4)·R` with `R = |chord| / (2·sin(θ/2))` (circle-matching).
    - `N = max(8, ceil(arcLengthEstimate / SampleSpacing))` uniform parameter steps. `Distance` accumulates chord lengths between samples.
    - Frames by the double-reflection method (Wang et al. 2008), carrying the un-rolled Up from `StartUp` (made ⟂ T0). Skip the reflection when `|v|² < 1e-6`.
    - `Right = Up × Forward`. Then roll by `lerp(Roll0, Roll1, i/N)` about Forward, using the existing `ApplyBank` math.
  - `GetSegmentEnd`: the last sample's location and Forward, its **un-rolled** Up, and Roll1.
  - `MakeFreshStartUp`: world Z made ⟂ T0. If `|T0·Z| > 0.98`, use `FallbackForward` made ⟂ T0 instead.
  - `MakeWallStart`: `Up = (T0 × N)` made ⟂ T0. If `Up.Z < 0`, negate it. Then `Right = Up × T0`, and `bMirrored = (Right · N) < 0`, so the half-prism face (toward +Right, or −Right when mirrored) points away from the wall.
  - `Sweep`: skip the cap fans per flag.
- [ ] **Step 4:** Compile check, then run the automation command. All `SurfRamps.Geometry.*` pass.
- [ ] **Step 5:** Commit `feat(geometry): segment math (arc tangent, RMF frames, roll, start frames, half prism)` (if Task 1 was approved).

### Task 3: Spike shapes `half`, `chain`, `wall`

**Files:**
- Modify: `Source/SurfRamps/Private/SurfRampConsole.cpp` (shapes, usage text).

**Interfaces:**
- Consumes: Task 2's functions and `ASurfRampTestActor::BuildRamp(const FMeshData&, bool bNeverWalkable)` (unchanged).

- [ ] **Step 1: Implement the shapes.** Each segment is a **separate** `ASurfRampTestActor`. All of a command's actors share the placement transform (aim point plus yaw, as today), with the segments built in that local space. Common args are unchanged: `angle`, `height`, `elev`, `nowalk`.
  - `half`: a one-sided straight ramp. Args: `length=6000`, `mirror=0`, `pitch=0`.
  - `chain`: three chained segments built with `ChainSegment`.
    - Args: `profile=two|one` (default two), `capjoins=1`. With `capjoins=0`, segments skip the caps at the joins; this is fallback (a).
    - S1: `P0 = 0`, straight to `(2000, 0, 0)`, `StartUp = MakeFreshStartUp`.
    - S2: end = S1 end + `1500·Forward + 1500·Right`, a 90° right turn.
    - S3: end = S2 end + `1000·Forward + 1000·Up(world)`, a quarter circle up to vertical. This is the landing-ramp test.
  - `wall`: requires the aim trace to hit a surface with `|ImpactNormal.Z| ≤ 0.3`; otherwise print `[Surf] Aim at a wall.` and spawn nothing.
    - Args: `length=4000`, `dir=right|left` (along the wall relative to the view), `profile=one|two` (default one).
    - The first segment runs along the wall with `MakeWallStart`. The actor is placed at the hit point with **no yaw** (identity rotation) and the frames are built in world-aligned space. Offset 1 cm off the wall along N to avoid z-fighting.
  - Every spawn prints `[Surf] Spawned <shape>: segments=<n> tris=<total> nowalk=<0|1> capjoins=<0|1>` to the console and `UE_LOG`.
- [ ] **Step 2:** Compile check passes, and `SurfRamps.Geometry.*` still passes.
- [ ] **Step 3:** Commit `feat(spike): half, chain and wall test ramps`.

### Task 4: In-game risk tests (user) and results

**Files:**
- Modify: `docs/TEST-RAMP-SPIKE.md`. Add sections 4–7 below, each with a **Result** line for the user to fill in.

- [ ] **Step 1: Write the checklist:**
  - **4. Joins:** run `Surf.SpawnTestRamp chain`, then `Surf.SpawnTestRamp chain profile=one`, and surf across both joins at speed. If it snags, repeat with `capjoins=0`.
  - **5. Unwalkable override:** compare `prism` with `prism nowalk=1`. Carve over the ridge repeatedly, watching for sticking or jitter, and collect the `[HL.Land]` lines (none are expected with `nowalk=1`).
  - **6. Vertical drop:** use `chain`. Get above the top of S3's vertical section, drop straight onto it, and record whether you come out horizontal. Run with `HL.Debug 1` and `HL.SurfNoFallDamage 0`, and collect the `[HL.Land]` and `[HL.Damage]` lines.
  - **7. One-sided and wall:** run `half`, `half mirror=1`, and `wall` on a foundation wall in both directions. Surf the face and check the back is flush against the wall.
- [ ] **Step 2:** Hand off to the user: deploy with Alpakit Dev and run 4–7.
- [ ] **Step 3:** Record the results in the doc, and choose a join fallback if one was needed. That decision feeds the plain-ramp plan, which gets written next.
- [ ] **Step 4:** Commit `docs: spike risk results`.
