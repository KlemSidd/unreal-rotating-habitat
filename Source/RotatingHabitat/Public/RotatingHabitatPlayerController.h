// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "RotatingHabitatPlayerController.generated.h"

/**
 * Player controller whose look and aim stay level with the local floor.
 *
 * Mouse look is kept relative to a frame that turns with the pawn's gravity,
 * so walking around a habitat rolls the view with the floor and the horizon
 * stays put. Under ordinary gravity it behaves like the stock controller.
 */
UCLASS()
class ROTATINGHABITAT_API ARotatingHabitatPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void UpdateRotation(float DeltaTime) override;
	virtual void OnPossess(APawn* InPawn) override;

	/**
	 * If up turns further than this in one frame (spawn, teleport, a hard zone edge), the view is
	 * re-levelled on the new floor keeping where it looks, instead of carried round with it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotating Habitat", meta = (Units = "Degrees", ClampMin = "1.0", ClampMax = "180.0"))
	float RelevelAngle = 30.0f;

	/** Up for the current view: the pawn's gravity, or world up if it has none. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FVector GetViewUp() const;

	/** The frame look angles are measured in. Its Z is GetViewUp(). */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FQuat GetViewFrame() const { return ViewFrame; }

private:
	FQuat ViewFrame = FQuat::Identity;
	bool bHaveFrame = false;
};
