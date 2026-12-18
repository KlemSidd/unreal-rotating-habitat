// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#include "RotatingHabitatCharacter.h"

#include "RotatingHabitatMovementComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RotatingHabitatCharacter)

ARotatingHabitatCharacter::ARotatingHabitatCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<URotatingHabitatMovementComponent>(ACharacter::CharacterMovementComponentName))
{
}
