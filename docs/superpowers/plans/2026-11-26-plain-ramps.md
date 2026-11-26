# Surf Ramps: Plain Ramp Buildable Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Six build-menu surf ramps (two-sided and one-sided, at 2/4/8 m), placed with the build gun. You pick a point on the ground or a wall, pull up to set the height, then draw smooth chained segments into the air. Each segment is a real buildable: it costs Concrete, can be dismantled, saves, and replicates.

**Architecture:** The placement math (drawing plane, ray intersection, segment validity, length) joins the existing pure, tested `SurfRampGeometry`. `ASurfRampBuildable` (C++) stores one segment and rebuilds its procedural mesh from it. `ASurfRampHologram` (C++, subclass of `AFGBuildableHologram`) runs the placement steps and previews the mesh. **All content is C++**: six buildable subclasses, descriptors, recipes, a schematic, and a native root `UGameWorldModule`. SML discovers native root modules (`FPluginModuleLoader::FindRootModulesOfType`), and the needed FG fields are `protected`, so no editor assets are needed. Icons and the menu category reuse FG assets by path.

**Tech Stack:** UE 5.6.1-CSS C++, SML 3.12, FactoryGame headers, `ProceduralMeshComponent`, UE automation tests.

**Spec:** `Mods/SurfRamps/docs/superpowers/specs/2026-11-26-surf-ramp-buildable-design.md`. Spike results: `Mods/SurfRamps/docs/TEST-RAMP-SPIKE.md`.

