# Surf Ramps

A Satisfactory mod that adds buildable surf ramps and boosters, made for
[Half-Life Movement](https://github.com/imphalflife-sbox/HalfLifeMovement): Source-style surfing,
for getting around your factory fast.

## Features

- **Surf ramps** in two shapes (two-sided prism, one-sided half prism) and three sizes (2 / 4 / 8 m), in the Foundations tab.
  Drawn like pipes, straight into the air: click a point, set its height, click the end, set its
  height. Chain and extend them from their ends, mount them on walls, curve them up into loops one
  quarter at a time.
- **Foundation looks:** FICSIT by default, paintable with swatches, and switchable between the
  foundation material sets (Concrete, Polished Concrete, Asphalt, Grip Metal) with the paint gun.
- **Surf Boosters Mk.1–4:** laid over a ramp, they push you along it while you surf it, more with
  each tier. They cost the matching Conveyor Belt's ingredients per metre and unlock with it.
  Scroll while placing to reverse the direction.

## Screenshots

![Surf ramps chained into the air, painted](docs/screenshots/ramps-in-the-air.jpg)

![Surf Ramps and Surf Boosters in the Foundations tab](docs/screenshots/build-menu.jpg)

![Two-sided and one-sided ramps](docs/screenshots/two-sided-and-one-sided.jpg)

![Small, medium and large ramps](docs/screenshots/sizes.jpg)

## Requirements

- Satisfactory Mod Loader 3.12+
- Half-Life Movement 1.1.0+

## Console

- `Surf.BoostScale <x>` multiplies every booster's push (tuning).
- `Surf.SpawnTestRamp` / `Surf.ClearTestRamps` spawn debug ramps.

## Building

Standard SML mod: put this folder in `SatisfactoryModLoader/Mods/` and build with Alpakit. Unit tests
run in the editor (`Automation RunTests SurfRamps.`). `Tools/` has the scripts that render the
build-menu icons in Blender and create the chevron material.

## License

MIT
