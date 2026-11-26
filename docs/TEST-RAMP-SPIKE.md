# Test-ramp spike: in-game checklist

This is throwaway test tooling. `Surf.SpawnTestRamp` spawns a code-generated ramp: one welded
trimesh with complex-as-simple collision. Test ramps aren't saved and are gone after a reload.
The geometry code (`SurfRampGeometry`) carries over to the real buildable.

## Deploy
1. Close the game.
2. In Alpakit, tick **SurfRamps** and **HalfLifeMovement**. Keep SML unticked. Run **Alpakit Dev**.
3. Check that the deployed `SurfRamps` Shipping DLL timestamp under `<game>\FactoryGame\Mods\SurfRamps\` changed.
4. Launch the game. In the console, run `HL.Debug 1`.

Run `Surf.SpawnTestRamp` with no arguments to print its usage. Each ramp starts at the point you
aim at and runs away from you. Use `elev=` to float it.

## 1. Does it surf cleanly? (the main question)
- `Surf.SpawnTestRamp prism angle=55 height=600 length=6000`: surf the length of the ramp.
  Watch for snags, stutters or speed loss.
- `Surf.SpawnTestRamp curve angle=55 height=600 turnradius=3000 turn=90`: the curve is made
  of ~1 m flat facets, so this is the **seam test**. Any catching between facets shows here.
  Also try `turnradius=1500`, and `bank=15`.
- `Surf.SpawnTestRamp prism angle=45 height=400 length=8000 pitch=10`: a downhill ramp, for
  building speed.

## 2. The upward-carve fall-damage repro (what you saw on the dunes)
Surf a prism and carve hard up and over the ridge.
- Run it once with `HL.SurfNoFallDamage 0`, to see the raw behavior, and once with `1`.
- In `FactoryGame.log`, look for `[HL.Land]` lines during the carve. Those mean the engine
  "landed" you mid-surf. Their `rawFallVel.Z > 0` means you were moving up when it happened.
  `[HL.Damage]` with `inLanded=1` means that landing caused the damage.
- Then try the same ramp spawned with `nowalk=1`. This marks the whole ramp as never walkable,
  so mid-surf landings on it should be impossible.

## 3. Landing ramp (the transport idea)
- `Surf.SpawnTestRamp landing angle=60 height=2000 radius=800 apron=1500 length=6000`
- Drop onto the steep face from well above it, using a jetpack, a tall structure, or a jump
  pad. Ride it down through the curve and onto the flat apron.
- Again run it with `HL.SurfNoFallDamage 0` and `1`. The interesting line is the `[HL.Land]`
  where the curve becomes walkable (around 35°): note `rawFallVel`, `impactN.Z`, and `dmg`.
- Then try a tighter curve (`radius=200`) and compare the damage.
- *Result (2026-11-26):* the user found prism and curve "pretty much perfect out of the box".
  The landing shape was the wrong idea: a landing ramp is a prism that bends up toward vertical,
  which is what `chain` now tests.

---
**Round 2 (spike extension).** These tests retire the risks listed in the design doc before
the real building is made. Each one has a **Result** line to fill in.

## 4. Joins between separate pieces
`chain` spawns three separate ramp pieces, the way the real buildable will be one piece per
segment: straight for 20 m, then a 90° right turn, then a bend up to vertical.
- `Surf.SpawnTestRamp chain`, then `Surf.SpawnTestRamp chain profile=one`. Surf across both
  joins at speed (from the straight into the turn, and from the turn into the climb).
- If a join snags, repeat with `capjoins=0` (no end caps at the joins) and say whether that fixes it.
- **Result (2026-11-26):** user: "everything otherwise seems good"; no join snags reported.

## 5. "Never walkable" setting
- `Surf.SpawnTestRamp prism` and, next to it, `Surf.SpawnTestRamp prism nowalk=1`.
- With `HL.Debug 1`, carve hard up and over the ridge of each several times. Watch for sticking
  or jitter on the `nowalk=1` ramp, and check the log: `[HL.Land]` lines are expected on the
  plain one at most, and none on `nowalk=1`.
- **Result:** not separately reported yet.

## 6. Vertical drop (the landing-ramp idea)
- `Surf.SpawnTestRamp chain`. Get above the top of the last piece (the part that ends vertical)
  and drop straight down onto it. Ride it down through the bend.
- Do you come out moving horizontally, along the turn, without stopping or sticking? Run with
  `HL.Debug 1` and `HL.SurfNoFallDamage 0`, and collect the `[HL.Land]` and `[HL.Damage]` lines.
- **Result (2026-11-26):** FAILS. Surfing up the bend to vertical decelerates hard; you cannot climb it. Root cause found from the [HL.Surf] log: HalfLifeMovement surf integration clips against a straight-down trace, which on an upward (concave) bend hits the flatter surface below you, overwriting the engine's deflection off the steeper face every frame; the trace loses the face entirely once the climb steepens. Fix belongs in HalfLifeMovement (clip against real contact normals).
- **Re-test after the HalfLifeMovement contact fix (2026-11-26):** climbing the bend now "feels as it should". One-off: the user was briefly grounded on the ramp FACE while descending the vertical part; could not reproduce (with or without nowalk=1). Lead if it returns: some contacts reported N.Z 0.65-0.80, flatter than a 55-deg face can be (max 0.57) -- likely seam/edge contacts between the ~1 m facets of the bend. Grab [HL.Land] lines (impactN) if it recurs.

## 7. One-sided ramps and walls
- `Surf.SpawnTestRamp half`, then `Surf.SpawnTestRamp half mirror=1`: surf the face of each.
- Aim at a wall (a foundation wall works) and run `Surf.SpawnTestRamp wall`, then
  `Surf.SpawnTestRamp wall dir=left`. The ramp's flat back should sit flush on the wall, with the
  face sloping away from it, and it should surf like the others. Try `profile=two` too: a full
  prism half-buried in the wall.
- **Result (2026-11-26):** `wall` aligns correctly. (`half` aimed at a wall goes into it -- expected, it does not align to walls.)

## What to bring back
- Snags or seams, which shape they happened on, and roughly where.
- The `[HL.Land]` and `[HL.Damage]` lines from tests 2, 3, 5 and 6. Run this to pull them out:

  `Select-String -Path "$env:LOCALAPPDATA\FactoryGame\Saved\Logs\FactoryGame.log" -Pattern '\[HL\.(Land|Damage)\]|\[Surf\]'`
