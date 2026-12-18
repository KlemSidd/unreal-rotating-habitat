// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RotatingHabitatCharacter.generated.h"

/** A Character that uses URotatingHabitatMovementComponent. Base class for NPCs and test pawns; a project's own character can instead swap its movement component the same way. */
UCLASS(Blueprintable)
class ROTATINGHABITAT_API ARotatingHabitatCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ARotatingHabitatCharacter(const FObjectInitializer& ObjectInitializer);
};
