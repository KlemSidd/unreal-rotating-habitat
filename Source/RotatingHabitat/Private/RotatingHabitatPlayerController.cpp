// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#include "RotatingHabitatPlayerController.h"

#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RotatingHabitatMovementComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RotatingHabitatPlayerController)

FVector ARotatingHabitatPlayerController::GetViewUp() const
{
	if (const ACharacter* Character = Cast<ACharacter>(GetPawn()))
	{
		if (const URotatingHabitatMovementComponent* Movement = Cast<URotatingHabitatMovementComponent>(Character->GetCharacterMovement()))
		{
			return Movement->GetUpDirection();
		}
		if (const UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			return -Movement->GetGravityDirection();
		}
	}
	return FVector::UpVector;
}

void ARotatingHabitatPlayerController::UpdateRotation(float DeltaTime)
{
	const FVector Up = GetViewUp();
	const bool bJump = bHaveFrame
		&& FVector::DotProduct(ViewFrame.GetUpVector(), Up) < FMath::Cos(FMath::DegreesToRadians(RelevelAngle));
	FRotator Relative;
	if (!bHaveFrame || bJump)
	{
		// New pawn or a sudden change of up: stand the view on the new floor, keep where it looks.
		ViewFrame = FQuat::FindBetweenNormals(FVector::UpVector, Up);
		Relative = (ViewFrame.Inverse() * GetControlRotation().Quaternion()).Rotator();
		bHaveFrame = true;
	}
	else
	{
		// Read the look angles against last frame's basis. Anything that set the
		// control rotation meanwhile (a cutscene, a script) is picked up here.
		const FQuat Previous = ViewFrame;
		Relative = (Previous.Inverse() * GetControlRotation().Quaternion()).Rotator();

		// Carry the basis along with gravity by the smallest turn. Walking round a
		// habitat this turns about the habitat axis, so the basis never drifts.
		ViewFrame = (FQuat::FindBetweenNormals(Previous.GetUpVector(), Up) * Previous).GetNormalized();
	}

	FRotator DeltaRot(RotationInput);
	if (PlayerCameraManager)
	{
		PlayerCameraManager->ProcessViewRotation(DeltaTime, Relative, DeltaRot);
	}
	else
	{
		Relative += DeltaRot;
	}
	Relative.Roll = 0.0;

	const FRotator World = (ViewFrame * Relative.Quaternion()).Rotator();
	SetControlRotation(World);

	APawn* const P = GetPawnOrSpectator();
	if (!P || !(P->bUseControllerRotationPitch || P->bUseControllerRotationYaw || P->bUseControllerRotationRoll))
	{
		return;
	}
	// Turn the pawn in the gravity frame, not in world pitch/yaw/roll.
	// Characters stand along the local up, so their unused pitch and roll are zero.
	const bool bUpright = P->IsA<ACharacter>();
	const FRotator PawnRelative = (ViewFrame.Inverse() * P->GetActorQuat()).Rotator();
	const FRotator Want(
		P->bUseControllerRotationPitch ? Relative.Pitch : (bUpright ? 0.0 : PawnRelative.Pitch),
		P->bUseControllerRotationYaw ? Relative.Yaw : PawnRelative.Yaw,
		P->bUseControllerRotationRoll ? Relative.Roll : (bUpright ? 0.0 : PawnRelative.Roll));
	P->SetActorRotation(ViewFrame * Want.Quaternion());
}

void ARotatingHabitatPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	bHaveFrame = false;
}
