// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#pragma once

#include "CoreMinimal.h"

/**
 * A copy of one habitat's shape and spin at one moment, as plain numbers.
 *
 * ARotatingHabitat answers the same questions, but it is an actor and lives on
 * the game thread. Code that runs on the physics thread, such as a vehicle's
 * simulation, takes one of these from ARotatingHabitat::GetFrame() instead.
 * World space, centimeters and seconds.
 */
struct ROTATINGHABITAT_API FRotatingHabitatFrame
{
	/** False for "no habitat": the level's own gravity applies. */
	bool bValid = false;

	/** A point on the spin axis, halfway along. */
	FVector Origin = FVector::ZeroVector;

	/** Unit vector along the spin axis. */
	FVector Axis = FVector::ForwardVector;

	/** Axis times signed angular speed, radians per second. */
	FVector Spin = FVector::ZeroVector;

	/** How fast the habitat itself is moving, for a habitat carried by a ship. */
	FVector Velocity = FVector::ZeroVector;

	double FloorRadius = 0.0;
	double OuterRadius = 0.0;
	double CoreRadius = 0.0;
	double HalfLength = 0.0;
	bool bCoriolis = true;

	/** Offset from the axis, square to it. */
	FVector RadialOffset(const FVector& WorldLocation) const
	{
		const FVector Offset = WorldLocation - Origin;
		return Offset - Axis * FVector::DotProduct(Offset, Axis);
	}

	bool Contains(const FVector& WorldLocation) const
	{
		if (!bValid)
		{
			return false;
		}
		const FVector Offset = WorldLocation - Origin;
		if (FMath::Abs(FVector::DotProduct(Offset, Axis)) > HalfLength)
		{
			return false;
		}
		const double RadiusSq = (Offset - Axis * FVector::DotProduct(Offset, Axis)).SizeSquared();
		return RadiusSq <= OuterRadius * OuterRadius && RadiusSq >= CoreRadius * CoreRadius;
	}

	/** Toward the axis. Zero on the axis itself. */
	FVector UpAt(const FVector& WorldLocation) const
	{
		return -RadialOffset(WorldLocation).GetSafeNormal();
	}

	/** Centrifugal acceleration: angular speed squared times the offset from the axis. */
	FVector GravityAt(const FVector& WorldLocation) const
	{
		return RadialOffset(WorldLocation) * Spin.SizeSquared();
	}

	/** -2 spin x velocity, with velocity taken relative to the habitat. */
	FVector CoriolisFor(const FVector& WorldVelocity) const
	{
		return bCoriolis ? -2.0 * FVector::CrossProduct(Spin, WorldVelocity - Velocity) : FVector::ZeroVector;
	}

	FVector AccelerationAt(const FVector& WorldLocation, const FVector& WorldVelocity) const
	{
		return GravityAt(WorldLocation) + CoriolisFor(WorldVelocity);
	}
};
