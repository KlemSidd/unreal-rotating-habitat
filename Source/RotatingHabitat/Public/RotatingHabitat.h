// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RotatingHabitatFrame.h"
#include "RotatingHabitat.generated.h"

class URotatingHabitatShapeComponent;

/** Which spin number you set; the other one is worked out from the floor radius. */
UENUM(BlueprintType)
enum class ERotatingHabitatSpinInput : uint8
{
	/** Set the gravity felt on the floor. The spin rate follows from the radius. */
	FloorGravity,
	/** Set the spin rate. The floor gravity follows from the radius. */
	SpinRate,
};

/**
 * A spinning cylindrical habitat whose floor is the inside of the cylinder wall.
 *
 * Place one in any level, or attach one to a moving actor such as a ship.
 * Inside it, characters that use URotatingHabitatMovementComponent and
 * physics bodies fall away from the axis, gravity weakens toward the axis,
 * and moving things feel Coriolis. Outside it, the level's own gravity applies.
 *
 * The habitat does not turn. Everything is computed in its rotating frame,
 * the frame people standing on the floor see, so level geometry stays still.
 *
 * The spin axis is the actor's X axis. The actor sits on the axis, halfway
 * along. Actor scale is ignored: set the size with the properties here.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Rotating Habitat"))
class ROTATINGHABITAT_API ARotatingHabitat : public AActor
{
	GENERATED_BODY()

public:
	ARotatingHabitat();

	/** Distance from the axis to the floor surface. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotating Habitat", meta = (Units = "Centimeters", ClampMin = "100.0"))
	double FloorRadius = 100000.0;

	/** Length along the axis, end cap to end cap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotating Habitat", meta = (Units = "Centimeters", ClampMin = "100.0"))
	double Length = 400000.0;

	/** How far outside the floor surface the habitat's gravity still reaches, for anything built into or under the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotating Habitat", meta = (Units = "Centimeters", ClampMin = "0.0"))
	double BelowFloorDepth = 2000.0;

	/** A non-rotating core around the axis. Inside it the habitat's gravity does not apply. 0 for none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotating Habitat", meta = (Units = "Centimeters", ClampMin = "0.0"))
	double CoreRadius = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotating Habitat|Spin")
	ERotatingHabitatSpinInput SpinInput = ERotatingHabitatSpinInput::FloorGravity;

	/** Gravity on the floor, in g (1 = 9.80665 m/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotating Habitat|Spin", meta = (EditCondition = "SpinInput == ERotatingHabitatSpinInput::FloorGravity", ClampMin = "0.0", UIMax = "2.0"))
	double FloorGravityG = 1.0;

	/** Turns per minute. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotating Habitat|Spin", meta = (EditCondition = "SpinInput == ERotatingHabitatSpinInput::SpinRate", ClampMin = "0.0", UIMax = "10.0"))
	double SpinRPM = 1.0;

	/** Spin the other way about the axis. Only Coriolis notices: it flips which way moving things drift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotating Habitat|Spin")
	bool bReverseSpin = false;

	/** Apply Coriolis: sideways drift on anything rising or falling, and extra or less weight moving with or against the spin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotating Habitat|Spin")
	bool bCoriolis = true;

	/** Where habitats overlap (one nested in another), the higher priority wins; on a tie, the smaller habitat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotating Habitat")
	int32 Priority = 0;

	/**
	 * Find physics-simulating actors inside the habitat and give them a
	 * URotatingHabitatPhysicsComponent, so props fall correctly without setup.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotating Habitat|Physics")
	bool bAutoAdoptPhysicsBodies = true;

	/** How often to look for new physics bodies inside the habitat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotating Habitat|Physics", meta = (Units = "Seconds", ClampMin = "0.05", EditCondition = "bAutoAdoptPhysicsBodies"))
	float AdoptInterval = 0.25f;

	// Worked out from the settings above. Read only.

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rotating Habitat|Derived")
	double DerivedFloorGravityG = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rotating Habitat|Derived")
	double DerivedSpinRPM = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rotating Habitat|Derived", meta = (Units = "Seconds"))
	double DerivedTurnPeriod = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rotating Habitat|Derived", meta = (Units = "Centimeters"))
	double DerivedCircumference = 0.0;

	/** Floor speed seen from outside the habitat. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rotating Habitat|Derived", meta = (Units = "CentimetersPerSecond"))
	double DerivedRimSpeed = 0.0;

	// Queries. Locations and vectors are world space, centimeters and seconds.

	/** Spin rate in radians per second. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	double GetAngularSpeed() const { return Omega; }

	/** The axis times the angular speed, signed by the spin direction. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FVector GetSpinVector() const;

	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FVector GetAxisDirection() const;

	/** True if the habitat's gravity applies at this point. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	bool ContainsPoint(const FVector& WorldLocation) const;

	/** Distance from the axis. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	double RadiusAt(const FVector& WorldLocation) const;

	/** Unit vector toward the axis: local up. Zero on the axis itself. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FVector UpAt(const FVector& WorldLocation) const;

	/** Spin gravity (centrifugal acceleration) at a point, cm/s^2, pointing away from the axis. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FVector GravityAt(const FVector& WorldLocation) const;

	/** Coriolis acceleration, cm/s^2, for something moving at WorldVelocity. Zero if Coriolis is off. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FVector CoriolisFor(const FVector& WorldVelocity) const;

	/** Gravity plus Coriolis: everything the habitat does to a free body. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FVector AccelerationAt(const FVector& WorldLocation, const FVector& WorldVelocity) const;

	/**
	 * Unrolled-floor coordinates to the world. Picture the floor cut along its
	 * length and laid flat with Z up: X runs along the axis from the middle,
	 * Y runs around the floor (arc length from the actor's -Z side), and Z is
	 * height above the floor. Content laid out flat maps onto the curved floor.
	 */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FVector UnrolledToWorld(const FVector& UnrolledLocation) const;

	/** Inverse of UnrolledToWorld. Y comes back in (-pi R, pi R]. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FVector WorldToUnrolled(const FVector& WorldLocation) const;

	/** Place something laid out on the unrolled floor (location, rotation, scale) onto the curved floor. Unrolled Z up becomes local up. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FTransform UnrolledTransformToWorld(const FTransform& UnrolledTransform) const;

	/** Everything gravity needs from this habitat now, as plain numbers that are safe to read on the physics thread. */
	FRotatingHabitatFrame GetFrame() const;

	/** The habitat's frame without scale: on the axis, X along the axis. */
	UFUNCTION(BlueprintPure, Category = "Rotating Habitat")
	FTransform GetHabitatTransform() const;

	/** Recompute the derived numbers. Runs on every edit; call it after changing settings at runtime. */
	UFUNCTION(BlueprintCallable, Category = "Rotating Habitat")
	void RefreshHabitat();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostLoad() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Rotating Habitat")
	TObjectPtr<URotatingHabitatShapeComponent> Shape;

	double Omega = 0.0;
	FTimerHandle AdoptTimer;

	void AdoptPhysicsBodies();
};
