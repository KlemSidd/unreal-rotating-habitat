// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#include "RotatingHabitatOwnGravity.h"

#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RotatingHabitatOwnGravity)

bool IRotatingHabitatOwnGravity::AppliesOwnGravity(const AActor* Actor)
{
	if (!Actor)
	{
		return false;
	}
	for (const UActorComponent* Component : Actor->GetComponents())
	{
		if (Component && Component->Implements<URotatingHabitatOwnGravity>())
		{
			return true;
		}
	}
	return false;
}
