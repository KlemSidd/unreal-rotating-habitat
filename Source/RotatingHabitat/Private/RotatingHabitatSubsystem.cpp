// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#include "RotatingHabitatSubsystem.h"

#include "Engine/World.h"
#include "RotatingHabitat.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RotatingHabitatSubsystem)

void URotatingHabitatSubsystem::RegisterHabitat(ARotatingHabitat* Habitat)
{
	Habitats.RemoveAll([](const TWeakObjectPtr<ARotatingHabitat>& Entry) { return !Entry.IsValid(); });
	Habitats.AddUnique(Habitat);
}

void URotatingHabitatSubsystem::UnregisterHabitat(ARotatingHabitat* Habitat)
{
	Habitats.Remove(Habitat);
}

ARotatingHabitat* URotatingHabitatSubsystem::FindHabitatAt(const FVector& WorldLocation) const
{
	ARotatingHabitat* Best = nullptr;
	for (const TWeakObjectPtr<ARotatingHabitat>& Entry : Habitats)
	{
		ARotatingHabitat* Habitat = Entry.Get();
		if (!Habitat || !Habitat->ContainsPoint(WorldLocation))
		{
			continue;
		}
		if (!Best || Habitat->Priority > Best->Priority
			|| (Habitat->Priority == Best->Priority && Habitat->FloorRadius < Best->FloorRadius))
		{
			Best = Habitat;
		}
	}
	return Best;
}

TArray<ARotatingHabitat*> URotatingHabitatSubsystem::GetHabitats() const
{
	TArray<ARotatingHabitat*> Out;
	for (const TWeakObjectPtr<ARotatingHabitat>& Entry : Habitats)
	{
		if (ARotatingHabitat* Habitat = Entry.Get())
		{
			Out.Add(Habitat);
		}
	}
	return Out;
}

ARotatingHabitat* URotatingHabitatSubsystem::FindHabitat(const UObject* WorldContext, const FVector& WorldLocation)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const URotatingHabitatSubsystem* Self = World ? World->GetSubsystem<URotatingHabitatSubsystem>() : nullptr;
	return Self ? Self->FindHabitatAt(WorldLocation) : nullptr;
}
