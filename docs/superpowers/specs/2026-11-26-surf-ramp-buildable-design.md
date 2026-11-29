# Surf Ramp buildable: design

Date: 2026-11-26. Mod: `SatisfactoryModLoader/Mods/SurfRamps` (depends on HalfLifeMovement).
Background: `HalfLifeMovement/docs/superpowers/specs/2026-11-25-surf-ramps-viability.md`; the test
spike is in `SurfRamps/docs/TEST-RAMP-SPIKE.md`.

## Intent

A Satisfactory building that is a **surf ramp drawn as a free 3D spline**. It's for HL-style
surfing, and as a long-distance transport method: launch pads (or the player's own speed) send
you flying, and ramps let you land safely by surfing vertical speed into horizontal speed. The
player builds the shapes: curves, drops, and landing ramps that bend up to vertical. The tool
only has to make drawing a smooth prism path in the air easy.

**What the spike proved (2026-11-26):** a triangular prism swept along a path, as **one welded
procedural mesh with complex-as-simple collision**, surfs "pretty much perfect out of the box".
That includes a curve made of ~1 m facets. The geometry approach is settled.

## Goals
- A build-menu buildable, "Surf Ramp", placed with the build gun, that costs materials, can be
  dismantled, saves with the world, and replicates (others see it).
- Placement as the user described it: **pick a point on the ground, pull the cursor up to set
  the height, then draw the ramp segment by segment into the air, like pipes but with no need
  to ground any point.**
- Smooth by default. Each new segment continues tangent to the previous one, with no kinks at
  the joins, and the ramp can bend all the way to vertical and past it.
- **Two variants × three sizes** (user, 2026-11-26):
  - **Two-sided** (the full prism: two faces meeting at a ridge).
  - **One-sided** (a half prism: one surf face and a flat vertical back). One-sided ramps
    are the natural choice for mounting on walls.
- **Wall mounting** (user): both variants can start on a wall and be drawn along it. A
  one-sided ramp sits with its flat back flush against the wall.
- **Boosters** (user): ramps can add acceleration, tiered **Mk1–Mk4 like conveyor belts and
  costing the same ingredients**.
- Adjusting the face angle while placing is a nice extra, not required.

## Non-goals (MVP)
- Other cross-sections (landing, half-pipe). Players get those shapes by drawing the path.
- Separate launch pads. The vanilla jump pad covers launching for now.
- Joining two existing ramp ends into a closed loop, or editing a placed ramp. Players
  dismantle and rebuild instead.
- Surfing for clients in multiplayer. HalfLifeMovement is host-only, and the ramps exist for
  everyone but only the host surfs them.
- Blueprint-designer and blueprint (copy/paste) support.

## Anti-goals (it fails even if it "works")
- A booster that fights the player: one that slows a player who is already faster than its cap,
  or one whose push is lost or doubled because it disagrees with HL's surf velocity.
- Ramps that snag the player: seams, steps, or box-proxy collision.
- Visible kinks or twist flips where the path goes vertical.
- A ramp the player can *stand* on and take fall damage from. Surf ramps are never floors.

## Constraints
- HalfLifeMovement hooks run only in the packaged game (Alpakit), never in PIE. Placement and
  geometry can be checked in the editor; surfing needs Alpakit.
- `FSplinePointData` (engine) has no roll, so the ramp keeps its own point struct.
- Content assets (descriptor, recipe, schematic, BP subclasses, icon) are required for a build
  menu entry. The editor has PythonScriptPlugin and EditorScriptingUtilities enabled
  (`FactoryGame.uproject`). `Mods/GameFeatures/ExampleMod/Content/Buildings/ExampleBuilding` is
  the reference for asset setup.
- `RequiredOnRemote` must become `true`, because this is a content mod.

## Approaches considered (user picked A)
- **A. Our own spline hologram on the build gun.** *(Chosen.)* Custom placement steps, a native
  buildable, menu, cost, dismantle, and save. The cost is editor content work.
- **B. Reuse `AFGPipelineHologram`.** Rejected. It brings pipe connections, automatic poles,
  the 56 m `mMaxSplineLength`, and ground-bound routing, which fight free placement in the air.
- **C. A separate tool or console commands with our own save system.** Rejected. It doesn't
  feel native: no menu, no cost, no dismantle.

Implementation note (builder's call, recorded): the hologram subclasses
**`AFGBuildableHologram`** directly rather than `AFGSplineHologram`. That class's value is its
`FSplinePointData` array and build-step enum, but the array has no roll and the steps are
pipe-shaped. We own both instead and stay off FG internals that may change between updates.

## Design

### Shape model (pure, unit-tested: `SurfRampGeometry`)
- **Segment = one buildable**, the same as a pipe piece. A segment is a cubic Hermite curve
  between two points, P0 and P1, with tangents T0 and T1. Each end also has a **roll** (degrees).
- **Circular-arc tangent rule:** given the start point and start direction (inherited from the
  previous segment) and an end point, the end tangent is the start tangent reflected across the
  perpendicular to the chord. The segment is then a circular arc, as near as Hermite allows,
  tangent to the previous one. A chain of segments is G1-continuous by construction, which is
  the "noodle" feel. The **first** segment of a fresh ramp is straight (T0 = T1 = chord).
- **Frames with no flips:** sample the curve every ~100 cm, by arc length, and carry the
  orientation along with **rotation-minimizing frames** (the double-reflection method) from the
  start frame's Up vector. Then add the roll, interpolated linearly between the end rolls. This
  is what lets the prism go to vertical and past it with the faces staying surfable and no
  sudden 180° twist.
- **Start frame:** for a chained segment, it's exactly the previous segment's end frame (Up
  vector plus roll), so the cross-sections match bit-for-bit at the join. For a fresh ramp, Up
  is world Up made perpendicular to T0. If T0 is near vertical, use the player's facing
  direction instead.
- **Profiles:**
  - **Two-sided:** `MakePrismProfile(FaceAngleDeg, Height)` from the spike.
  - **One-sided:** a new `MakeHalfPrismProfile(FaceAngleDeg, Height)`, a right triangle:
    `(0,0) → (H/tanA, 0) → (0,H)`, CCW. The vertical back is at Right = 0, the face goes down
    toward +Right, and the base is flat. A per-segment **bMirrored** flag mirrors it so the face
    goes toward −Right; this is needed to choose which side of a wall or path the face is on.
  - Both are swept with the spike's `Sweep` (one welded strip per profile edge, end caps). Caps are kept, because the face of a
  joined end is hidden inside the next segment's cap, which is harmless.
- Limits (builder may tune): a segment is 2–60 m of chord, and the bend (angle between start and
  end tangent) is at most 180°, at which point the arc is a half-circle.

### Buildable: `ASurfRampBuildable : AFGBuildable`
- `UPROPERTY(SaveGame, Replicated)`: P0, T0, P1, T1, StartUp, Roll0, Roll1, bMirrored. Stored in
  actor-local space, with the same pattern as `AFGBuildablePipeBase::mSplineData`.
- `UPROPERTY(EditDefaultsOnly)`: bOneSided, FaceAngleDeg, ProfileHeight, BoostTier (0 = none,
  1–4), Material. These are set per BP class (see Variants).
- A `UProceduralMeshComponent` is rebuilt from the saved data on `BeginPlay` and on rep-notify:
  complex-as-simple, block-all, no nav.
- Its `FWalkableSlopeOverride` is **`WalkableSlope_Unwalkable`**, so the player can never
  "land" on a ramp, not even on the ridge or on a joint. *(My call. This is the anti-goal above,
  and it should also stop the dunes-style mid-surf fall damage on ramps. It's conditional on the
  spike-extension test below, and confirmed with the HL.Debug logs.)*
- Not a lightweight instance (`DoesContainLightweightInstances_Native` stays false).
- It exposes its **end frames** (location, tangent, Up, roll at each end) so the hologram can
  snap to them and chain.

### Hologram: `ASurfRampHologram : AFGBuildableHologram`
Placement steps (`DoMultiStepPlacement`). "Click" means the build gun's primary action.
1. **Start:** aim at any surface and click. If the aim hits within ~2 m of an existing ramp's
   **open end**, snap to it: the start point, tangent and frame are inherited, and step 2 is
   skipped.
   - **Wall start:** if the aim hits a near-vertical surface (impact normal Z within ±0.3), the
     start point is on the wall at the click, and step 2 is skipped (the height is where you
     clicked). The ramp's start frame is oriented so that **Right = the wall normal** (pointing
     away from the wall) and Up is as close to world up as possible. A one-sided ramp's flat
     back then sits flush on the wall, with its face sloping away from it. A two-sided ramp is
     half-buried in the wall, which is allowed (no clearance blocking). For the first segment,
     the drawing plane (step 3) is the **wall plane**, so the ramp runs along the wall. After
     that, normal chaining rules apply; staying on the wall just means drawing along it.
2. **Height (fresh ground starts only):** looking up or down raises or lowers the start point.
   The aim ray is intersected with a vertical plane through the start point that faces the
   camera. Click to confirm. A height readout shows how far the point is above the ground.
- **Flip (one-sided only):** the build gun's rotate input toggles `bMirrored` for the current
  segment (which side the face is on). Chained segments inherit it, so the face doesn't swap
  sides at a join.
3. **End point:** the aim ray is intersected with the **drawing plane**. That plane passes
   through the start point, *contains the start tangent T0*, and is turned about T0 to face the
   camera as much as possible: its normal is the camera view direction with its T0 component
   removed. *(My call, from the builder check. A fixed horizontal plane can't draw climbs: a
   point straight above the start makes a 180° U-turn under the arc rule.)* In practice:
   - Look at the ramp from above or behind and the plane is near-horizontal, so you draw turns.
   - Look from the side and the plane is vertical along the ramp, so you draw climbs and dives.
     A quarter-circle from flat to vertical is "end point as far up as it is ahead".
   - After a vertical segment the plane still contains the (vertical) tangent, so the next
     segment carries on naturally.
   - The **mouse wheel offsets the end point along the plane normal** in steps (default 1 m),
     for fine adjustment out of the plane.
   - If the ray is parallel to the plane or hits behind it, clamp to the 60 m limit along the
     aim direction.
   - The preview shows the arc and the prism live. Click to **build the segment**.
4. **Chain:** the hologram immediately starts the next segment from the new end, inheriting its
   frame. That's step 3 again. Cancel (the build gun's normal cancel or right-click) stops
   chaining.
