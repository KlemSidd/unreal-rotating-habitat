// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#include "RotatingHabitat.h"

#include "CollisionQueryParams.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "RotatingHabitatPhysicsComponent.h"
#include "RotatingHabitatShapeComponent.h"
#include "RotatingHabitatSubsystem.h"
#include "TimerManager.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RotatingHabitat)

namespace
{
constexpr double StandardGravity = 980.665; // cm/s^2
}

ARotatingHabitat::ARotatingHabitat()
{
	PrimaryActorTick.bCanEverTick = false;

	Shape = CreateDefaultSubobject<URotatingHabitatShapeComponent>(TEXT("Shape"));
	Shape->SetMobility(EComponentMobility::Movable);
	Shape->SetUsingAbsoluteScale(true);
	RootComponent = Shape;

	RefreshHabitat();
}

void ARotatingHabitat::RefreshHabitat()
{
	const double R = FMath::Max(FloorRadius, 1.0);
	if (SpinInput == ERotatingHabitatSpinInput::FloorGravity)
	{
		Omega = FMath::Sqrt(FMath::Max(FloorGravityG, 0.0) * StandardGravity / R);
	}
	else
	{
		Omega = FMath::Max(SpinRPM, 0.0) * UE_DOUBLE_TWO_PI / 60.0;
	}
	DerivedFloorGravityG = Omega * Omega * R / StandardGravity;
	DerivedSpinRPM = Omega * 60.0 / UE_DOUBLE_TWO_PI;
	DerivedTurnPeriod = Omega > 0.0 ? UE_DOUBLE_TWO_PI / Omega : 0.0;
	DerivedCircumference = UE_DOUBLE_TWO_PI * R;
	DerivedRimSpeed = Omega * R;

	if (Shape)
	{
		Shape->FloorRadius = FloorRadius;
		Shape->OuterRadius = FloorRadius + BelowFloorDepth;
		Shape->CoreRadius = CoreRadius;
		Shape->Length = Length;
		Shape->UpdateBounds();
		Shape->MarkRenderStateDirty();
	}
}

void ARotatingHabitat::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshHabitat();
}

void ARotatingHabitat::PostLoad()
{
	Super::PostLoad();
	RefreshHabitat();
}

void ARotatingHabitat::BeginPlay()
{
	Super::BeginPlay();
	RefreshHabitat();
	if (URotatingHabitatSubsystem* Subsystem = GetWorld()->GetSubsystem<URotatingHabitatSubsystem>())
	{
		Subsystem->RegisterHabitat(this);
	}
	if (bAutoAdoptPhysicsBodies)
	{
		AdoptPhysicsBodies();
		GetWorldTimerManager().SetTimer(AdoptTimer, this, &ARotatingHabitat::AdoptPhysicsBodies, AdoptInterval, true);
	}
}

void ARotatingHabitat::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(AdoptTimer);
	if (URotatingHabitatSubsystem* Subsystem = GetWorld()->GetSubsystem<URotatingHabitatSubsystem>())
	{
		Subsystem->UnregisterHabitat(this);
	}
	Super::EndPlay(Reason);
}

FTransform ARotatingHabitat::GetHabitatTransform() const
{
	return FTransform(GetActorQuat(), GetActorLocation());
}

FVector ARotatingHabitat::GetAxisDirection() const
{
	return GetActorQuat().GetForwardVector();
}

FVector ARotatingHabitat::GetSpinVector() const
{
	return GetAxisDirection() * (bReverseSpin ? -Omega : Omega);
}

bool ARotatingHabitat::ContainsPoint(const FVector& WorldLocation) const
{
	const FVector Local = GetHabitatTransform().InverseTransformPositionNoScale(WorldLocation);
	if (FMath::Abs(Local.X) > Length * 0.5)
	{
		return false;
	}
	const double RadiusSq = Local.Y * Local.Y + Local.Z * Local.Z;
	const double Outer = FloorRadius + BelowFloorDepth;
	return RadiusSq <= Outer * Outer && RadiusSq >= CoreRadius * CoreRadius;
}

double ARotatingHabitat::RadiusAt(const FVector& WorldLocation) const
{
	const FVector Local = GetHabitatTransform().InverseTransformPositionNoScale(WorldLocation);
	return FMath::Sqrt(Local.Y * Local.Y + Local.Z * Local.Z);
}

