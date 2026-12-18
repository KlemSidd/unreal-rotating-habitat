// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "HAL/CriticalSection.h"
#include "RotatingHabitatFrame.h"

/**
 * The physics-thread half of URotatingHabitatVehicleMovementComponent.
 *
 * Every physics step it adds habitat gravity and Coriolis to the chassis (or
 * the level's gravity outside a habitat), sets each wheel's suspension preload
 * for that gravity, and runs the arcade controls about the local up. The game
 * thread hands it the current habitat with SetEnvironment.
 */
class FRotatingHabitatVehicleSimulation : public UChaosWheeledVehicleSimulation
{
public:
	/** Game thread: the habitat now (bValid false for none) and the level's gravity for outside it. */
	void SetEnvironment(const FRotatingHabitatFrame& Frame, double LevelGravityZ);

	/**
	 * Game thread, while the vehicle is being set up: give each spring a config of its own,
	 * preloaded for the gravity now. The engine points every wheel of one class at that class's
	 * shared defaults, so writing preload there would change every vehicle using the class.
	 */
	void OwnSuspensionConfigs(Chaos::FSimpleWheeledVehicle& Vehicle, const TArray<float>& Masses, float GravityStrength);

	virtual void TickVehicle(UWorld* WorldIn, float DeltaTime, const FChaosVehicleAsyncInput& InputData, FChaosVehicleAsyncOutput& OutputData, Chaos::FRigidBodyHandle_Internal* Handle) override;
	virtual void ApplyTorqueControl(float DeltaTime, const FChaosVehicleAsyncInput& InputData) override;

private:
	FCriticalSection EnvironmentLock;
	FRotatingHabitatFrame SharedFrame;
	double SharedLevelGravityZ = 0.0;

	// Physics thread copies, taken at the start of each step.
	FRotatingHabitatFrame Frame;
	double LevelGravityZ = 0.0;
	bool bInHabitat = false;
	FVector Up = FVector::UpVector;

	TArray<float> SprungMasses;
	TArray<TUniquePtr<Chaos::FSimpleSuspensionConfig>> SuspensionConfigs;

	/** Set each spring's preload; re-copy any config the engine pointed back at shared defaults. */
	void PreloadSprings(double GravityStrength);

	void ApplyHabitatTorqueControl(float DeltaTime, const FControlInputs& Inputs);
	void ApplyHabitatStabilize(float DeltaTime);
};