- **Roll:** a modifier plus the wheel changes the roll at the end point (default 5° steps). The
  exact modifier depends on what FG's hologram input exposes (`Scroll`, `ScrollRotate`). This is
  the builder's call, to be verified.
- **Vertical sections:** from the side, place the end up-and-ahead. Equal rise and run gives a
  90° bend that ends vertical.
- **Multiplayer building** *(my call)*: clients can build ramps like any FG building. The
  hologram's placement state (points, tangents, StartUp, rolls, snapped-to ramp) goes through
  `SerializeConstructMessage` / `PostConstructMessageDeserialization`, and the server rebuilds
  and re-validates it. A build-menu entry that silently fails for clients would be a broken
  building. (Surfing stays host-only. That's HalfLifeMovement's limit, not this mod's.)
- **Invalid placement:** segments that are too short, too long or bent too far turn the
  hologram red, with the reason shown (FG construct disqualifiers).
- **Clearance:** ramps may pass through terrain and other buildings in the MVP, with no
  clearance blocking. Surf maps need overlaps, and it avoids fighting FG's clearance system.
- **Cost:** `GetBaseCostMultiplier` scales the recipe by segment length, as pipes do.

### Variants, recipe, unlock
- **Six ramp entries** (user: 2 variants × 3 sizes). Each is one BP subclass, descriptor and
  recipe:
  - Variants: **Two-sided** and **One-sided**.
  - Sizes *(my call)*: **Small 2 m, Medium 4 m, Large 8 m** ridge height.
  - All at a **55° face angle** *(my call)*.
- Recipe *(my call)*: Concrete, ×1 per 4 m of segment, scaled further by size (×1 / ×2 / ×4).
  Built with the build gun.
- Unlock *(my call)*: a free mod schematic, available immediately. It's registered through the
  mod's root `GameWorldModule` (`mSchematics`).
- Build menu: a "Surf Ramps" subcategory under Transport, or the nearest category FG exposes to
  mod descriptors.
- Material: an existing FG concrete or foundation material if it can be referenced, otherwise
  the engine default. Boosters get a tier-tinted variant with direction chevrons.
- Adjusting the face angle while placing comes later, after the MVP.

### Boosters (user: "mirror belts, Mk1–4, same ingredients")
- **Booster Mk1–Mk4 are build-menu entries that upgrade an existing ramp segment**, the way
  building a higher conveyor tier over a belt upgrades it. Aim at any ramp segment (any variant
  or size) and build. The segment becomes a MkN booster with the same geometry. It's charged
  the **same ingredients as Conveyor Belt MkN, scaled by segment length the way belts are**, and
  the previous booster tier's cost is refunded. Building over a booster with a different tier
  changes its tier. This keeps the menu at 6 ramps + 4 boosters, instead of 24 entries.
  - *Mechanism is the builder's call:* FG's upgrade flow (`TryUpgrade` / `GetUpgradedActor` /
    `Upgrade_Implementation`, spawning a replacement of the **target's** class with the tier
    set), or an in-place tier change. `BoostTier` and `bBoostReversed` are therefore
    **per-instance `SaveGame`/replicated** properties, not per-class.
  - Ingredients are read from the vanilla belt recipes (`Recipe_ConveyorBeltMk1..4`), so they
    match exactly and follow game balance changes.
- **Unlock:** Booster MkN becomes available when the vanilla Conveyor Belt MkN recipe is
  unlocked (`UFGRecipeUnlockedDependency`), the same progression as belts.
- **Behavior:** while the player is in contact with a booster segment, accelerate them along
  the segment's drawing direction (P0→P1 tangent at the contact point, projected onto the
  contacted face). Stop once the speed along that direction reaches the tier's cap. Speeds are
  *my call, to tune*:
  - Acceleration: 1500 cm/s² for every tier.
  - Speed caps: **Mk1 1500 · Mk2 2500 · Mk3 3500 · Mk4 5000 cm/s**.
  - Faster players are never slowed down.
