// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#include "RotatingHabitatVehicleSimulation.h"

#include "Misc/ScopeLock.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"

void FRotatingHabitatVehicleSimulation::SetEnvironment(const FRotatingHabitatFrame& InFrame, double InLevelGravityZ)
{
	FScopeLock Lock(&EnvironmentLock);
	SharedFrame = InFrame;
	SharedLevelGravityZ = InLevelGravityZ;
}

void FRotatingHabitatVehicleSimulation::OwnSuspensionConfigs(Chaos::FSimpleWheeledVehicle& Vehicle, const TArray<float>& Masses, float GravityStrength)
{
	SprungMasses = Masses;
	SuspensionConfigs.Reset();
	for (Chaos::FSimpleSuspensionSim& Spring : Vehicle.Suspension)
	{
		SuspensionConfigs.Add(MakeUnique<Chaos::FSimpleSuspensionConfig>(Spring.Setup()));
		Spring.SetupPtr = SuspensionConfigs.Last().Get();
	}
	for (int32 Index = 0; Index < SuspensionConfigs.Num() && Index < SprungMasses.Num(); ++Index)
	{
		SuspensionConfigs[Index]->RestingForce = SprungMasses[Index] * GravityStrength;
	}
}

void FRotatingHabitatVehicleSimulation::PreloadSprings(double GravityStrength)
{
	// The preload also sets how much of each tire's load comes from the car's rest weight.
	const int32 Count = FMath::Min3(PVehicle->Suspension.Num(), SuspensionConfigs.Num(), SprungMasses.Num());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Chaos::FSimpleSuspensionSim& Spring = PVehicle->Suspension[Index];
		Chaos::FSimpleSuspensionConfig& Config = *SuspensionConfigs[Index];
		if (Spring.SetupPtr != &Config)
		{
			// Re-initialised at runtime (a wheel class swap, say): take a copy of the new settings.
			Config = Spring.Setup();
			Spring.SetupPtr = &Config;
		}
		Config.RestingForce = SprungMasses[Index] * static_cast<float>(GravityStrength);
	}
}

void FRotatingHabitatVehicleSimulation::TickVehicle(UWorld* WorldIn, float DeltaTime, const FChaosVehicleAsyncInput& InputData, FChaosVehicleAsyncOutput& OutputData, Chaos::FRigidBodyHandle_Internal* Handle)
{
	{
		FScopeLock Lock(&EnvironmentLock);
		Frame = SharedFrame;
		LevelGravityZ = SharedLevelGravityZ;
	}

	FVector Acceleration = FVector(0.0, 0.0, LevelGravityZ);
	double GravityStrength = FMath::Abs(LevelGravityZ);
	Up = LevelGravityZ > 0.0 ? FVector::DownVector : FVector::UpVector;
	bInHabitat = false;
	if (Handle)
	{
		// The game thread picked the habitat a frame ago; check the chassis is still in it now.
		const FVector CenterOfMass = Handle->X() + Handle->R().RotateVector(Handle->CenterOfMass());
		if (Frame.Contains(CenterOfMass))
		{
			bInHabitat = true;
			const FVector Gravity = Frame.GravityAt(CenterOfMass);
			Acceleration = Gravity + Frame.CoriolisFor(Handle->V());
			GravityStrength = Gravity.Size();
			Up = Frame.UpAt(CenterOfMass);
		}
	}

	if (PVehicle)
	{
		PreloadSprings(GravityStrength);
	}

	UChaosWheeledVehicleSimulation::TickVehicle(WorldIn, DeltaTime, InputData, OutputData, Handle);

	// The chassis has engine gravity off; this is its gravity, inside a habitat or not.
	if (Handle && !Acceleration.IsZero())
	{
		AddForce(Acceleration, /*bAllowSubstepping*/ true, /*bAccelChange*/ true);
	}
}

void FRotatingHabitatVehicleSimulation::ApplyTorqueControl(float DeltaTime, const FChaosVehicleAsyncInput& InputData)
{
	if (!bInHabitat)
	{
		UChaosWheeledVehicleSimulation::ApplyTorqueControl(DeltaTime, InputData);
		return;
	}
	if (!PVehicle || !RigidHandle || !PVehicle->HasTorqueControlSetup())
	{
		return;
	}
	ApplyHabitatTorqueControl(DeltaTime, InputData.PhysicsInputs.NetworkInputs.VehicleInputs);
	ApplyHabitatStabilize(DeltaTime);
}

