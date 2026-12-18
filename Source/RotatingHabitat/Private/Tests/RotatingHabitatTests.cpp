// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

// Automation tests for the Rotating Habitat plugin. Run them from the editor
// (Tools > Session Frontend > Automation, filter "RotatingHabitat") or headless:
//   UnrealEditor-Cmd <Project>.uproject -ExecCmds="Automation RunTests RotatingHabitat;Quit" -nullrhi -unattended
//
// Expected values are exact. In the inertial (non-rotating) frame a free body
// moves in a straight line, so where it meets the floor again, and how far the
// floor has turned meanwhile, have closed forms.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"
#include "RotatingHabitat.h"
#include "RotatingHabitatCharacter.h"
#include "RotatingHabitatMovementComponent.h"
#include "RotatingHabitatPhysicsComponent.h"
#include "RotatingHabitatPlayerController.h"
#include "RotatingHabitatSubsystem.h"
#include "Tests/AutomationCommon.h"

namespace RotatingHabitatTests
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
constexpr float Step = 1.0f / 60.0f;
constexpr double G0 = 980.665;

// A 1 km habitat at 1 g, tilted and moved off the origin so nothing leans on world axes.
constexpr double Radius = 100000.0;
constexpr double Length = 400000.0;
const FVector HabitatLocation(20000.0, -35000.0, 12000.0);
const FRotator HabitatRotation(20.0, 35.0, 10.0); // pitch, yaw, roll

/** Arc drift on the floor of a body leaving radius R0 straight up at V0 and coming back to R0. */
double JumpDrift(double Omega, double FloorRadius, double R0, double V0)
{
	const double T = 2.0 * R0 * V0 / (Omega * Omega * R0 * R0 + V0 * V0);
	const double Phi = FMath::Atan2(Omega * R0 * T, R0 - V0 * T);
	return (Phi - Omega * T) * FloorRadius;
}

/** Arc drift of a body let go at rest (in the rotating frame) at RStart, landing at RLand. */
double DropDrift(double Omega, double FloorRadius, double RStart, double RLand)
{
	const double T = FMath::Sqrt(RLand * RLand - RStart * RStart) / (Omega * RStart);
	const double Phi = FMath::Atan2(Omega * RStart * T, RStart);
	return (Phi - Omega * T) * FloorRadius;
}

/** A test world with zero or Earth gravity and one habitat. */
struct FHabitatScene
{
	FTestWorldWrapper Wrapper;
	UWorld* World = nullptr;
	ARotatingHabitat* Habitat = nullptr;

	bool Init(FAutomationTestBase& Test, bool bZeroGravity)
	{
		if (!Wrapper.CreateTestWorld(EWorldType::Game))
		{
			Wrapper.ForwardErrorMessages(&Test);
			return false;
		}
		World = Wrapper.GetTestWorld();
		AWorldSettings* Settings = World->GetWorldSettings();
		Settings->bGlobalGravitySet = bZeroGravity;
		Settings->GlobalGravityZ = 0.0f;
		Settings->bWorldGravitySet = false;
		if (!Wrapper.BeginPlayInTestWorld())
		{
			Wrapper.ForwardErrorMessages(&Test);
			return false;
		}
		Habitat = World->SpawnActor<ARotatingHabitat>(HabitatLocation, HabitatRotation);
		Habitat->FloorRadius = Radius;
		Habitat->Length = Length;
		Habitat->RefreshHabitat();
		return Habitat != nullptr;
	}

	void Tick(float Seconds)
	{
		for (float T = 0.0f; T < Seconds; T += Step)
		{
			Wrapper.TickTestWorld(Step);
		}
	}

	FTransform OnFloor(const FVector& Unrolled) const
	{
		return Habitat->UnrolledTransformToWorld(FTransform(FRotator::ZeroRotator, Unrolled));
	}

