// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#include "RotatingHabitatVehicleMovementComponent.h"

#include "Components/PrimitiveComponent.h"
#include "PhysicsEngine/BodyInstance.h"
#include "RotatingHabitat.h"
#include "RotatingHabitatSubsystem.h"
#include "RotatingHabitatVehicleSimulation.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RotatingHabitatVehicleMovementComponent)

URotatingHabitatVehicleMovementComponent::URotatingHabitatVehicleMovementComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

FRotatingHabitatVehicleSimulation* URotatingHabitatVehicleMovementComponent::GetSimulation() const
{
	// Only CreatePhysicsVehicle below makes the simulation, so it is always ours.
	return static_cast<FRotatingHabitatVehicleSimulation*>(VehicleSimulationPT.Get());
}

TUniquePtr<Chaos::FSimpleWheeledVehicle> URotatingHabitatVehicleMovementComponent::CreatePhysicsVehicle()
{
	VehicleSimulationPT = MakeUnique<FRotatingHabitatVehicleSimulation>();
	// Skip the wheeled base, which would replace the simulation with its own.
	return UChaosVehicleMovementComponent::CreatePhysicsVehicle();
}

void URotatingHabitatVehicleMovementComponent::SetupVehicle(TUniquePtr<Chaos::FSimpleWheeledVehicle>& PVehicle)
{
	// The base sets each spring's preload to sprung mass times gravity, once. Run it at a gravity
	// of 1 to read the sprung masses back; the physics thread then preloads for the gravity of the moment.
	bMeasuringSprungMass = true;
	Super::SetupVehicle(PVehicle);
	bMeasuringSprungMass = false;

	SprungMasses.Reset();
	if (PVehicle.IsValid())
	{
		for (const Chaos::FSimpleSuspensionSim& Spring : PVehicle->Suspension)
		{
			SprungMasses.Add(Spring.Setup().RestingForce);
		}
		if (FRotatingHabitatVehicleSimulation* Simulation = GetSimulation())
		{
			UpdateHabitat();
			Simulation->OwnSuspensionConfigs(*PVehicle, SprungMasses, FMath::Abs(GetGravityZ()));
		}
	}
}

void URotatingHabitatVehicleMovementComponent::OnCreatePhysicsState()
{
	Super::OnCreatePhysicsState();
	FBodyInstance* Body = UpdatedPrimitive ? UpdatedPrimitive->GetBodyInstance() : nullptr;
	if (GetSimulation() && Body && !bTookGravity)
	{
		// The simulation applies gravity from here on, habitat or level, at every physics step.
		bHadGravity = Body->bEnableGravity;
		Body->SetEnableGravity(false);
		bTookGravity = true;
	}
	UpdateHabitat();
}

void URotatingHabitatVehicleMovementComponent::OnDestroyPhysicsState()
{
	if (bTookGravity)
	{
		if (FBodyInstance* Body = UpdatedPrimitive ? UpdatedPrimitive->GetBodyInstance() : nullptr)
		{
			Body->SetEnableGravity(bHadGravity);
		}
		bTookGravity = false;
	}
	Super::OnDestroyPhysicsState();
}

void URotatingHabitatVehicleMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	UpdateHabitat();
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

FVector URotatingHabitatVehicleMovementComponent::GetChassisLocation() const
{
	if (UpdatedPrimitive && UpdatedPrimitive->GetBodyInstance() && UpdatedPrimitive->GetBodyInstance()->IsValidBodyInstance())
	{
		return UpdatedPrimitive->GetCenterOfMass();
	}
	return UpdatedComponent ? UpdatedComponent->GetComponentLocation() : FVector::ZeroVector;
}

void URotatingHabitatVehicleMovementComponent::UpdateHabitat()
{
	ARotatingHabitat* Found = URotatingHabitatSubsystem::FindHabitat(this, GetChassisLocation());
	Habitat = Found;
	if (FRotatingHabitatVehicleSimulation* Simulation = GetSimulation())
	{
		Simulation->SetEnvironment(Found ? Found->GetFrame() : FRotatingHabitatFrame(), Super::GetGravityZ());
	}
}

float URotatingHabitatVehicleMovementComponent::GetGravityZ() const
{
	if (bMeasuringSprungMass)
	{
		return -1.0f;
	}
	if (const ARotatingHabitat* Current = Habitat.Get())
	{
		return -static_cast<float>(Current->GravityAt(GetChassisLocation()).Size());
	}
	return Super::GetGravityZ();
}

FVector URotatingHabitatVehicleMovementComponent::GetUpDirection() const
{
	if (const ARotatingHabitat* Current = Habitat.Get())
	{
		return Current->UpAt(GetChassisLocation());
	}
	return Super::GetGravityZ() > 0.0f ? FVector::DownVector : FVector::UpVector;
}

void URotatingHabitatVehicleMovementComponent::ProcessSleeping(const FControlInputs& ControlInputs)
{
	const ARotatingHabitat* Current = Habitat.Get();
	if (!Current)
	{
		Super::ProcessSleeping(ControlInputs);
		return;
	}
	// The base only lets a vehicle sleep on a gentle slope, judged by its up's world Z.
	// Show it the up measured against the habitat's local up instead, then put it back.
	const FVector Saved = VehicleState.VehicleUpAxis;
	VehicleState.VehicleUpAxis = FVector(0.0, 0.0, FVector::DotProduct(Saved, Current->UpAt(GetChassisLocation())));
	Super::ProcessSleeping(ControlInputs);
	VehicleState.VehicleUpAxis = Saved;
}
