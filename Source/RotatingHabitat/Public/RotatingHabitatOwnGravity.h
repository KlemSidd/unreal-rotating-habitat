// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "RotatingHabitatOwnGravity.generated.h"

class AActor;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class URotatingHabitatOwnGravity : public UInterface
{
	GENERATED_BODY()
};

/**
 * For components that apply habitat gravity to their actor themselves, such as
 * URotatingHabitatVehicleMovementComponent. Habitats do not adopt an actor that
 * has one, and URotatingHabitatPhysicsComponent leaves such an actor alone, so
 * gravity is never applied twice.
 */
class ROTATINGHABITAT_API IRotatingHabitatOwnGravity
{
	GENERATED_BODY()

public:
	/** True if any component on the actor implements this interface. */
	static bool AppliesOwnGravity(const AActor* Actor);
};
