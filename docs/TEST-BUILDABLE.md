# Surf Ramp buildable: in-game checklist

**Deploy:**
1. Close the game.
2. In Alpakit, tick **SurfRamps** and **HalfLifeMovement**, keep **SML unticked**, and run **Alpakit Dev**. HalfLifeMovement needs its surf contact fix (commit `be70828`) for upward bends.
3. Check that both DLL timestamps under `<game>\FactoryGame\Mods\` changed.
4. Launch the game, and run `HL.Debug 1` if you want the logs.

Fill in a **Result** line for each section. If something is wrong, the most useful extra is
`FactoryGame.log` lines that start with `[Surf]`, or the `LogSurfRamps` lines.

## 1. Build menu
- Under **Organization → Ramps** there are six "Surf Ramp" entries: Two-Sided and One-Sided, each in
  Small, Medium and Large. They're unlocked from the start (no milestone) and cost Concrete.
- The icon is a placeholder (the catwalk-ramp icon).
- **Result:**

## 2. Placing
1. Pick a Two-Sided Medium ramp and aim at the ground. Click to set the start.
2. Look up or down: the start point rises. Click to set the height.
3. Aim to draw the first segment. It's drawn level from the start, and the **mouse wheel** raises
   or lowers the end. Click to build it.
4. Keep going: the next segment should start from the end you just built and curve smoothly on
   from it. Look at it **from the side** to bend it up or down, and **from above** to turn it.
5. Try a segment that's too short (under 2 m), too long (over 60 m), or bent back behind its start.
   The hologram should turn red, and clicking shouldn't build anything.
6. Right-click while chaining: this should stop the chain and let you start a fresh ramp.
- **Controls:** before drawing, a short grey stub shows where the ramp starts. While drawing,
  the **wheel** nudges the end point and **Ctrl+wheel** banks (rolls) the end. **Right-click**
  steps back: end -> height -> start, which also stops a chain. Say if any of these do
  something else.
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
- Before you click a ground start, does the **wheel** flip which side the face is on?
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