- **Direction:** the push follows the direction the segment was drawn. The rotate input while
  placing the booster upgrade reverses it (`bBoostReversed`). Chevrons show the direction.
- **Phase:** boosters come **after** plain ramps, because they need the HalfLifeMovement change
  below.

### HalfLifeMovement interaction
- **Plain ramps need no HalfLifeMovement change.** At 55°, ramps are steeper than
  `HL.WalkableFloorAngle` (35°) anyway, and the unwalkable override makes that unconditional.
  SurfRamps can ship with plain ramps on HL 1.0.x.
- **Boosters need HL 1.1.0.** HL's surf integration carries its own velocity (`GHLSurfVel`)
  while you're on a ramp and overwrites `CharacterMovement->Velocity` every frame, so any push
  from outside is lost. HL must export a small API (`HALFLIFEMOVEMENT_API`, new public header):
  - `bool HLGetRampContact(const ACharacter*, FHitResult& Out)` returns the latest surf contact:
    HL's surf floor trace **or** the last `SlideAlongSurface` hit, within ~0.1 s. The second
    source is needed because the floor trace skips near-vertical faces (N.Z ≤ 0.1), which the
    vertical part of a landing ramp is.
  - `void HLAddVelocity(ACharacter*, const FVector& DeltaV)` adds to both the movement
    component's velocity and the surf integration's carried velocity.

  SurfRamps then depends on the `HalfLifeMovement` module (Build.cs) and on `^1.1.0`
  (.uplugin). A world subsystem ticks the local player, checks the contact's owner for a
  booster, and calls `HLAddVelocity`.
