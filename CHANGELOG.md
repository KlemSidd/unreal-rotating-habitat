# Changelog

All notable changes are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow [Semantic Versioning](https://semver.org/).

## [Unreleased]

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