Paths are relative to `D:\OldPC_Backup\bckup\SatisfactoryModding\SatisfactoryModLoader\Mods\SurfRamps\` unless stated.

## Global Constraints
- The face angle is **55°** for all variants. Sizes are ridge heights **200 / 400 / 800 cm** (Small / Medium / Large). Variants are **TwoSided** and **OneSided**.
- Segment limits: chord **200–6000 cm**, bend **≤ 180°**.
- Recipe: **Concrete × 1 per 4 m** of segment, × **1 / 2 / 4** by size (S/M/L), with a minimum of 1. Produced in the build gun.
- Unlock: one free mod schematic (`ESchematicType::EST_Custom`, no cost, tech tier 0), available immediately.
- Ramps are **never walkable**: `FWalkableSlopeOverride(WalkableSlope_Unwalkable, 0)`.
- No clearance blocking. Ramps may pass through terrain and buildings.
- Frame type is `SurfRampGeometry::FRampFrame` (renamed from `FFrame`; see the spike ledger).
- `SurfRamps.uplugin`: set `"RequiredOnRemote": true` (content mod).
- HL hooks run only in the packaged game. In-game checks need **Alpakit Dev** (game closed, SML unticked, SurfRamps and HalfLifeMovement ticked). **Upward bends need HalfLifeMovement's uncommitted surf contact fix** (`ClipToContactPlanes`), so deploy both.
- Compile check: `Build.bat FactoryEditor Win64 Development -Project="...\FactoryGame.uproject" -WaitMutex`. It's blocked while the editor or Live Coding is open; ask the user to close the editor.
- Tests: `UnrealEditor-Cmd.exe "<...>\FactoryGame.uproject" -ExecCmds="Automation RunTests SurfRamps; Quit" -unattended -nopause -nullrhi -log`. Results go to `SatisfactoryModLoader\Saved\Logs\FactoryGame.log` (`Test Completed. Result={Success}`).
- **SurfRamps has no git repo.** Commit steps run only once the user approves a repo; until then, use the ledger at `.superpowers/sdd/<plan>/progress.md`.
- FG asset paths (verified present in the starter project's `Content/FactoryGame`):
  - Concrete: `/Game/FactoryGame/Resource/Parts/Cement/Desc_Cement.Desc_Cement_C`
  - Build gun: `/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun.BP_BuildGun_C`
  - Category: `/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/BC_Organization.BC_Organization_C`
  - Subcategory: `/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/Sub_Organisation/SC_Ramps.SC_Ramps_C`
  - Icon: `/Game/FactoryGame/Buildable/Building/Catwalk/UI/IconDesc_CatwalkRamp_256.IconDesc_CatwalkRamp_256` (small) and `..._512` (big). This is a placeholder icon *(my call)*.

## Deviations from the design (my calls, recorded here)
- **Content is C++, not an editor Python script.** The fields are `protected`, and SML finds native root modules, so this is fully reproducible with no asset clicking. The only cost is placeholder FG icons.
- **Build menu:** Organization → Ramps (`SC_Ramps`). That's where players look for ramps. The design allowed "Transport or nearest".
- **Snap radius 300 cm** (the design said ~2 m). It's easier to hit an end at speed.

## Review Focus
1. **Aiming at the sky or parallel to the drawing plane** (no intersection) must clamp to 6000 cm along the aim, never produce NaN or a point behind the player. Pinned in Task 2 (`DrawPlane`).
2. **Chaining from the START end of an existing ramp** (extending it backwards) must keep a one-sided ramp's face on the same side and the cross-sections identical at the join. Pinned in Task 2 (`ReverseEnd`).
3. **Too-short, too-long, or over-180° segments** must show the hologram red with a reason and must never construct. Pinned in Task 2 (`Validate`); the disqualifier wiring is checked in Task 6.
4. **Save → reload, and a second machine joining,** must rebuild identical geometry from the replicated or saved fields alone. The mesh must come only from `FSegment` + variant, never from hologram state. Pinned in Task 3 (`RampMeshFromState`); confirmed in-game in Task 6.
5. **Dismantling, then rebuilding from the open end it leaves,** must chain correctly (no stale "last built" end). Checked in Task 4 (end validated by trace) and confirmed in-game in Task 6.

---

### Task 1: Git repo (only with the user's OK)
- [ ] Ask. If yes: `git init -b main` in `Mods/SurfRamps`, `git add .`, commit `chore: test-ramp spike, design and plans`.

### Task 2: Placement math (pure + tests)

**Files:** Modify `Source/SurfRamps/Public/SurfRampGeometry.h` and `Private/SurfRampGeometry.cpp`. Test: `Private/Tests/SurfRampPlacementTest.cpp` (new).

**Interfaces (Produces):**
```cpp
namespace SurfRampGeometry {
  // Plane through P containing tangent T, turned about T to face the camera: N = ViewDir - (ViewDir.T)T, normalized.
  FVector DrawPlaneNormal(const FVector& T, const FVector& ViewDir, const FVector& Fallback = FVector::UpVector);
  // Aim ray onto plane (P,N); if parallel or behind, the point MaxReach along the ray.
  FVector AimOnPlane(const FVector& RayStart, const FVector& RayDir, const FVector& P, const FVector& N, float MaxReach = 6000.0f);
  enum class ESegmentError : uint8 { None, TooShort, TooLong, BendTooSharp };
  ESegmentError ValidateSegment(const FSegment& S, float MinChord = 200.0f, float MaxChord = 6000.0f, float MaxBendDeg = 180.0f);
  float SegmentLength(const FSegment& S, float SampleSpacing = 100.0f); // sum of sample distances
  // Chain from a segment's START going backwards: location P0, tangent -T0, Up = start's un-rolled Up, roll negated.
  FSegmentEnd ReverseStart(const FSegment& S);
  struct FRampShape { bool bOneSided = false; float FaceAngleDeg = 55.0f; float Height = 400.0f; bool bMirrored = false; };
  FMeshData MakeRampMesh(const FRampShape& Shape, const FSegment& S, bool bCapStart = true, bool bCapEnd = true);
}
```

- [ ] **Step 1: Failing tests** (`SurfRamps.Placement.<Name>`):
  - `DrawPlane`:
    - `DrawPlaneNormal((1,0,0), view (0,0,-1))` gives `(0,0,-1)` (from above, a horizontal plane).
    - With view `(0,1,0)` it gives `(0,1,0)` (from the side, a vertical plane).
    - With view parallel to T it returns `Fallback`.
    - `AimOnPlane`: a ray pointing away from the plane returns `RayStart + RayDir·6000`. A ray hitting the plane at 500 cm returns that point.
  - `Validate`:
    - A 150 cm chord gives `TooShort`, 7000 gives `TooLong`, a 3000 cm straight gives `None`.
    - A segment whose T1 is −T0 (exact 180°) gives `None`.
    - T0 = (1,0,0) with P1 = (−1000, 0, 100) (behind and above, a bend > 180° as acos underestimates it) gives `BendTooSharp`: a chord pointing back against T0 counts as too sharp.
  - `Length`: a straight 3000 cm segment gives 3000 ± 1. A quarter circle of radius 1000 gives 1571 ± 16.
  - `ReverseEnd`:
    - `ReverseStart` of a segment with Roll0 = 20 gives Tangent = −T0 and RollDeg = −20.
    - A segment chained from it with `bMirrored` flipped has a first-frame half-prism face whose world direction equals the original segment's first-frame face direction.
  - `RampMesh`:
    - TwoSided triangle count equals `Sweep(MakePrismProfile)` over the same path.
    - OneSided uses `MakeHalfPrismProfile(.., bMirrored)`.
- [ ] **Step 2:** Compile, then run the tests. Expected: they fail (missing symbols).
- [ ] **Step 3: Implement.** Notes:
  - `ValidateSegment` checks `(P1−P0).GetSafeNormal() · T0 < 0` as `BendTooSharp`, in addition to acos(T0·T1) > MaxBend + 0.5°.
  - `MakeRampMesh` = `Sweep(profile(Shape), MakeSegmentPath(S), caps)`.
- [ ] **Step 4:** Run `SurfRamps.Placement` and `SurfRamps.Geometry`: all pass.
- [ ] **Step 5:** Commit `feat(geometry): placement math, segment validation, ramp mesh`.

### Task 3: `ASurfRampBuildable` and its six variants

**Files:** Create `Public/SurfRampBuildable.h` and `Private/SurfRampBuildable.cpp`. The variants go in the same files: `ASurfRamp_TwoSided_S/M/L` and `ASurfRamp_OneSided_S/M/L`, whose constructors set the shape.

**Interfaces:**
- Consumes: Task 2 `FSegment`, `FRampShape`, `MakeRampMesh`, `GetSegmentEnd`, `ReverseStart`.
- Produces:
```cpp
UCLASS(Abstract) class SURFRAMPS_API ASurfRampBuildable : public AFGBuildable {
public:
  void SetSegment(const SurfRampGeometry::FSegment& WorldSeg, bool bMirrored); // called by the hologram before spawn finishes
  SurfRampGeometry::FSegment GetWorldSegment() const;
  SurfRampGeometry::FSegmentEnd GetOpenEnd(bool bEnd) const; // bEnd=false -> ReverseStart
  bool IsOneSided() const; bool IsMirrored() const; float GetProfileHeight() const;
  static SurfRampGeometry::FMeshData BuildMeshFromState(const FSegment& LocalSeg, const FRampShape& Shape); // pure, tested
protected:
  UPROPERTY(SaveGame, ReplicatedUsing=OnRep_Segment) FVector mP0; FVector mT0; FVector mP1; FVector mT1; FVector mStartUp; float mRoll0; float mRoll1; bool mMirrored; // local space
  UPROPERTY(EditDefaultsOnly) bool mOneSided = false; float mFaceAngleDeg = 55; float mProfileHeight = 400;
  UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> mRampMesh;
};
```
  Each listed field is its own `UPROPERTY(SaveGame, ReplicatedUsing=OnRep_Segment)`.

- [ ] **Step 1: Failing test** `SurfRamps.Buildable.RampMeshFromState`: `BuildMeshFromState(seg, shape)` equals `MakeRampMesh(shape, seg)` (same vertex count and first/last vertices). This pins Review Focus #4: the mesh comes from saved state only.
- [ ] **Step 2:** Compile. Expected: it fails.
- [ ] **Step 3: Implement.**
  - **Actor transform:** translation = world P0, rotation = identity. `SetSegment` stores local = world − P0.
  - **Mesh rebuild:** in `BeginPlay` and `OnRep_Segment`. Same component setup as `ASurfRampTestActor`: complex-as-simple, block-all, `SetWalkableSlopeOverride(Unwalkable)`, no nav.
  - **Material:** `UMaterial::GetDefaultMaterial(MD_Surface)` until a nicer FG material is chosen (spec: builder's call).
  - **Lightweight instances:** `DoesContainLightweightInstances_Native()` returns false.
  - **Replication:** `GetLifetimeReplicatedProps` for all the segment fields.
  - **Variants:** each constructor sets `mOneSided`, `mProfileHeight` (200/400/800), `mHologramClass = ASurfRampHologram::StaticClass()` (Task 4; forward-declare, then fill in when Task 4 lands), and `mDisplayName`/`mDescription` (e.g. "Surf Ramp (Two-Sided, Medium)").
- [ ] **Step 4:** Compile, run `SurfRamps`. All pass.
- [ ] **Step 5:** Commit `feat: surf ramp buildable + variants`.

### Task 4: `ASurfRampHologram`

**Files:** Create `Public/SurfRampHologram.h` and `Private/SurfRampHologram.cpp`.

**Interfaces:**
- Consumes: Tasks 2–3.
- Produces: `UCLASS() class SURFRAMPS_API ASurfRampHologram : public AFGBuildableHologram`.

**Behavior.** Every rule is from the design's "Hologram" section; this lists only the decisions:
- **State:** `enum class EStep : uint8 { Start, Height, End }` plus the current `FSegment`, `bMirrored`, `bChained`, and `bWallStart`.
- **`SetHologramLocationAndRotation(hit)`:**
  - **Start step:**
    - If `hit.GetActor()` is an `ASurfRampBuildable` and the hit is within **300 cm** of one of its open ends: preview a chain from that end (`GetOpenEnd`), inheriting `bMirrored`. Flip `bMirrored` when chaining from the START end.
    - Else if `|ImpactNormal.Z| ≤ 0.3`: wall start (`MakeWallStart`, along = `ImpactNormal × Up`, oriented to the view's right).
    - Else: ground start.
  - **Height step:** `AimOnPlane` against a vertical plane through the start, facing the camera.
  - **End step:** `AimOnPlane` against `DrawPlaneNormal(T0, viewDir)` through P0 (wall start: the wall plane), plus `mScrollOffset · N`. For a fresh first segment, T0 = chord and T1 = chord.
  - Every frame, set the actor location to the hologram anchor (P0) and rebuild the preview `UProceduralMeshComponent` with `MakeRampMesh`.
- **`DoMultiStepPlacement`:**
  - Start → (Height, unless chained or a wall start) → End. Returns true from End only when `ValidateSegment == None`.
  - On true, remember the built end (`GetSegmentEnd`) in a file-static `TOptional<FSegmentEnd>` plus `bMirrored`. The next hologram's `BeginPlay` starts chained from it if a trace finds an `ASurfRampBuildable` end within **5 cm** of it. Otherwise it starts fresh (Review Focus #5).
- **`Scroll(delta)`:** in the End step, `mScrollOffset += delta · 100` cm. **`ScrollRotate(delta, step)`:** End-step roll `±5°`. **Flip:** toggle `bMirrored` via the rotate input FG routes to holograms. Confirm which input that is in `FGHologram.h` (`ScrollRotate` vs `Scroll`) and record it as a ruling.
- **Validation:** `CheckValidPlacement` calls `AddConstructDisqualifier(UFGCDInvalidPlacement::StaticClass())` for any `ESegmentError`. Override `CheckValidFloor` to a no-op (ramps float) and skip clearance.
- **Cost:** `GetBaseCostMultiplier` = `max(1, round(SegmentLength/400)) × {1,2,4}[size]`.
- **`ConfigureActor(inBuildable)`:** `Cast<ASurfRampBuildable>(inBuildable)->SetSegment(worldSeg, bMirrored)`.
- **Multiplayer:** `SerializeConstructMessage(ar, id)` serializes P0, T0, P1, T1, StartUp, Roll0, Roll1, bMirrored. The server re-runs `ValidateSegment` before constructing.
- **Hologram material:** if FG's `SetPlacementMaterialState` doesn't reach the procedural mesh, override it and set `mValidPlacementMaterial`/`mInvalidPlacementMaterial` on the preview mesh.

- [ ] **Step 1:** Implement (engine-coupled; the pure parts were tested in Task 2).
- [ ] **Step 2:** Compile clean, and `SurfRamps` tests still all pass.
- [ ] **Step 3:** Commit `feat: surf ramp hologram (ground/wall start, height, chained arcs, roll, flip)`.

### Task 5: Content in C++ (descriptors, recipes, schematic, root module)

**Files:** Create `Public/SurfRampContent.h` and `Private/SurfRampContent.cpp`. Modify `SurfRamps.uplugin` (`RequiredOnRemote: true`, `VersionName`/`SemVersion` `0.1.0`).

**Interfaces:** For each of the six variants `V`:
- `UDesc_SurfRamp_V : UFGBuildingDescriptor`, which sets `mBuildableClass`, `mDisplayName`, `mDescription`, `mSmallIcon`/`mPersistentBigIcon`, `mCategory`, `mSubCategories`, and `mMenuPriority`.
- `URecipe_SurfRamp_V : UFGRecipe`, which sets `mDisplayName`, `mIngredients = {Concrete ×1}`, `mProduct = {Desc ×1}`, and `mProducedIn = {BuildGun}`. The per-length and per-size scaling comes from Task 4's multiplier.

Plus:
- `USchematic_SurfRamps : UFGSchematic`: `mType = EST_Custom`, `mTechTier = 0`, and `mUnlocks = { UFGUnlockRecipe(all six recipes) }`. Create the unlock with `CreateDefaultSubobject<UFGUnlockRecipe>` and call `Init(...)`.
- `USurfRampsGameWorldModule : UGameWorldModule`: `bRootModule = true`, `mSchematics = { USchematic_SurfRamps }`.
- Class references to FG assets via `ConstructorHelpers::FClassFinder` / `FObjectFinder` with the Global Constraints paths.
- If a needed field turns out to be `private`, use SML AccessTransformers (`Config/AccessTransformers.ini`, `Friend` entries) and record it as a ruling.

- [ ] **Step 1:** Implement.
- [ ] **Step 2:** Compile clean.
- [ ] **Step 3: Editor smoke check.** With the editor closed, run `UnrealEditor-Cmd ... -ExecCmds="TestPluginModuleLoader; Quit"` (SML's exec in `Mods/SML/Source/SML/Private/ModLoading/PluginModuleLoader.cpp`). Expected log line: `[SurfRamps] /Script/SurfRamps.SurfRampsGameWorldModule - Superclass: ...`.
- [ ] **Step 4:** Commit `feat: build menu content (6 ramps, recipes, schematic, root module)`.

### Task 6: In-game verification (user, Alpakit)

**Files:** Create `docs/TEST-BUILDABLE.md`, with a **Result** line per item:
1. **Build menu:** six "Surf Ramp" entries are under Organization → Ramps, unlocked from the start, costing Concrete.
2. **Placing a ramp:**
   - Ground start → height → end.
   - Keep chaining: the next segment starts at the last end automatically, and cancel stops.
   - Draw from the side to bend up to vertical.
   - Too short, too long, or bent behind turns the hologram red and won't build.
3. **Wall and flip:** start on a foundation wall, then use one-sided flip and roll.
4. **Extending:** snap to an existing ramp's end, and to its start (the face must stay on the same side).
5. **Surfing:** straight, curved and vertical-bend ramps feel like the spike, and you can't stand on a ramp.
6. **Dismantle and save:** dismantle refunds Concrete. Save, reload, and check the ramps are identical. Dismantle a middle segment, then rebuild from the open end.
7. **Multiplayer (optional):** a client can build. Only the host surfs, as expected.

- [ ] **Step 1:** Write the checklist.
- [ ] **Step 2:** Hand off to the user.
- [ ] **Step 3:** Record the results, fix any findings test-first, and commit `docs: buildable test results`.