- The HL.Debug `[HL.Land]` and `[HL.Damage]` logging (added 2026-11-25, uncommitted in the
  HalfLifeMovement repo) is how the fall-damage question gets answered on real ramps.

### Content creation
- Assets:
  - `Build_SurfRamp_{TwoSided,OneSided}_{S,M,L}`: BP children of `ASurfRampBuildable` with
    `mHologramClass` set to the hologram.
  - `Build_SurfBooster_Mk1..4` and their hologram/recipe setup, as the upgrade mechanism needs.
  - `Desc_*` and `Recipe_*` for each.
  - `Schematic_SurfRamps`, plus `Schematic_SurfBooster_Mk1..4` with the belt-recipe
    dependency.
  - `RootGameWorld_SurfRamps`.
  - Icons.
- These are made with an **editor Python script** checked into the repo
  (`Scripts/create_assets.py`), so they're reproducible and need minimal clicking. The fallback
  is a step-by-step manual checklist for the user.

## Risks to retire before the hologram (spike extension, first step of the plan)
Two things the spike hasn't proven yet. Both get tested with the console spike **before** any
hologram work, because a failure changes the architecture:
1. **Joins between separate actors.** A chain is several meshes meeting at a shared
   cross-section, with caps on the join plane. Add `Surf.SpawnTestRamp chain`, which spawns 2–3
   separate segment actors built with the real chaining rules (curved, plus one through
   vertical), and surf across the joins. *Fallbacks, in this order (my call):* (a) skip the
   cap on an end that was chained at build time; (b) overlap each segment ~2 cm into the next;
   (c) as a last resort, merge a chain into one actor and mesh, which loses per-segment
   dismantle.
