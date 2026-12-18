# Rules for agents

- Run `bash Tools/ci/check.sh` before finishing a change. Engine builds, when an engine is available, use `Tools/ci/build_and_test.sh`.
- Supported engines are 5.8 and 5.9. Do not add `EngineVersion` to the uplugin. Version-specific code uses `UE_VERSION_NEWER_THAN_OR_EQUAL` from `Misc/EngineVersionComparison.h`.
- Do not move character movement onto the experimental Mover plugin. Epic's 5.9 Mover page says Mover is experimental and that Character Movement stays supported with notice. This plugin uses `UCharacterMovementComponent::SetGravityDirection`.
- World positions, radii, and habitat math stay `double` (`FVector` is double under large world coordinates). `float` is only for engine APIs that are float: `DeltaTime`, `GetGravityZ`, Chaos sprung mass.
- `FRotatingHabitatVehicleSimulation` runs on the physics thread. It must not call methods on `ARotatingHabitat` or other UObjects. The game thread copies an `FRotatingHabitatFrame` through `SetEnvironment`.
- `CreateSceneProxy` returns `new FRotatingHabitatShapeSceneProxy`. That is the engine's owning pattern. Do not replace it with `NewObject`.
- `URotatingHabitatPhysicsComponent` applies force once per frame on the game thread. That lag is documented in `README.md`. Do not move it in a drive-by edit.
- File-scope `using` and `using namespace` are forbidden. Inside a function is fine.
- Automation tests stay wrapped in `WITH_DEV_AUTOMATION_TESTS`.
- No game content: `CanContainContent` stays false. Modules stay Runtime.
