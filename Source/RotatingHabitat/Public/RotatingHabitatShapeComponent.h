// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Components/PrimitiveComponent.h"
#include "RotatingHabitatShapeComponent.generated.h"

/** Editor-only wireframe of a habitat: floor cylinder, reach below the floor, core. Never collides, hidden in game. */
UCLASS(ClassGroup = Utility, meta = (BlueprintSpawnableComponent))
class ROTATINGHABITAT_API URotatingHabitatShapeComponent : public UPrimitiveComponent
{
	GENERATED_BODY()

public:
	URotatingHabitatShapeComponent(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	double FloorRadius = 100000.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	double OuterRadius = 110000.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	double CoreRadius = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	double Length = 500000.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	FLinearColor FloorColor = FLinearColor(0.2f, 0.8f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	FLinearColor ReachColor = FLinearColor(0.1f, 0.3f, 0.5f);

	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

#if WITH_EDITOR
	virtual bool ComponentIsTouchingSelectionBox(const FBox& InSelBBox, const bool bConsiderOnlyBSP, const bool bMustEncompassEntireComponent) const override { return false; }
	virtual bool ComponentIsTouchingSelectionFrustum(const FConvexVolume& InFrustum, const bool bConsiderOnlyBSP, const bool bMustEncompassEntireComponent) const override { return false; }
#endif
};