	AActor* Box(const FTransform& Where, const FVector& HalfExtent, bool bSimulate)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		UBoxComponent* Shape = NewObject<UBoxComponent>(Actor);
		Shape->SetMobility(bSimulate ? EComponentMobility::Movable : EComponentMobility::Static);
		Shape->SetBoxExtent(HalfExtent);
		Shape->SetCollisionProfileName(bSimulate ? TEXT("PhysicsActor") : TEXT("BlockAll"));
		Shape->SetRelativeTransform(Where); // before registering: static parts cannot move afterwards
		Actor->SetRootComponent(Shape);
		Shape->RegisterComponent();
		if (bSimulate)
		{
			Shape->SetLinearDamping(0.0f);
			Shape->SetAngularDamping(0.0f);
			Shape->SetUseCCD(true);
			Shape->SetSimulatePhysics(true);
		}
		return Actor;
	}

	/** Floor tiles, 50 cm thick, top at unrolled Z = 0, across [Y0, Y1] and +-HalfWidth along the axis. */
	void Floor(double Y0, double Y1, double HalfWidth, double Tile = 500.0)
	{
		for (double Y = Y0; Y < Y1; Y += Tile)
		{
			Box(OnFloor(FVector(0.0, Y + Tile * 0.5, -25.0)), FVector(HalfWidth, Tile * 0.5 + 1.0, 25.0), false);
		}
	}

	/** Let a pawn with no controller move. The engine picks its movement mode during spawn, so set it again. */
	static void RunWithoutController(ACharacter* Pawn)
	{
		Pawn->GetCharacterMovement()->bRunPhysicsWithNoController = true;
		Pawn->GetCharacterMovement()->SetDefaultMovementMode();
	}

	ARotatingHabitatCharacter* Character(const FVector& Unrolled)
	{
		const FTransform Where = OnFloor(Unrolled);
		ARotatingHabitatCharacter* Pawn = World->SpawnActor<ARotatingHabitatCharacter>(Where.GetLocation(), Where.Rotator());
		RunWithoutController(Pawn);
		return Pawn;
	}
};
} // namespace RotatingHabitatTests

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRotatingHabitatSpinTest, "RotatingHabitat.Spin", RotatingHabitatTests::Flags)
bool FRotatingHabitatSpinTest::RunTest(const FString& Parameters)
{
	using namespace RotatingHabitatTests;
	FHabitatScene Scene;
	if (!Scene.Init(*this, true))
	{
		return false;
	}
	ARotatingHabitat* H = Scene.Habitat;
	const double Omega = FMath::Sqrt(G0 / Radius);
	TestNearlyEqual(TEXT("angular speed from 1 g"), H->GetAngularSpeed(), Omega, 1e-12);
	TestNearlyEqual(TEXT("derived rpm"), H->DerivedSpinRPM, Omega * 60.0 / UE_DOUBLE_TWO_PI, 1e-9);
	TestNearlyEqual(TEXT("derived period"), H->DerivedTurnPeriod, UE_DOUBLE_TWO_PI / Omega, 1e-9);

	H->SpinInput = ERotatingHabitatSpinInput::SpinRate;
	H->SpinRPM = 2.0;
	H->RefreshHabitat();
	const double W2 = 2.0 * UE_DOUBLE_TWO_PI / 60.0;
	TestNearlyEqual(TEXT("floor g from rpm"), H->DerivedFloorGravityG, W2 * W2 * Radius / G0, 1e-9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRotatingHabitatGravityFieldTest, "RotatingHabitat.GravityField", RotatingHabitatTests::Flags)
bool FRotatingHabitatGravityFieldTest::RunTest(const FString& Parameters)
{
	using namespace RotatingHabitatTests;
	FHabitatScene Scene;
	if (!Scene.Init(*this, true))
	{
		return false;
	}
	ARotatingHabitat* H = Scene.Habitat;
	const FVector Floor = H->UnrolledToWorld(FVector(1000.0, 3000.0, 0.0));
	const FVector G = H->GravityAt(Floor);
	TestNearlyEqual(TEXT("1 g on the floor"), G.Size(), G0, 1e-6);
	TestNearlyEqual(TEXT("gravity points away from the axis"), FVector::DotProduct(G.GetSafeNormal(), H->UpAt(Floor)), -1.0, 1e-9);
	TestNearlyEqual(TEXT("gravity ignores the axial position"), H->GravityAt(Floor + H->GetAxisDirection() * 5000.0).Size(), G0, 1e-6);

	const FVector High = H->UnrolledToWorld(FVector(0.0, 0.0, 10000.0));
	TestNearlyEqual(TEXT("weaker 100 m up"), H->GravityAt(High).Size(), G0 * (Radius - 10000.0) / Radius, 1e-6);
	TestTrue(TEXT("no gravity on the axis"), H->GravityAt(H->GetActorLocation()).IsNearlyZero());

	// Moving spinward along the floor, you go round faster than the floor and weigh more.
	const FVector Spinward = Scene.OnFloor(FVector::ZeroVector).GetRotation().GetRightVector();
	const FVector Coriolis = H->CoriolisFor(Spinward * 600.0);
	TestTrue(TEXT("moving spinward is heavier"), FVector::DotProduct(Coriolis, H->UpAt(H->UnrolledToWorld(FVector::ZeroVector))) < 0.0);
	TestNearlyEqual(TEXT("Coriolis size 2 w v"), Coriolis.Size(), 2.0 * H->GetAngularSpeed() * 600.0, 1e-6);
	TestTrue(TEXT("no Coriolis along the axis"), H->CoriolisFor(H->GetAxisDirection() * 600.0).IsNearlyZero());
	H->bCoriolis = false;
	TestTrue(TEXT("Coriolis switch"), H->CoriolisFor(Spinward * 600.0).IsNearlyZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRotatingHabitatUnrolledTest, "RotatingHabitat.Unrolled", RotatingHabitatTests::Flags)
bool FRotatingHabitatUnrolledTest::RunTest(const FString& Parameters)
{
	using namespace RotatingHabitatTests;
	FHabitatScene Scene;
	if (!Scene.Init(*this, true))
	{
		return false;
	}
	ARotatingHabitat* H = Scene.Habitat;
	const FVector Points[] = {
		FVector(0.0, 0.0, 0.0),
		FVector(12345.0, 5000.0, 300.0),
		FVector(-150000.0, -250000.0, 2000.0),
		FVector(0.0, 3.0 * Radius, 0.0),
		FVector(1000.0, -3.1 * Radius, 5000.0),
	};
	for (const FVector& P : Points)
	{
		const FVector World = H->UnrolledToWorld(P);
		TestTrue(*FString::Printf(TEXT("round trip %s"), *P.ToString()), H->WorldToUnrolled(World).Equals(P, 0.01));
		TestNearlyEqual(TEXT("height above floor is distance from the floor"), H->RadiusAt(World), Radius - P.Z, 1e-6);
		const FTransform Placed = H->UnrolledTransformToWorld(FTransform(FRotator::ZeroRotator, P));
		TestNearlyEqual(TEXT("placed things stand along local up"), FVector::DotProduct(Placed.GetRotation().GetUpVector(), H->UpAt(World)), 1.0, 1e-9);
	}
	// Arc length is preserved on the floor: a quarter turn is a quarter of the circumference.
	const FVector A = H->UnrolledToWorld(FVector::ZeroVector);
	const FVector B = H->UnrolledToWorld(FVector(0.0, UE_DOUBLE_HALF_PI * Radius, 0.0));
	TestNearlyEqual(TEXT("quarter turn chord"), FVector::Dist(A, B), Radius * UE_DOUBLE_SQRT_2, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRotatingHabitatContainsTest, "RotatingHabitat.Contains", RotatingHabitatTests::Flags)
bool FRotatingHabitatContainsTest::RunTest(const FString& Parameters)
{
	using namespace RotatingHabitatTests;
	FHabitatScene Scene;
	if (!Scene.Init(*this, true))
	{
		return false;
	}
	ARotatingHabitat* H = Scene.Habitat;
	H->CoreRadius = 5000.0;
	H->RefreshHabitat();
	TestTrue(TEXT("on the floor"), H->ContainsPoint(H->UnrolledToWorld(FVector(0.0, 0.0, 100.0))));
	TestTrue(TEXT("just under the floor"), H->ContainsPoint(H->UnrolledToWorld(FVector(0.0, 0.0, -H->BelowFloorDepth + 10.0))));
	TestFalse(TEXT("past the reach under the floor"), H->ContainsPoint(H->UnrolledToWorld(FVector(0.0, 0.0, -H->BelowFloorDepth - 10.0))));
	TestFalse(TEXT("past the end cap"), H->ContainsPoint(H->UnrolledToWorld(FVector(Length * 0.5 + 10.0, 0.0, 100.0))));
	TestFalse(TEXT("inside the core"), H->ContainsPoint(H->UnrolledToWorld(FVector(0.0, 0.0, Radius - 4000.0))));

	// A smaller habitat nested inside wins, unless the outer one has priority.
	URotatingHabitatSubsystem* Subsystem = Scene.World->GetSubsystem<URotatingHabitatSubsystem>();
	const FVector Inside = H->UnrolledToWorld(FVector(0.0, 0.0, 40000.0));
	ARotatingHabitat* Inner = Scene.World->SpawnActor<ARotatingHabitat>(Inside, FRotator(0.0, 90.0, 0.0));
	Inner->FloorRadius = 5000.0;
	Inner->Length = 20000.0;
	Inner->RefreshHabitat();
	TestTrue(TEXT("nested: smaller wins"), Subsystem->FindHabitatAt(Inside + FVector(0.0, 0.0, 1000.0)) == Inner);
	H->Priority = 1;
	TestTrue(TEXT("nested: priority wins"), Subsystem->FindHabitatAt(Inside + FVector(0.0, 0.0, 1000.0)) == H);
	TestTrue(TEXT("outside both"), Subsystem->FindHabitatAt(H->GetActorLocation() + H->GetAxisDirection() * Length) == nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRotatingHabitatCharacterTest, "RotatingHabitat.Character", RotatingHabitatTests::Flags)
bool FRotatingHabitatCharacterTest::RunTest(const FString& Parameters)
{
	using namespace RotatingHabitatTests;
	FHabitatScene Scene;
	if (!Scene.Init(*this, true))
	{
		return false;
	}
	ARotatingHabitat* H = Scene.Habitat;
	Scene.Floor(-6000.0, 6000.0, 3000.0);
	ARotatingHabitatCharacter* Walker = Scene.Character(FVector(-1500.0, 3000.0, 300.0));
	ARotatingHabitatCharacter* Jumper = Scene.Character(FVector(1500.0, -3000.0, 300.0));
	Scene.Tick(2.0f);

	const float HalfHeight = Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector WalkerAt = H->WorldToUnrolled(Walker->GetActorLocation());
	TestTrue(TEXT("lands and walks"), Walker->GetCharacterMovement()->IsMovingOnGround());
	TestNearlyEqual(TEXT("stands on the floor"), WalkerAt.Z, static_cast<double>(HalfHeight), 5.0);
	TestNearlyEqual(TEXT("stands along local up"), FVector::DotProduct(Walker->GetActorUpVector(), H->UpAt(Walker->GetActorLocation())), 1.0, 1e-6);

	// A 20 m/s jump comes down spinward of where it left, by the exact amount.
	const double V0 = 2000.0;
	const FVector Before = H->WorldToUnrolled(Jumper->GetActorLocation());
	Jumper->LaunchCharacter(H->UpAt(Jumper->GetActorLocation()) * V0, true, true);
	double Peak = Before.Z;
	float Flight = 0.0f;
	for (; Flight < 10.0f; Flight += Step)
	{
		Scene.Wrapper.TickTestWorld(Step);
		Peak = FMath::Max(Peak, H->WorldToUnrolled(Jumper->GetActorLocation()).Z);
		if (Flight > 0.2f && Jumper->GetCharacterMovement()->IsMovingOnGround())
		{
			break;
		}
	}
	const FVector After = H->WorldToUnrolled(Jumper->GetActorLocation());
	const double Want = JumpDrift(H->GetAngularSpeed(), Radius, Radius - Before.Z, V0);
	AddInfo(FString::Printf(TEXT("jump: drift %.1f cm (exact %.1f), peak %.0f cm, flight %.2f s"), After.Y - Before.Y, Want, Peak - Before.Z, Flight));
	TestTrue(TEXT("jump landed"), Flight < 10.0f);
	TestNearlyEqual(TEXT("jump drift matches the exact answer within 1%"), After.Y - Before.Y, Want, FMath::Abs(Want) * 0.01);
	TestNearlyEqual(TEXT("no drift along the axis"), After.X - Before.X, 0.0, 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRotatingHabitatPhysicsDropTest, "RotatingHabitat.PhysicsDrop", RotatingHabitatTests::Flags)
bool FRotatingHabitatPhysicsDropTest::RunTest(const FString& Parameters)
{
	using namespace RotatingHabitatTests;
	FHabitatScene Scene;
	if (!Scene.Init(*this, true))
	{
		return false;
	}
	ARotatingHabitat* H = Scene.Habitat;
	Scene.Floor(-6000.0, 6000.0, 3000.0);
	const double Half = 25.0;
	const double Height = 3000.0;
	AActor* Cube = Scene.Box(Scene.OnFloor(FVector(0.0, 2000.0, Height)), FVector(Half), true);

	// Outside the habitat, past its end cap: no level gravity, so these must stay put.
	const FVector OutsideAt(Length * 0.5 + 5000.0, 0.0, 3000.0);
	AActor* Floater = Scene.Box(Scene.OnFloor(OutsideAt), FVector(Half), true);
	ARotatingHabitatCharacter* Drifter = Scene.Character(OutsideAt + FVector(0.0, 2000.0, 0.0));
	const FVector FloaterStart = Floater->GetActorLocation();
	const FVector DrifterStart = Drifter->GetActorLocation();

	// Sample the free fall; it starts when the habitat adopts the cube.
	FVector Start = H->WorldToUnrolled(Cube->GetActorLocation());
	FVector Prev = Start;
	double HitY = 0.0;
	bool bHit = false;
	for (float T = 0.0f; T < 8.0f && !bHit; T += Step)
	{
		Scene.Wrapper.TickTestWorld(Step);
		const FVector Now = H->WorldToUnrolled(Cube->GetActorLocation());
		if (Now.Z > Start.Z - 0.01)
		{
			Start = Now; // still waiting to be adopted
		}
		else if (Now.Z <= Half || Now.Z >= Prev.Z)
		{
			// Interpolate to the floor between the last two falling samples.
			const double F = (Prev.Z - Half) / FMath::Max(Prev.Z - Now.Z, 1e-6);
			HitY = Prev.Y + FMath::Clamp(F, 0.0, 1.0) * (Now.Y - Prev.Y);
			bHit = true;
		}
		Prev = Now;
	}
	TestTrue(TEXT("the habitat adopted the cube"), Cube->FindComponentByClass<URotatingHabitatPhysicsComponent>() != nullptr);
	TestTrue(TEXT("the cube reached the floor"), bHit);
	const double Want = DropDrift(H->GetAngularSpeed(), Radius, Radius - Start.Z, Radius - Half);
	AddInfo(FString::Printf(TEXT("drop: drift %.1f cm (exact %.1f)"), HitY - Start.Y, Want));
	TestNearlyEqual(TEXT("drop drift matches the exact answer within 4%"), HitY - Start.Y, Want, FMath::Abs(Want) * 0.04);

	Scene.Tick(1.0f);
	TestTrue(TEXT("outside: not adopted"), Floater->FindComponentByClass<URotatingHabitatPhysicsComponent>() == nullptr);
	TestNearlyEqual(TEXT("outside: body floats"), FVector::Dist(Floater->GetActorLocation(), FloaterStart), 0.0, 1.0);
	TestNearlyEqual(TEXT("outside: character floats"), FVector::Dist(Drifter->GetActorLocation(), DrifterStart), 0.0, 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRotatingHabitatLevelGravityTest, "RotatingHabitat.LevelGravityOutside", RotatingHabitatTests::Flags)
bool FRotatingHabitatLevelGravityTest::RunTest(const FString& Parameters)
{
	using namespace RotatingHabitatTests;
	FHabitatScene Scene;
	if (!Scene.Init(*this, false))
	{
		return false;
	}
	// In an ordinary level, a character outside every habitat falls straight down the world Z.
	const FVector Start = Scene.Habitat->GetActorLocation() + Scene.Habitat->GetAxisDirection() * Length + FVector(0.0, 0.0, 10000.0);
	ARotatingHabitatCharacter* Pawn = Scene.World->SpawnActor<ARotatingHabitatCharacter>(Start, FRotator::ZeroRotator);
	FHabitatScene::RunWithoutController(Pawn);
	Scene.Tick(0.5f);
	const FVector Moved = Pawn->GetActorLocation() - Start;
	TestTrue(TEXT("falls"), Moved.Z < -50.0);
	TestNearlyEqual(TEXT("straight down"), Moved.GetSafeNormal().Z, -1.0, 1e-4);
	TestEqual(TEXT("gravity direction"), Pawn->GetCharacterMovement()->GetGravityDirection(), FVector(0.0, 0.0, -1.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRotatingHabitatPlayerViewTest, "RotatingHabitat.PlayerView", RotatingHabitatTests::Flags)
bool FRotatingHabitatPlayerViewTest::RunTest(const FString& Parameters)
{
	using namespace RotatingHabitatTests;
	FHabitatScene Scene;
	if (!Scene.Init(*this, true))
	{
		return false;
	}
	ARotatingHabitat* H = Scene.Habitat;
	// A third of the way round, where local up is far from any world axis.
	const double Y = 2.1 * Radius;
	Scene.Floor(Y - 3000.0, Y + 3000.0, 3000.0);
	ARotatingHabitatCharacter* Pawn = Scene.Character(FVector(0.0, Y, 200.0));
	ARotatingHabitatPlayerController* Controller = Scene.World->SpawnActor<ARotatingHabitatPlayerController>();
	Controller->Possess(Pawn);
	Scene.Tick(1.0f);

	auto Level = [&](const TCHAR* What) {
		Controller->UpdateRotation(Step);
		const FVector Up = H->UpAt(Pawn->GetActorLocation());
		const FRotator View = Controller->GetControlRotation();
		TestNearlyEqual(*FString::Printf(TEXT("%s: looks level"), What), FVector::DotProduct(View.Vector(), Up), 0.0, 1e-4);
		TestNearlyEqual(*FString::Printf(TEXT("%s: no roll"), What), FVector::DotProduct(View.Quaternion().GetUpVector(), Up), 1.0, 1e-6);
		TestNearlyEqual(*FString::Printf(TEXT("%s: pawn upright"), What), FVector::DotProduct(Pawn->GetActorUpVector(), Up), 1.0, 1e-6);
	};
	Level(TEXT("after possess"));

	const FVector Heading = Controller->GetControlRotation().Vector();
	Controller->RotationInput = FRotator(0.0, 40.0, 0.0);
	Level(TEXT("after turning"));
	Controller->RotationInput = FRotator::ZeroRotator;
	TestNearlyEqual(TEXT("turned 40 degrees about local up"), FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Heading, Controller->GetControlRotation().Vector()))), 40.0, 0.01);

	Controller->RotationInput = FRotator(-30.0, 0.0, 0.0);
	Controller->UpdateRotation(Step);
	Controller->RotationInput = FRotator::ZeroRotator;
	const double Pitch = FMath::RadiansToDegrees(FMath::Asin(FVector::DotProduct(Controller->GetControlRotation().Vector(), H->UpAt(Pawn->GetActorLocation()))));
	TestNearlyEqual(TEXT("pitch is measured from the local floor"), FMath::Abs(Pitch), 30.0, 0.01);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
