# Changelog

All notable changes are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added
- `RotatingHabitatVehicles` module with `URotatingHabitatVehicleMovementComponent`, a drop-in Chaos wheeled vehicle movement component for habitat floors. It applies habitat gravity and Coriolis on the physics thread every step, preloads the suspension for the local gravity, and aligns the target-rotation and stabilize controls and the sleep slope check to the local up. The plugin now depends on the Chaos Vehicles plugin.
- `FRotatingHabitatFrame` and `ARotatingHabitat::GetFrame()`: a habitat's numbers as plain values, safe to read on the physics thread.
- `IRotatingHabitatOwnGravity`: components that apply habitat gravity themselves implement it; habitats then do not adopt their actor.
- Automation tests for vehicles: resting load, rolling with and against the spin against the exact answer, and level gravity outside a habitat.

## [0.1.0] - 2026-12-18

### Added
- `ARotatingHabitat` actor: floor radius, length, depth below the floor, non-rotating core, spin set by floor gravity or rpm, spin direction, Coriolis switch, priority for nested habitats, and an editor wireframe.
- Spin gravity (omega^2 r, away from the axis) and Coriolis (-2 omega x v) in the habitat's rotating frame.
- `URotatingHabitatMovementComponent`: character movement with gravity away from the axis, upright capsule, Coriolis while airborne, and weight change when moving with or against the spin. Stock behaviour outside every habitat.
- `ARotatingHabitatPlayerController`: look and aim measured from the local floor.
- `URotatingHabitatPhysicsComponent`: habitat gravity and Coriolis for simulating bodies. Habitats add it automatically.
- `ARotatingHabitatCharacter`: a Character that uses the movement component.
- Unrolled-floor mapping: `UnrolledToWorld`, `WorldToUnrolled` and `UnrolledTransformToWorld`.
- Automation tests that check jumps and drops against exact rotating-frame answers.