2. **The unwalkable override.** Surf a `nowalk=1` prism and carve over the ridge. If the
   override hurts surfing (stuck or jittering on the ridge), drop it and rely on geometry alone.
   55° faces are unwalkable at HL's 35° anyway, so the ridge is the only remaining risk, and it
   then becomes a HalfLifeMovement fix (normal-impact fall damage), not a ramp fix.
3. **Surfing near-vertical sections.** HL's surf floor trace ignores faces with N.Z ≤ 0.1, so
   on the vertical part of a landing ramp only UE's slide (plus HL's `SlideAlongSurface` clip)
   is active. The chain test includes a flat-to-vertical bend: drop straight down onto it and
   check you come out horizontal. If you don't, the fix is in HalfLifeMovement: widen the
   surf-contact detection to `SlideAlongSurface` hits, which is the same contact source the
   booster API needs.
4. **One-sided profile and wall start.** Add `Surf.SpawnTestRamp half` (with `mirror=1`) and a
   wall-start placement to the spike, and check surfing the face of a one-sided ramp against a
   wall.

## Testing
- **Unit (UE automation, `SurfRamps.Geometry.*`):** the arc-tangent rule (tangency and the
  half-circle limit); rotation-minimizing frames (orthonormal, no flip through vertical, and a
  frame that goes up to vertical and back matches the expected twist); chained segments sharing
  an identical boundary cross-section; the half-prism profile and its mirror; the wall-start
  frame (Right = wall normal); the booster push (direction, cap, never slowing a faster player);
  and the existing sweep (triangle winding and closed caps).
- **Editor (no HL needed):** placement steps, preview, snapping, cost, dismantle, save/load.
- **In-game checklist (Alpakit):** surf straight, curved, banked and vertical ramps; check the
  joins between chained segments for snags; run a landing-ramp drop with `HL.Debug 1` and
  `HL.SurfNoFallDamage 0` to collect `[HL.Land]` and `[HL.Damage]` lines; mount one-sided ramps
  on a wall and surf them; upgrade segments to Booster Mk1–4 and check the push, its
  direction, the reverse toggle, the costs and refunds, and the unlock gating; and save, reload
  and check the ramps and booster tiers are intact.

## Build order
1. Spike extension: retire the four risks above.
2. Plain ramps: geometry, buildable, hologram (ground start, wall start, chaining, flip, roll),
   content assets for the 6 entries. **Needs the HL surf contact fix (2026-11-26: clip against real contact normals, else upward bends cannot be climbed), so SurfRamps ships with or after that HL release.**
