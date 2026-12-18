// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#include "RotatingHabitatPhysicsComponent.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "RotatingHabitatOwnGravity.h"
#include "RotatingHabitatSubsystem.h"
#include "GameFramework/Actor.h"
#include "RotatingHabitat.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RotatingHabitatPhysicsComponent)

URotatingHabitatPhysicsComponent::URotatingHabitatPhysicsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void URotatingHabitatPhysicsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	if (IRotatingHabitatOwnGravity::AppliesOwnGravity(Owner))
	{
		// Something else on this actor (a vehicle, say) applies habitat gravity already.
		for (auto It = Taken.CreateIterator(); It; ++It)
		{
			if (UPrimitiveComponent* Prim = It.Key().Get())
			{
				Prim->SetEnableGravity(It.Value().bHadGravity);
			}
			It.RemoveCurrent();
		}
		LastHabitat = nullptr;
		return;
	}
	TInlineComponentArray<UPrimitiveComponent*> Prims(Owner);
	ARotatingHabitat* AnyHabitat = nullptr;
	for (UPrimitiveComponent* Prim : Prims)
	{
		if (!Prim->IsSimulatingPhysics())
		{
			if (Taken.Contains(Prim))
			{
				Release(Prim);
			}
			continue;
		}
		const FVector Location = Prim->GetCenterOfMass();
		ARotatingHabitat* Habitat = URotatingHabitatSubsystem::FindHabitat(this, Location);
		if (!Habitat)
		{
			if (Taken.Contains(Prim))
			{
				Release(Prim);
			}
			continue;
		}
		AnyHabitat = Habitat;
		const double Now = GetWorld()->GetTimeSeconds();
		FTaken* Entry = Taken.Find(Prim);
		if (!Entry)
		{
			Entry = &Taken.Add(Prim, FTaken{Prim->IsGravityEnabled(), Now});
			Prim->SetEnableGravity(false);
			// It may have gone to sleep where there was no gravity; it has to fall now.
			Prim->WakeAllRigidBodies();
		}
		// Asleep after settling under habitat gravity means resting on something.
		if (bSkipSleepingBodies && Now - Entry->Since > 1.0 && !Prim->RigidBodyIsAwake())
		{
			continue;
		}
		const FVector Accel = Habitat->AccelerationAt(Location, Prim->GetPhysicsLinearVelocity());
		if (USkeletalMeshComponent* Skel = Cast<USkeletalMeshComponent>(Prim))
		{
			Skel->AddForceToAllBodiesBelow(Accel, NAME_None, /*bAccelChange*/ true, /*bIncludeSelf*/ true);
		}
		else
		{
			Prim->AddForce(Accel, NAME_None, /*bAccelChange*/ true);
		}
	}
	LastHabitat = AnyHabitat;
}

void URotatingHabitatPhysicsComponent::Release(UPrimitiveComponent* Prim)
{
	if (const FTaken* Was = Taken.Find(Prim))
	{
		Prim->SetEnableGravity(Was->bHadGravity);
		Taken.Remove(Prim);
	}
}

void URotatingHabitatPhysicsComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	for (const TPair<TWeakObjectPtr<UPrimitiveComponent>, FTaken>& Pair : Taken)
	{
		if (UPrimitiveComponent* Prim = Pair.Key.Get())
		{
			Prim->SetEnableGravity(Pair.Value.bHadGravity);
		}
	}
	Taken.Reset();
	Super::EndPlay(Reason);
}
