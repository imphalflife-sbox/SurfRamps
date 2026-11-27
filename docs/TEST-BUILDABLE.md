# Surf Ramp buildable: in-game checklist

**Deploy:**
1. Close the game.
2. In Alpakit, tick **SurfRamps** and **HalfLifeMovement**, keep **SML unticked**, and run **Alpakit Dev**. HalfLifeMovement needs its surf contact fix (commit `be70828`) for upward bends.
3. Check that both DLL timestamps under `<game>\FactoryGame\Mods\` changed.
4. Launch the game, and run `HL.Debug 1` if you want the logs.

Fill in a **Result** line for each section. If something is wrong, the most useful extra is
`FactoryGame.log` lines that start with `[Surf]`, or the `LogSurfRamps` lines.

## 1. Build menu
- Under **Organization** there are two sections, **Surf Ramps (Two-Sided)** and
  **Surf Ramps (One-Sided)**, each with **Small Ramp**, **Medium Ramp** and **Large Ramp**. They're unlocked from the start (no milestone) and cost Concrete.
- The icon is a placeholder (the catwalk-ramp icon).
- **Result:**

## 2. Placing
Every point is placed like a normal building: **click a surface** for its position, then **move the
cursor up/down** for its height and click again.
1. Pick a Two-Sided Medium ramp. Click the ground (start position), raise/lower it, click (start height).
2. Click a surface where the end goes (it can be lower: top of a hill, then the bottom), raise/lower
   the end, click: the segment is built.
3. Keep going: each next segment continues from the last end and curves on from it, again click a
   surface, set the height, click.
4. Try a too-short (under 2 m) or too-long (over 60 m) segment, or an end behind the start: the
   hologram turns red and clicking builds nothing.
5. While choosing an end position, aim at the sky: the preview stays, but you can't click until you
   aim at a surface. During the height steps, aiming at the sky is fine.
- **Controls:** the **wheel** turns the ramp like rotating a building: before drawing it turns the
  start direction (the marker shows it; on a wall it flips which way the ramp runs along the wall),
  and while drawing it turns the direction the ramp heads at its end (the curve follows). **Ctrl+wheel**
  before drawing flips which side a one-sided ramp's face is on. **Right-click** steps back one step
  (and stops a chain).
- **Also check:** the preview no longer drifts or rotates away from the cursor, and aiming past max
  range then into a wall no longer crashes.
- **Result:**

## 3. Going vertical
- From the side, draw a segment whose end is about as far up as it is ahead: it should bend
  smoothly to vertical. Keep chaining up and over.
- Surf it: climb the bend, and drop straight down onto the vertical part. You should come out
  horizontal, with no snags at the joins.
- **Result:**

## 4. Walls and one-sided ramps
- Pick a One-Sided ramp and click on a wall, such as a foundation wall. The first segment runs along
  the wall, its flat back flush against it, with the face sloping away.
- Before you click a ground start, does **Ctrl+wheel** flip which side the face is on?
- Surf the wall ramp.
- **Result:**

## 5. Extending existing ramps
- Aim within about 3 m of the **end** of an existing ramp and click: it should continue from that
  end.
- Do the same at its **start**. It should extend backwards, and a one-sided face must stay on the
  same side.
- **Result:**

## 6. Surfing and standing
- Straight, curved, banked and vertical ramps should feel like the console test ramps.
- You can't stand on a ramp anywhere: faces, ridge, or joins.
- **Result:**

## 7. Cost, dismantle, save
- Longer and bigger segments cost more Concrete. The rough rule is 1 per 4 m, times 1, 2 or 4 for
  Small, Medium or Large.
- Dismantle refunds the Concrete.
- Save, then reload: every ramp should be identical.
- Dismantle a middle segment, then rebuild it from the open end it leaves.
- **Result:**

## 8. Multiplayer (optional)
- A second player who joins sees the ramps and can build them. Only the host surfs, which is
  expected because of HalfLifeMovement.
- **Result:**