3. HalfLifeMovement 1.1.0: the ramp-contact and add-velocity API. This is also where the
   fall-damage fix lands, if the ramp tests show it's still needed. **Also in 1.1.0 (user,
   2026-11-26): fix jumping off conveyor belts.** In vanilla, jumping from a moving belt carries
   the belt's velocity into the jump (it's additive). With HL movement that carry is missing.
   HL's `CalcVelocity` hooks subtract the belt velocity (`GHLBeltVelocity`) before the HL ground
   model and add it back afterward. The likely cause is that on the jump frame, or the first
   airborne frame, the belt part is never handed to the airborne velocity. To be root-caused with
   HL.Debug before fixing.
   Expected result: leaving a belt by jumping keeps `ground HL velocity + belt velocity`, as in
   vanilla.
   **Resolved 2026-11-28, no change needed:** a per-frame trace of belt jumps showed the airborne
   velocity is exactly own + belt and holds through the air (e.g. standing on a (86,224) belt ->
   (86,224) airborne), and an in-game A/B against `HL.Enabled 0` felt the same. The belt work is
   not part of 1.1.0.
4. Boosters Mk1–4.

## Left to the builder
- Exact input bindings for height steps and roll (whatever FG's hologram input exposes).
- Snap radius, readout widget, step sizes, and the length and bend limits.
- How the content-creation script sets FG class defaults, and a fallback if a property isn't
  scriptable.
- Whether the test-ramp console command stays as a debug tool. Recommendation: keep it.

## Open items: visual pass (user, 2026-11-27)
Ramps currently render with the engine's default grey material and use the catwalk-ramp icon as a
placeholder.
1. **Material.** Either use an existing FG material instance or make one. Candidates in FG content:
   `Buildable/Building/Foundation/ConcreteSet/MI_Ramp_Concrete` and `MI_Foundation_Concrete`, plus
   their `_BF` build-effect twins, and the Ficsit and Asphalt sets. They're tiling world-aligned
   materials, so our generated UVs (cm / 400) should tile sensibly. To verify:
   - **Normal maps need tangents.** The procedural mesh is currently created without tangents, so
     generate them per strip, along the path direction.
   - **The build effect** may need the `_BF` variant during construction.
2. **Paint-tool compatibility.** `AFGBuildable` drives painting through `mAllowColoring`,
   `mAllowPatterning`, `mSwatchGroup` / `mDefaultSwatchCustomizationOverride`, and
   `ApplyMeshPrimitiveData()`, which writes the swatch colours into mesh custom primitive data. To
   verify:
   - **The FG material must read those colour slots.** The FactoryBaked-family instances do.
   - **`ApplyMeshPrimitiveData` must reach our `UProceduralMeshComponent`.** If it only walks
     static or instanced meshes, override `ApplyCustomizationData_Native` and copy the primitive
     data onto the ramp mesh.
   - **Turn coloring on:** set `mAllowColoring` and a swatch group in the variant constructors.
3. **Build-menu icons (user).** Six building icons (or two shared, one per section) and a section
   icon. They're textures, so they need to be imported into the mod's Content folder. That's the
   only editor asset work left; `SurfRampContent` loads them by path instead of the catwalk
   placeholder.
4. **Build effect (user, 2026-11-27).** When a vanilla building is constructed, a blue hologram
   turns into the real material with a sweep that rises vertically. FG drives this from
   `AFGBuildable::PlayBuildEffects`, which uses an `AFGBuildEffectActor` and
   material-swap data (the `_BF` material twins, e.g. `MI_Ramp_Concrete_BF`). It almost certainly
   only handles FG's static and instanced meshes, so our procedural ramp mesh currently just
   appears. Options, to investigate:
   - (a) find how the build-effect actor gathers meshes, and register or expose ours;
   - (b) run our own version: put `MI_Ramp_Concrete_BF` on the ramp mesh while it's being built,
     animate its reveal parameter (the name needs finding, e.g. from the material's parameter
     list), then switch to the normal material.
5. **End caps aren't tile-aligned yet** (they use plain cm / 400 UVs). Fix in the same pass if the
   mismatch is visible.
6. **Material sets (user, 2026-11-27).** Ramps should start with the base FICSIT ramp texture
   (`FicsitSet/MI_Foundation_FicsitSet_Ramp_01`), and the player can switch them to Concrete,
   Asphalt, Polished Concrete or Grip Metal in the customizer, like vanilla foundations.
   **Switching changes only the texture, never the segment's shape.**
   - FG's material customization maps a buildable class to a recipe for each material
     (`UFGFactoryCustomizationDescriptor_Material::mBuildableMap` / `AddType`) and swaps the class.
     A plain swap would lose the segment, so either the segment data has to carry across the swap,
     or the ramp handles `CustomizationData.MaterialDesc` itself by swapping its render material
     in place.
   - The trim mapping (`FTrimLayout`) was measured on `TX_ConcreteRamp_BC`. Check that the other
     sets' ramp textures (Ficsit, Asphalt, PolishedConcrete, GripMetal) use the same layout; FModel
     PNG exports are needed.

## Rule changes from play-testing (2026-11-27)
- **Ramps never roll about their direction of travel.** The sideways axis is always horizontal,
  so the ridge points up and the faces keep their true slope. A ramp goes upside down only by
  being drawn through vertical. (Replaces the rotation-minimizing frames.)
- **A single segment may not curve past vertical**, up or down: its steepest point must be at one
  of its ends. This replaces "bend ≤ 180°". Loops are built from chained quarter circles. A
  segment that starts vertical always curves in a vertical plane, so it rolls over cleanly.
- **Steep ends (more than about 70°) snap into the start's vertical plane**, so climbs and dives
  don't twist as they approach vertical.
- **The preview stops at vertical.** When the aimed end would curve to vertical or past it, the
  end is cut where the arc points exactly straight up (or down). The preview never shows more ramp
  than can be built, and a steep end is exactly vertical, so the next quarter chains into a loop.
- **Extending from a vertical end keeps the loop.** The segment stays in the loop's plane (from the
  end's frame) and stops at horizontal: one quarter, ending at the top or bottom of the loop. Aiming
  below or behind (e.g. at the ground from the top) gives the quarter that reaches the aim's
  distance along the loop plane, instead of an arc that wraps around.
- **The end being drawn can snap onto another ramp's open end.** Aiming near one joins the new
  segment to it (end tangent = that ramp's direction, reversed). One click builds the segment, and
  then placement starts fresh.
  It never snaps onto the ramp being extended from (its own other end).
- **Anything steep turns at most a quarter.** A segment steeper than ~70° anywhere may turn at most
  ~100° in total, however it was drawn (backstop for snaps that would need a wrap-around curve).
- **The wheel turns direction** (start yaw, then end yaw) instead of rolling the ramp. Pulling
  the end to the far side of the start flips the start direction.
- **Placement uses only our own rules** (aim under cursor, chord 2–60 m, end not behind the start,
  no curving past vertical). Each refusal is logged as `[Surf] Placement: <reason>`.
- **The drawn end stops at 60 m** (2026-11-28) instead of the whole preview turning invalid when
  the aim runs further.

## Alignment and straight lines (user, 2026-11-28)

Lining ramps up with buildings was hard: a fresh ramp started exactly where you clicked, heading
the way you looked.

- **Starting on the flat top of a building** (a foundation, or any building's top; not ramps or
  boosters) snaps the start point to FG's own 1 m building grid (`FHologramHelpers::SnapToFloor`,
  the grid machines use) and the start heading to the building's nearest axis (of its four). The
  wheel then turns it in 15° steps from that axis. **Hold Ctrl** at the start to place freely (FG's
  convention for "no snapping"). **Wall starts on a building** snap the same way, to its 1 m grid in
  the wall's plane (across and up; `SnapToFaceGrid`), and run along the wall as before. The hologram
  accepts hits on any building (FG's default rejects some, e.g. walls, which hid the preview).
- **Hold Ctrl while drawing the end:** the end rides the line straight out of the centre of the
  start face (a fresh ramp's start heading, or the tangent at the end being extended, pitch
  included), at the point of that line nearest the aim. The segment is dead straight (no end yaw;
  the wheel has no effect while Ctrl is held). As the line fixes the height, **a Ctrl+click at the
  end-position step builds at once**. A fresh ramp may run either way along its line (pulling back
  flips it); an extension only runs forward. Release Ctrl to draw freely again.
- Pure helpers, unit-tested: `LineAimParam` (point of a line nearest the aim ray) and `NearestAxis`.
