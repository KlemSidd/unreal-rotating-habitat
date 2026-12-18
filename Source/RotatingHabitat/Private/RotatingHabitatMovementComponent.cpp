// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#include "RotatingHabitatMovementComponent.h"

#include "RotatingHabitatSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PhysicsVolume.h"
#include "RotatingHabitat.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RotatingHabitatMovementComponent)

URotatingHabitatMovementComponent::URotatingHabitatMovementComponent()
{
}

FVector URotatingHabitatMovementComponent::TargetGravity() const
{
	if (const ARotatingHabitat* Current = Habitat.Get())
	{
		FVector G = Current->GravityAt(UpdatedComponent->GetComponentLocation());
		if (IsMovingOnGround())
		{
			// Moving with the spin makes you heavier, against it lighter: the part of Coriolis along gravity.
			const FVector Down = G.GetSafeNormal();
			G += Down * FVector::DotProduct(Current->CoriolisFor(Velocity), Down);
		}
		return G * GravityScale;
	}
	// The level's own gravity: the physics volume's Z, scaled like the stock component.
	return FVector(0.0, 0.0, Super::GetGravityZ());
}

FVector URotatingHabitatMovementComponent::GetUpDirection() const
{
	if (bHaveGravity || !UpdatedComponent)
	{
		return -GetGravityDirection();
	}
	// Not ticked yet: ask the habitats directly.
	if (const ARotatingHabitat* Here = URotatingHabitatSubsystem::FindHabitat(this, UpdatedComponent->GetComponentLocation()))
	{
		const FVector Up = Here->UpAt(UpdatedComponent->GetComponentLocation());
		if (!Up.IsNearlyZero())
		{
			return Up;
		}
	}
	return -GetGravityDirection();
}

void URotatingHabitatMovementComponent::UpdateGravity(float DeltaTime)
{
	if (!UpdatedComponent)
	{
		return;
	}
	ARotatingHabitat* Now = URotatingHabitatSubsystem::FindHabitat(this, UpdatedComponent->GetComponentLocation());
	if (Now != Habitat.Get())
	{
		// Crossing into, out of, or between habitats: blend from what we felt last.
		BlendFrom = bHaveGravity ? LastGravity : FVector::ZeroVector;
		BlendAlpha = (bHaveGravity && ZoneBlendTime > 0.0f) ? 0.0f : 1.0f;
		Habitat = Now;
	}
	BlendAlpha = ZoneBlendTime > 0.0f ? FMath::Min(1.0f, BlendAlpha + DeltaTime / ZoneBlendTime) : 1.0f;

	const FVector Target = TargetGravity();
	const FVector G = BlendAlpha < 1.0f ? FMath::Lerp(BlendFrom, Target, BlendAlpha) : Target;
	LastGravity = G;
	bHaveGravity = true;

	// No gravity (zero-g level, or on the axis): keep the last direction, it only orients the capsule.
	if (G.SizeSquared() > 1e-6)
	{
		SetGravityDirection(G.GetSafeNormal());
	}
}

void URotatingHabitatMovementComponent::AlignToGravity()
{
	if (!bKeepUpright || !UpdatedComponent)
	{
		return;
	}
	const FQuat Current = UpdatedComponent->GetComponentQuat();
	const FVector Up = Current.GetUpVector();
	const FVector Want = -GetGravityDirection();
	if (FVector::DotProduct(Up, Want) > 1.0 - 1e-9)
	{
		return;
	}
	// Smallest turn that stands the capsule up: heading is carried along, never reset.
	const FQuat Turn = FQuat::FindBetweenNormals(Up, Want);
	MoveUpdatedComponent(FVector::ZeroVector, (Turn * Current).GetNormalized(), /*bSweep*/ false);
}

void URotatingHabitatMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	UpdateGravity(DeltaTime);
	AlignToGravity();
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

float URotatingHabitatMovementComponent::GetGravityZ() const
{
	if (!bHaveGravity)
	{
		return Super::GetGravityZ();
	}
	// The engine reads gravity as a signed strength along GetGravityDirection(); negative pulls down.
	return -static_cast<float>(LastGravity.Size());
}

FVector URotatingHabitatMovementComponent::NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const
{
	const ARotatingHabitat* Current = Habitat.Get();
	if (!Current || !Current->bCoriolis || DeltaTime <= 0.f)
	{
		return Super::NewFallVelocity(InitialVelocity, Gravity, DeltaTime);
	}
	// Coriolis at the midpoint velocity keeps the turn honest over a long frame.
	const FVector Mid = InitialVelocity + 0.5f * DeltaTime * (Gravity + Current->CoriolisFor(InitialVelocity));
	return Super::NewFallVelocity(InitialVelocity, Gravity + Current->CoriolisFor(Mid), DeltaTime);
}
