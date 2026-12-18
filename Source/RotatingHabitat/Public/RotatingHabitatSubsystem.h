// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RotatingHabitatSubsystem.generated.h"

class ARotatingHabitat;

/** Knows every habitat in a world and answers "which habitat is this point in?". */
UCLASS()
class ROTATINGHABITAT_API URotatingHabitatSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void RegisterHabitat(ARotatingHabitat* Habitat);
	void UnregisterHabitat(ARotatingHabitat* Habitat);

	/** The habitat whose gravity applies here, or null. Highest Priority wins, then the smallest habitat. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	ARotatingHabitat* FindHabitatAt(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	TArray<ARotatingHabitat*> GetHabitats() const;

	/** Convenience for code that has only a world context. */
	static ARotatingHabitat* FindHabitat(const UObject* WorldContext, const FVector& WorldLocation);

private:
	UPROPERTY()
	TArray<TWeakObjectPtr<ARotatingHabitat>> Habitats;
};