void FRotatingHabitatVehicleSimulation::ApplyHabitatTorqueControl(float DeltaTime, const FControlInputs& Inputs)
{
	const Chaos::FTorqueControlConfig& Torque = PVehicle->GetTorqueControl().Setup();
	if (!Torque.Enabled)
	{
		return;
	}
	const FVector Forward = VehicleState.VehicleForwardAxis;
	const FVector Right = VehicleState.VehicleRightAxis;
	const FVector VehicleUp = VehicleState.VehicleUpAxis;
	const FVector Spin = VehicleState.VehicleWorldAngularVelocity;
	FVector Total = FVector::ZeroVector;

	// Target rotation: a spring-damper that turns the vehicle's up toward the local up,
	// leaned by the roll and pitch the player asks for.
	if (PVehicle->HasTargetRotationControlSetup())
	{
		const Chaos::FTargetRotationControlConfig& Target = PVehicle->GetTargetRotationControl().Setup();
		double Roll = Inputs.SteeringInput * Target.RollControlScaling;
		if (Target.bRollVsSpeedEnabled)
		{
			const bool bGrounded = PVehicle->Wheels.Num() > 0 && PVehicle->Wheels[0].InContact();
			const double Speed = FMath::Min(Chaos::CmToM(VehicleState.ForwardSpeed), 20.0);
			Roll = bGrounded ? Roll * Speed * Speed * DeltaTime * 60.0 : 0.0;
		}
		const double RollLimit = FMath::DegreesToRadians(Target.RollMaxAngle);
		const double PitchLimit = FMath::DegreesToRadians(Target.PitchMaxAngle);
		Roll = FMath::Clamp(Roll, -RollLimit, RollLimit);
		const double Pitch = FMath::Clamp(Inputs.PitchInput * Target.PitchControlScaling, -PitchLimit, PitchLimit);
		const FVector Goal = (Up + Right * Roll + Forward * Pitch).GetSafeNormal();

		const FQuat Turn = FQuat::FindBetweenNormals(VehicleUp, Goal);
		const FVector Axis = Turn.GetRotationAxis();
		const double Strength = FMath::Clamp(Turn.GetAngle() * Target.RotationStiffness - FVector::DotProduct(Spin, Axis) * Target.RotationDamping,
			-Target.MaxAccel, Target.MaxAccel);
		const FVector Correction = Axis * Strength;
		Total += Forward * FVector::DotProduct(Correction, Forward) * Target.AutoCentreRollStrength
			+ Right * FVector::DotProduct(Correction, Right) * Target.AutoCentrePitchStrength
			+ VehicleUp * FVector::DotProduct(Correction, VehicleUp) * Target.AutoCentreYawStrength;
	}

	// Direct torque from the player's roll, pitch and yaw, about the vehicle's own axes.
	Total += -Forward * Inputs.RollInput * Torque.RollTorqueScaling
		+ Right * Inputs.PitchInput * Torque.PitchTorqueScaling
		+ VehicleUp * Inputs.YawInput * Torque.YawTorqueScaling
		+ VehicleUp * Inputs.RollInput * Torque.YawFromRollTorqueScaling
		- Spin * Torque.RotationDamping;

	AddTorqueInRadians(Total, /*bAllowSubstepping*/ true, /*bAccelChange*/ true);
}

void FRotatingHabitatVehicleSimulation::ApplyHabitatStabilize(float DeltaTime)
{
	if (!PVehicle->HasStabilizeControlSetup() || DeltaTime <= 0.0f)
	{
		return;
	}
	const Chaos::FStabilizeControlConfig& Stabilize = PVehicle->GetStabilizeControl().Setup();
	if (!Stabilize.Enabled)
	{
		return;
	}
	// Hold height above the floor and position on it: damp velocity along the local up and
	// across the floor, measured against the habitat (which may be riding on a ship).
	const FVector Relative = VehicleState.VehicleWorldVelocity - Frame.Velocity;
	const double Climb = FVector::DotProduct(Relative, Up);
	const FVector Across = Relative - Up * Climb;
	AddForce((-Stabilize.AltitudeHoldZ * Climb * Up - Stabilize.PositionHoldXY * Across) / DeltaTime);
}