FVector ARotatingHabitat::UpAt(const FVector& WorldLocation) const
{
	const FVector Axis = GetAxisDirection();
	const FVector Offset = WorldLocation - GetActorLocation();
	return -(Offset - Axis * FVector::DotProduct(Offset, Axis)).GetSafeNormal();
}

FVector ARotatingHabitat::GravityAt(const FVector& WorldLocation) const
{
	// Centrifugal acceleration in the rotating frame: omega^2 times the offset from the axis.
	const FVector Axis = GetAxisDirection();
	const FVector Offset = WorldLocation - GetActorLocation();
	const FVector Radial = Offset - Axis * FVector::DotProduct(Offset, Axis);
	return Radial * (Omega * Omega);
}

FVector ARotatingHabitat::CoriolisFor(const FVector& WorldVelocity) const
{
	if (!bCoriolis)
	{
		return FVector::ZeroVector;
	}
	// Velocity relative to the habitat, so a habitat carried by a moving actor carries its frame along.
	const FVector Relative = WorldVelocity - GetVelocity();
	return -2.0 * FVector::CrossProduct(GetSpinVector(), Relative);
}

FVector ARotatingHabitat::AccelerationAt(const FVector& WorldLocation, const FVector& WorldVelocity) const
{
	return GravityAt(WorldLocation) + CoriolisFor(WorldVelocity);
}

FVector ARotatingHabitat::UnrolledToWorld(const FVector& UnrolledLocation) const
{
	// Arc length becomes angle, height becomes a smaller radius.
	const double R = FMath::Max(FloorRadius, 1.0);
	const double Phi = UnrolledLocation.Y / R;
	const double Radial = R - UnrolledLocation.Z;
	const FVector Local(UnrolledLocation.X, Radial * FMath::Sin(Phi), -Radial * FMath::Cos(Phi));
	return GetHabitatTransform().TransformPositionNoScale(Local);
}

FVector ARotatingHabitat::WorldToUnrolled(const FVector& WorldLocation) const
{
	const double R = FMath::Max(FloorRadius, 1.0);
	const FVector Local = GetHabitatTransform().InverseTransformPositionNoScale(WorldLocation);
	const double Radial = FMath::Sqrt(Local.Y * Local.Y + Local.Z * Local.Z);
	const double Phi = FMath::Atan2(Local.Y, -Local.Z);
	return FVector(Local.X, Phi * R, R - Radial);
}

FTransform ARotatingHabitat::UnrolledTransformToWorld(const FTransform& UnrolledTransform) const
{
	const FVector Unrolled = UnrolledTransform.GetLocation();
	const double R = FMath::Max(FloorRadius, 1.0);
	// Turning about the axis by phi carries the bottom of the habitat to this spot and its up to the local up.
	const FQuat Bend(FVector::XAxisVector, Unrolled.Y / R);
	const FQuat Rotation = GetActorQuat() * Bend * UnrolledTransform.GetRotation();
	return FTransform(Rotation, UnrolledToWorld(Unrolled), UnrolledTransform.GetScale3D());
}

void ARotatingHabitat::AdoptPhysicsBodies()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double Outer = FloorRadius + BelowFloorDepth;
	const FCollisionShape Box = FCollisionShape::MakeBox(FVector(Length * 0.5, Outer, Outer));
	// Any object type (a simulating StaticMeshActor still reports WorldStatic), but only
	// movable components: the static tree, where level geometry lives, is skipped.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RotatingHabitatAdopt), false, this);
	Params.MobilityType = EQueryMobilityType::Dynamic;
	TArray<FOverlapResult> Hits;
	World->OverlapMultiByObjectType(Hits, GetActorLocation(), GetActorQuat(),
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), Box, Params);
	for (const FOverlapResult& Hit : Hits)
	{
		UPrimitiveComponent* Prim = Hit.GetComponent();
		AActor* Owner = Prim ? Prim->GetOwner() : nullptr;
		if (!Owner || !Prim->IsSimulatingPhysics() || Owner->FindComponentByClass<URotatingHabitatPhysicsComponent>())
		{
			continue;
		}
		if (!ContainsPoint(Prim->GetComponentLocation()))
		{
			continue;
		}
		URotatingHabitatPhysicsComponent* Added = NewObject<URotatingHabitatPhysicsComponent>(Owner, NAME_None, RF_Transient);
		Added->RegisterComponent();
		Owner->AddInstanceComponent(Added);
	}
}
