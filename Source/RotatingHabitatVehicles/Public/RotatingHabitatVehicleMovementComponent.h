// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "RotatingHabitatOwnGravity.h"
#include "RotatingHabitatVehicleMovementComponent.generated.h"

class ARotatingHabitat;
class FRotatingHabitatVehicleSimulation;

/**
 * A Chaos wheeled vehicle that drives on the floor of a Rotating Habitat.
 *
 * Use it in place of the stock Chaos Wheeled Vehicle Movement component: every
 * setting is the same. Inside a habitat the chassis falls away from the spin
 * axis, feels Coriolis (heavier driving with the spin, lighter against it),
 * its suspension and tires are loaded for the local gravity, and the arcade
 * controls (target rotation, stabilize) work toward the local up instead of
 * world Z. Outside every habitat it behaves like the stock vehicle, under the
 * level's own gravity.
 *
 * Gravity is applied on the physics thread at every physics step, so it holds
 * with substepping and async physics. The chassis body's engine gravity is
 * turned off while the vehicle exists; this component applies the level's
 * gravity itself when the vehicle is outside a habitat.
 */
UCLASS(ClassGroup = (Physics), meta = (BlueprintSpawnableComponent, DisplayName = "Rotating Habitat Wheeled Vehicle Movement"))
class ROTATINGHABITATVEHICLES_API URotatingHabitatVehicleMovementComponent : public UChaosWheeledVehicleMovementComponent, public IRotatingHabitatOwnGravity
{
	GENERATED_BODY()

public:
	URotatingHabitatVehicleMovementComponent(const FObjectInitializer& ObjectInitializer);

	/** The habitat the vehicle is in, if any. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	ARotatingHabitat* GetHabitat() const { return Habitat.Get(); }

	/** Local up: toward the habitat's axis inside a habitat, opposite the level's gravity outside. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FVector GetUpDirection() const;

	/** Strength of gravity where the vehicle is, negative as Unreal expects (-980 is Earth). */
	virtual float GetGravityZ() const override;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnCreatePhysicsState() override;
	virtual void OnDestroyPhysicsState() override;
	virtual TUniquePtr<Chaos::FSimpleWheeledVehicle> CreatePhysicsVehicle() override;
	virtual void SetupVehicle(TUniquePtr<Chaos::FSimpleWheeledVehicle>& PVehicle) override;

	/** Mass resting on each wheel when the vehicle sits level, from the wheel positions and Mass. */
	const TArray<float>& GetSprungMasses() const { return SprungMasses; }

protected:
	virtual void ProcessSleeping(const FControlInputs& ControlInputs) override;

private:
	TWeakObjectPtr<ARotatingHabitat> Habitat;

	/** Mass resting on each wheel, so preload can follow whatever gravity the vehicle is in. */
	TArray<float> SprungMasses;

	bool bMeasuringSprungMass = false;
	bool bTookGravity = false;
	bool bHadGravity = true;

	/** Find the habitat at the chassis and hand its numbers to the physics thread. */
	void UpdateHabitat();
	FVector GetChassisLocation() const;

	/** The simulation running on the physics thread (the base class owns it), or null before the vehicle exists. */
	FRotatingHabitatVehicleSimulation* GetSimulation() const;
};
