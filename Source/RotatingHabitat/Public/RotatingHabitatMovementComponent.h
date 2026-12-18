// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RotatingHabitatMovementComponent.generated.h"

class ARotatingHabitat;

/**
 * Character movement that follows habitat gravity.
 *
 * Inside a Rotating Habitat, down points away from the axis, gravity is
 * omega^2 * r (weaker the higher you are), the capsule stays upright to the
 * local floor, and jumps and falls drift with Coriolis. Outside every habitat
 * it is the stock component with the level's gravity.
 */
UCLASS(ClassGroup = Movement, meta = (BlueprintSpawnableComponent))
class ROTATINGHABITAT_API URotatingHabitatMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	URotatingHabitatMovementComponent();

	/** Seconds to swing gravity round when crossing into or out of a habitat, so the view does not snap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotating Habitat", meta = (ClampMin = "0.0", Units = "Seconds"))
	float ZoneBlendTime = 0.35f;

	/** Keep the capsule standing along the local up. Turn off only if something else orients the pawn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotating Habitat")
	bool bKeepUpright = true;

	/** The habitat this character is in, or null. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	ARotatingHabitat* GetHabitat() const { return Habitat.Get(); }

	/** Local up for this character now. Valid before the first movement tick, so views and spawns can level against it. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FVector GetUpDirection() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual float GetGravityZ() const override;
	virtual FVector NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const override;

private:
	TWeakObjectPtr<ARotatingHabitat> Habitat;

	/** Gravity (direction times strength, cm/s^2) when the last zone change started, and how far the blend has got. */
	FVector BlendFrom = FVector::ZeroVector;
	float BlendAlpha = 1.0f;
	bool bHaveGravity = false;
	FVector LastGravity = FVector::ZeroVector;

	/** Gravity this character should feel now, before blending: direction times strength, cm/s^2. */
	FVector TargetGravity() const;
	void UpdateGravity(float DeltaTime);
	void AlignToGravity();
};
