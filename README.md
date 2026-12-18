# Rotating Habitat for Unreal Engine

[![CI](https://github.com/KlemSidd/unreal-rotating-habitat/actions/workflows/ci.yml/badge.svg)](https://github.com/KlemSidd/unreal-rotating-habitat/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Spin gravity for rotating space habitats: cylinders whose inside wall is the floor.

Place a **Rotating Habitat** actor and set its radius and spin. Inside it:
- Characters, physics bodies and Chaos wheeled vehicles fall away from the spin axis.
- Gravity weakens toward the axis.
- Anything moving feels Coriolis.

Outside it, the level's own gravity applies. That's Earth gravity in an ordinary level, or none in a zero-g level, so a habitat can sit inside a larger level such as a spacecraft.

The habitat does not turn. Everything is computed in its rotating frame, the frame people standing on the floor see, so level geometry, lighting and navigation stay still.

| | |
|---|---|
| Engine | Unreal Engine 5.8 and 5.9 |
| Platforms | Any platform the engine supports. CI builds on Linux. |
| Modules | `RotatingHabitat` and `RotatingHabitatVehicles` (Runtime) |
| Depends on | Chaos Vehicles plugin (enabled automatically) |
| License | MIT |

## Install

Clone or copy this repository into your project's `Plugins` folder. The folder can have any name:

```
cd MyProject/Plugins
git clone https://github.com/KlemSidd/unreal-rotating-habitat.git RotatingHabitat
```

You can also add it as a submodule. Then regenerate project files and build. The plugin is enabled by default once it is in `Plugins/`.

## Quick start

1. **Place a habitat.** Place Actors → search **Rotating Habitat**. The red X arrow is the spin axis; the actor sits on the axis, halfway along.
2. **Set its size.** Set **Floor Radius** and **Length**. Fields take units, so `1.5 km` works. Actor scale is ignored.
3. **Set its spin.** Choose **Spin Input**: either **Floor Gravity G** or **Spin RPM**. The other is derived and shown under *Derived*, with the turn period, circumference and rim speed.
4. **Give your character the habitat movement.** Either derive from `ARotatingHabitatCharacter`, or swap the movement component on your own character:

   ```cpp
   AMyCharacter::AMyCharacter(const FObjectInitializer& ObjectInitializer)
       : Super(ObjectInitializer.SetDefaultSubobjectClass<URotatingHabitatMovementComponent>(ACharacter::CharacterMovementComponentName))
   {
   }
   ```

   If a Blueprint derives from that character, open it and compile it once so it picks up the new component class.
5. **Use the habitat player controller.** Set your game mode's **Player Controller Class** to `ARotatingHabitatPlayerController`, or derive from it.
6. **Vehicles.** In your vehicle Blueprint, replace the **Chaos Wheeled Vehicle Movement** component with **Rotating Habitat Wheeled Vehicle Movement**. Its settings are the same, so copy them across. See [Vehicles](#vehicles).
7. **Play.** Physics bodies inside the habitat are adopted automatically.

Outside every habitat, the movement component and the controller behave exactly like the engine's own. It is safe to use them project-wide.

## What each piece does

| Class | Role |
|---|---|
| `ARotatingHabitat` | The habitat. Answers gravity, Coriolis, containment and coordinate queries; draws an editor wireframe. |
| `URotatingHabitatMovementComponent` | Character movement inside a habitat. Covered below. |
| `ARotatingHabitatPlayerController` | Look and aim are measured from the local floor, so walking around the habitat rolls the view with the floor and the horizon stays level. |
| `URotatingHabitatPhysicsComponent` | Turns off engine gravity on an actor's simulating parts while they are inside a habitat, and applies habitat gravity and Coriolis instead. Habitats add it automatically (`bAutoAdoptPhysicsBodies`); add it yourself to be exact from the first frame. |
| `URotatingHabitatVehicleMovementComponent` | A Chaos wheeled vehicle that drives on the habitat floor. Covered below. |
| `ARotatingHabitatCharacter` | A `Character` that uses the movement component. Use it for NPCs and tests. |
| `URotatingHabitatSubsystem` | Finds the habitat at a point. Where habitats nest, **Priority** wins, then the smaller habitat. |

Inside a habitat, `URotatingHabitatMovementComponent`:
- Points gravity away from the axis.
- Keeps the capsule upright to the local floor.
- Applies Coriolis while airborne.
- Changes the character's weight when moving with or against the spin.

Crossing into or out of a habitat blends gravity over `ZoneBlendTime`.

### Vehicles

`URotatingHabitatVehicleMovementComponent` is a drop-in replacement for the Chaos Wheeled Vehicle Movement component. Inside a habitat:
- The chassis falls away from the axis and feels Coriolis. Driving with the spin presses the vehicle into the floor, and driving against it lightens it.
- Suspension preload and tire load follow the local gravity, so grip is right at any floor gravity.
- The arcade controls (target rotation and stabilize) work toward the local up instead of world Z.
- The vehicle can sleep on the curved floor; the slope check uses the local up.

Gravity is applied on the physics thread at every physics step, so it holds with substepping and async physics. The component turns off engine gravity on the chassis body and applies the level's gravity itself outside a habitat, so it behaves like the stock vehicle there. Habitats do not auto-adopt a vehicle that has this component.

To build your own component that applies habitat gravity, implement `IRotatingHabitatOwnGravity` on it so habitats leave the actor alone. `ARotatingHabitat::GetFrame()` returns an `FRotatingHabitatFrame`, a copy of the habitat's numbers that is safe to read on the physics thread.

### Habitat settings

| Setting | Meaning |
|---|---|
| Floor Radius | Axis to floor surface. |
| Length | End cap to end cap. |
| Below Floor Depth | How far outside the floor surface the gravity still reaches, for anything built into the floor. |
| Core Radius | A non-rotating core around the axis with no habitat gravity. |
| Spin Input / Floor Gravity G / Spin RPM | Set one; the other is derived. |
| Reverse Spin | Spin the other way. Only Coriolis notices. |
| Coriolis | Turn Coriolis on or off. |
| Priority | Which habitat wins where habitats overlap. |
| Auto Adopt Physics Bodies / Adopt Interval | Find simulating bodies inside the habitat, and how often to look. |

## Laying content on the curved floor

Picture the floor cut along its length and laid flat with Z up. In these **unrolled** coordinates:
- X runs along the axis from the middle.
- Y runs around the floor, as arc length from the actor's −Z side.
- Z is height above the floor.

`UnrolledTransformToWorld` takes anything laid out flat and stands it on the curved floor: its location, its rotation, with unrolled Z becoming local up, and its scale. `UnrolledToWorld` and `WorldToUnrolled` convert single points. Distances along the floor are kept: a quarter of the circumference in Y is a quarter turn.

This lets you build a level flat (by hand, from data or with PCG) and wrap it onto any habitat. When you resize the habitat, you place the same layout again.

Large meshes that must follow the curve, such as long buildings or floor tiles, need bending. Bend them when you make them, with the same mapping: angle = Y / R, radius = R − Z.

## Physics model

The habitat's frame turns at ω about its axis. Floor gravity is g = ω²R, so at 1 g a 1 km habitat turns at 0.95 rpm.

- **Spin gravity** is ω² r, pointing away from the axis, where r is the distance from the axis. Climbing makes you lighter: at 100 m above a 1 km floor it is 0.9 g.
- **Coriolis** is −2 ω × v, using velocity relative to the habitat.
  - A body thrown straight up comes down **spinward**, ahead of where it left, the way the floor moves.
  - A body dropped from a height lands **antispinward**.
  - Moving spinward along the floor makes you heavier; moving antispinward makes you lighter.
  - Moving along the axis feels nothing.

The tests check this against exact answers. In the non-rotating frame a free body moves in a straight line, so where it meets the floor again and how far the floor has turned meanwhile have closed forms. On a 1 km habitat at 1 g:

| Test | Plugin | Exact |
|---|---|---|
| Character jumps straight up at 20 m/s | lands 1049.0 cm spinward | 1049.6 cm |
| Box dropped from 30 m | lands 488–494 cm antispinward | 499.6 cm |
| Vehicle rolling at 15 m/s with the spin | tire load 1.326 × weight, 1.0004 of exact | m (ωr + v)² / r |
| Vehicle rolling at 15 m/s against the spin | tire load 0.720 × weight, 1.0008 of exact | m (ωr − v)² / r |

Characters integrate Coriolis inside the movement step and match to within 0.1%. Physics bodies get their force once per frame, so they lag by a percent or two. Vehicles get theirs on the physics thread at every step.

At rest, a vehicle in a habitat in a zero-g level reports the same tire load per unit weight as the stock Chaos vehicle on a flat floor in Earth gravity, within 0.5%. The vehicle tests use boxes, not skeletal meshes, so they switch on the engine's force-based suspension (`p.Vehicle.DisableConstraintSuspension`), because the engine builds its constraint suspension only for a skeletal mesh with a physics asset. Both kinds push along the vehicle's own up.

## Running the tests

```
Tools/ci/build_and_test.sh /path/to/UnrealEngine
```

The script:
1. Runs Epic's `BuildPlugin`: Editor, Development and Shipping builds of the plugin on its own.
2. Builds a throwaway host project.
3. Runs `Automation RunTests RotatingHabitat` headless, then checks the JSON report.

In the editor, the same tests are under Tools > Session Frontend > Automation. Filter on `RotatingHabitat`.

## Limitations

- **Navigation mesh.** Unreal's navmesh is built for a Z-up world, so AI pathing on a curved floor needs another approach. Options are planning paths in unrolled coordinates and mapping them, or lane-based navigation such as ZoneGraph.
- **AI-controlled characters** should rotate with `bOrientRotationToMovement`, which is gravity-aware in the engine, rather than controller yaw.
- **Vehicles** need the habitat vehicle component. A stock Chaos vehicle inside a habitat is adopted like any physics body: it falls the right way, but its suspension preload and arcade controls still assume world gravity.
- **Vehicle aerofoils** (wings and spoilers on Chaos vehicles) read air density from world Z altitude, not height above the floor.
- **Moving habitats.** A habitat carried by a moving actor uses the habitat actor's velocity for Coriolis. The carrier's acceleration is not modelled.
- **Lighting.** A single directional light cannot light the inside of a cylinder evenly. That is outside this plugin.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Changes are listed in [CHANGELOG.md](CHANGELOG.md).

## License

MIT. See [LICENSE](LICENSE).
