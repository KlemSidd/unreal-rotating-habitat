// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RotatingHabitatPhysicsComponent.generated.h"

class ARotatingHabitat;
class UPrimitiveComponent;

/**
 * Gives an actor's physics-simulating parts habitat gravity and Coriolis while
 * they are inside a Rotating Habitat, and hands them back to the level's own
 * gravity when they leave. Habitats add this automatically to bodies they find
 * (see bAutoAdoptPhysicsBodies); add it yourself to be sure from the first frame.
 */
UCLASS(ClassGroup = Physics, meta = (BlueprintSpawnableComponent))
class ROTATINGHABITAT_API URotatingHabitatPhysicsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URotatingHabitatPhysicsComponent();

	/**
	 * Let bodies that come to rest under habitat gravity sleep. A sleeping body is woken by any touch and
	 * then falls again. Bodies are always woken when they enter a habitat, so one asleep in zero-g still drops.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotating Habitat")
	bool bSkipSleepingBodies = true;

	/** The habitat each simulated part is in now, if any. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	ARotatingHabitat* GetHabitat() const { return LastHabitat.Get(); }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	struct FTaken
	{
		bool bHadGravity = true;
		double Since = 0.0;
	};

	/** Parts whose engine gravity we turned off, whether it was on before, and since when. */
	TMap<TWeakObjectPtr<UPrimitiveComponent>, FTaken> Taken;
	TWeakObjectPtr<ARotatingHabitat> LastHabitat;

	void Release(UPrimitiveComponent* Prim);
};
