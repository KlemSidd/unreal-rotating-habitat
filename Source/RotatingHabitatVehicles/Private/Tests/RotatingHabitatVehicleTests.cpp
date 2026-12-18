// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

// Automation tests for vehicles in a Rotating Habitat. Run with the rest of the
// plugin's tests (filter "RotatingHabitat").
//
// Seen from outside, a vehicle on the floor at radius r, moving along the floor
// at v relative to it, goes round a circle at speed omega*r + v, so the floor
// (through the springs) must push it toward the axis with m * (omega*r + v)^2 / r:
// more than its weight driving with the spin, less against it.
//
// Rolling, the engine's reported tire load matches that exactly. At rest it
// reads a little under the weight (about 98% for the test vehicle), so the
// rest test first measures the same vehicle with the stock Chaos component on
// a flat floor under Earth gravity and expects the habitat to read the same.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ChaosVehicleWheel.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/WorldSettings.h"
#include "RotatingHabitat.h"
#include "RotatingHabitatPhysicsComponent.h"
#include "RotatingHabitatVehicleMovementComponent.h"
#include "Tests/AutomationCommon.h"

namespace RotatingHabitatVehicleTests
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
constexpr float Step = 1.0f / 60.0f;

// A 1 km habitat at 1 g, tilted and moved off the origin so nothing leans on world axes.
constexpr double Radius = 100000.0;
constexpr double Length = 400000.0;
const FVector HabitatLocation(20000.0, -35000.0, 12000.0);
const FRotator HabitatRotation(20.0, 35.0, 10.0);

constexpr float VehicleMass = 1000.0f;
const FVector ChassisHalfExtent(200.0, 90.0, 25.0);
constexpr double RideHeight = 60.0; // chassis center above the floor when spawned

/**
 * The engine builds its constraint suspension only for skeletal meshes with a physics asset, and the
 * test vehicles are plain boxes. Switch to the engine's force suspension for the test and back after.
 * Both kinds push along the vehicle's own up, so neither depends on which way gravity points.
 */
struct FForceSuspension
{
	IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("p.Vehicle.DisableConstraintSuspension"));
	int32 Saved = Variable ? Variable->GetInt() : 0;
	FForceSuspension() { Set(1); }
	~FForceSuspension() { Set(Saved); }
	void Set(int32 Value) const
	{
		if (Variable)
		{
			Variable->Set(Value, ECVF_SetByCode);
		}
	}
};

struct FVehicleScene
{
	FForceSuspension ForceSuspension;
	FTestWorldWrapper Wrapper;
	UWorld* World = nullptr;
	ARotatingHabitat* Habitat = nullptr;

	bool Init(FAutomationTestBase& Test, float LevelGravityZ)
	{
		if (!Wrapper.CreateTestWorld(EWorldType::Game))
		{
			Wrapper.ForwardErrorMessages(&Test);
			return false;
		}
		World = Wrapper.GetTestWorld();
		AWorldSettings* Settings = World->GetWorldSettings();
		Settings->bGlobalGravitySet = true;
		Settings->GlobalGravityZ = LevelGravityZ;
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

	/** A transform on the curved floor; Yaw 90 faces around the floor (unrolled +Y) instead of along the axis. */
	FTransform OnFloor(const FVector& Unrolled, double Yaw = 0.0) const
	{
		return Habitat->UnrolledTransformToWorld(FTransform(FRotator(0.0, Yaw, 0.0), Unrolled));
	}

	/** Floor tiles, 50 cm thick, top at unrolled Z = 0, across [Y0, Y1] and +-HalfWidth along the axis. */
	void Floor(double Y0, double Y1, double HalfWidth, double Tile = 500.0)
	{
		for (double Y = Y0; Y < Y1; Y += Tile)
		{
			AActor* Actor = World->SpawnActor<AActor>();
			UBoxComponent* Shape = NewObject<UBoxComponent>(Actor);
			Shape->SetMobility(EComponentMobility::Static);
			Shape->SetBoxExtent(FVector(HalfWidth, Tile * 0.5 + 1.0, 25.0));
			Shape->SetCollisionProfileName(TEXT("BlockAll"));
			Shape->SetRelativeTransform(OnFloor(FVector(0.0, Y + Tile * 0.5, -25.0)));
			Actor->SetRootComponent(Shape);
			Shape->RegisterComponent();
		}
	}

	/**
	 * A four-wheeled box with no engine and no air resistance, so it rolls freely, made without any assets. WheelLoadRatio is the
	 * share of each tire's load taken from the springs; the rest comes from the preload (the engine default is 0.5).
	 */
	template <typename TMovement = URotatingHabitatVehicleMovementComponent>
	TMovement* Vehicle(const FTransform& Where, float WheelLoadRatio)
	{
		APawn* Pawn = World->SpawnActor<APawn>(Where.GetLocation(), Where.Rotator());
		UBoxComponent* Chassis = NewObject<UBoxComponent>(Pawn);
		Chassis->SetMobility(EComponentMobility::Movable);
		Chassis->SetBoxExtent(ChassisHalfExtent);
		Chassis->SetCollisionProfileName(TEXT("PhysicsActor"));
		Chassis->SetWorldTransform(Where);
		Pawn->SetRootComponent(Chassis);
		Chassis->RegisterComponent();
		Chassis->SetLinearDamping(0.0f);
		Chassis->SetAngularDamping(0.0f);
		Chassis->SetSimulatePhysics(true);

		// Vehicles read wheel settings from the wheel class defaults when they are made. Stiff springs.
		UChaosVehicleWheel* Defaults = GetMutableDefault<UChaosVehicleWheel>();
		const float SavedRatio = Defaults->WheelLoadRatio;
		const float SavedRate = Defaults->SpringRate;
		Defaults->WheelLoadRatio = WheelLoadRatio;
		Defaults->SpringRate = 1000.0f;

		TMovement* Movement = NewObject<TMovement>(Pawn);
		Movement->Mass = VehicleMass;
		Movement->bMechanicalSimEnabled = false;
		Movement->bReverseAsBrake = false;
		Movement->DragCoefficient = 0.0f; // no air: downforce grows with speed and would blur the floor push
		Movement->DownforceCoefficient = 0.0f;
		const FVector Corners[] = {{130.0, -80.0, -20.0}, {130.0, 80.0, -20.0}, {-130.0, -80.0, -20.0}, {-130.0, 80.0, -20.0}};
		for (int32 Index = 0; Index < 4; ++Index)
		{
			FChaosWheelSetup& Wheel = Movement->WheelSetups.AddDefaulted_GetRef();
			Wheel.WheelClass = UChaosVehicleWheel::StaticClass();
			Wheel.BoneName = *FString::Printf(TEXT("Wheel%d"), Index); // any name: a box has no bones, so the offset is used as is
			Wheel.AdditionalOffset = Corners[Index];
		}
		Movement->SetUpdatedComponent(Chassis);
		Movement->RegisterComponent();

		Defaults->WheelLoadRatio = SavedRatio;
		Defaults->SpringRate = SavedRate;
		return Movement;
	}

	static UPrimitiveComponent* Chassis(const UChaosWheeledVehicleMovementComponent* Movement)
	{
		return Cast<UPrimitiveComponent>(Movement->UpdatedComponent);
	}

	/** Total tire load: what the springs push, blended with the preload by WheelLoadRatio. */
	static double SpringTotal(const UChaosWheeledVehicleMovementComponent* Movement)
	{
		double Total = 0.0;
		for (int32 Index = 0; Index < Movement->WheelSetups.Num(); ++Index)
		{
			Total += Movement->GetWheelState(Index).SpringForce;
		}
		return Total;
	}

	/** Unit vector along the floor in the direction of spin, at a world location. */
	FVector Spinward(const FVector& WorldLocation) const
	{
		return FVector::CrossProduct(Habitat->GetSpinVector().GetSafeNormal(), -Habitat->UpAt(WorldLocation)).GetSafeNormal();
	}
};

/** Reported tire load per unit weight of the stock Chaos vehicle at rest on a flat floor under Earth gravity. */
double StockLoadPerWeight(FAutomationTestBase& Test, float WheelLoadRatio)
{
	FVehicleScene Scene;
	if (!Scene.Init(Test, -980.0f))
	{
		return 0.0;
	}
	const FVector Base(0.0, 0.0, -300000.0); // well away from the habitat
	AActor* Actor = Scene.World->SpawnActor<AActor>();
	UBoxComponent* Ground = NewObject<UBoxComponent>(Actor);
	Ground->SetMobility(EComponentMobility::Static);
	Ground->SetBoxExtent(FVector(2000.0, 2000.0, 25.0));
	Ground->SetCollisionProfileName(TEXT("BlockAll"));
	Ground->SetRelativeTransform(FTransform(Base - FVector(0.0, 0.0, 25.0)));
	Actor->SetRootComponent(Ground);
	Ground->RegisterComponent();
	UChaosWheeledVehicleMovementComponent* Stock = Scene.Vehicle<UChaosWheeledVehicleMovementComponent>(FTransform(Base + FVector(0.0, 0.0, RideHeight)), WheelLoadRatio);
	Scene.Tick(3.0f);
	const double Weight = FVehicleScene::Chassis(Stock)->GetMass() * 980.0;
	const double PerWeight = FVehicleScene::SpringTotal(Stock) / Weight;
	Test.AddInfo(FString::Printf(TEXT("stock vehicle on Earth, load ratio %.1f: tire load / weight %.4f"), WheelLoadRatio, PerWeight));
	return PerWeight;
}

/** Push the floor must give a vehicle of mass m at radius r moving along the floor at v (positive with the spin). */
double FloorPush(double Mass, double Omega, double R, double V)
{
	const double Inertial = Omega * R + V;
	return Mass * Inertial * Inertial / R;
}
} // namespace RotatingHabitatVehicleTests

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRotatingHabitatVehicleRestTest, "RotatingHabitat.Vehicle.Rest", RotatingHabitatVehicleTests::Flags)
bool FRotatingHabitatVehicleRestTest::RunTest(const FString& Parameters)
{
	using namespace RotatingHabitatVehicleTests;
	const double Stock = StockLoadPerWeight(*this, 0.5f);
	FVehicleScene Scene;
	if (!Scene.Init(*this, 0.0f))
	{
		return false;
	}
	Scene.Floor(-1500.0, 1500.0, 1000.0);
	URotatingHabitatVehicleMovementComponent* Movement = Scene.Vehicle(Scene.OnFloor(FVector(0.0, 0.0, RideHeight)), 0.5f);
	UPrimitiveComponent* Chassis = FVehicleScene::Chassis(Movement);
	if (!TestNotNull(TEXT("chassis"), Chassis))
	{
		return false;
	}
	Scene.Tick(3.0f);

	const FVector Where = Chassis->GetCenterOfMass();
	const double Mass = Chassis->GetMass();
	const double Weight = Mass * Scene.Habitat->GravityAt(Where).Size();
	TestTrue(TEXT("found its habitat"), Movement->GetHabitat() == Scene.Habitat);
	TestFalse(TEXT("engine gravity off on the chassis"), Chassis->IsGravityEnabled());
	TestNull(TEXT("habitat left it to its own component"), Chassis->GetOwner()->FindComponentByClass<URotatingHabitatPhysicsComponent>());
	TestNearlyEqual(TEXT("mass"), Mass, static_cast<double>(VehicleMass), 1.0);
	TestNearlyEqual(TEXT("GetGravityZ is the local gravity"), static_cast<double>(Movement->GetGravityZ()), -Scene.Habitat->GravityAt(Where).Size(), 1.0);

	const FVector Unrolled = Scene.Habitat->WorldToUnrolled(Where);
	const double PerWeight = FVehicleScene::SpringTotal(Movement) / Weight;
	AddInfo(FString::Printf(TEXT("habitat at rest: tire load / weight %.4f (stock on Earth %.4f), height %.1f cm"), PerWeight, Stock, Unrolled.Z));
	TestTrue(TEXT("still on the floor"), Unrolled.Z > 20.0 && Unrolled.Z < 80.0);
	TestTrue(TEXT("did not slide"), FMath::Abs(Unrolled.Y) < 5.0 && FMath::Abs(Unrolled.X) < 5.0);
	const double Lean = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Chassis->GetUpVector(), Scene.Habitat->UpAt(Where)), -1.0, 1.0)));
	TestTrue(FString::Printf(TEXT("sits level on the curved floor (lean %.2f deg)"), Lean), Lean < 1.0);
	// Half of the tire load is the preload: it is only right if the preload is for this habitat's gravity,
	// not the level's (zero here, which would read about half).
	TestNearlyEqual(TEXT("tire load matches the stock vehicle on Earth"), PerWeight, Stock, 0.005);

	double Sprung = 0.0;
	for (const float Part : Movement->GetSprungMasses())
	{
		Sprung += Part;
	}
	TestNearlyEqual(TEXT("sprung masses add up to the vehicle"), Sprung, Mass, Mass * 0.01);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRotatingHabitatVehicleCoriolisTest, "RotatingHabitat.Vehicle.Coriolis", RotatingHabitatVehicleTests::Flags)
bool FRotatingHabitatVehicleCoriolisTest::RunTest(const FString& Parameters)
{
	using namespace RotatingHabitatVehicleTests;
	FVehicleScene Scene;
	if (!Scene.Init(*this, 0.0f))
	{
		return false;
	}
	Scene.Floor(-4000.0, 4000.0, 2000.0);
	// One rolls with the spin, one against it, side by side along the axis. There is no engine, so they
	// roll freely and keep most of their speed.
	URotatingHabitatVehicleMovementComponent* With = Scene.Vehicle(Scene.OnFloor(FVector(-800.0, -2500.0, RideHeight), 90.0), 1.0f);
	URotatingHabitatVehicleMovementComponent* Against = Scene.Vehicle(Scene.OnFloor(FVector(800.0, 2500.0, RideHeight), 90.0), 1.0f);
	Scene.Tick(1.0f);

	constexpr double Speed = 1500.0; // 15 m/s
	struct FRun
	{
		URotatingHabitatVehicleMovementComponent* Movement;
		double Sign;
		const TCHAR* Name;
		double RatioSum = 0.0;
		int32 Samples = 0;
	};
	FRun Runs[] = {{With, 1.0, TEXT("with the spin")}, {Against, -1.0, TEXT("against the spin")}};
	for (FRun& Run : Runs)
	{
		UPrimitiveComponent* Chassis = FVehicleScene::Chassis(Run.Movement);
		Chassis->SetPhysicsLinearVelocity(Scene.Spinward(Chassis->GetCenterOfMass()) * Speed * Run.Sign);
	}
	Scene.Tick(0.8f); // let the springs settle after the push

	const double Omega = Scene.Habitat->GetAngularSpeed();
	for (float T = 0.0f; T < 1.0f; T += Step)
	{
		Scene.Wrapper.TickTestWorld(Step);
		for (FRun& Run : Runs)
		{
			UPrimitiveComponent* Chassis = FVehicleScene::Chassis(Run.Movement);
			const FVector Where = Chassis->GetCenterOfMass();
			const double V = FVector::DotProduct(Chassis->GetPhysicsLinearVelocity(), Scene.Spinward(Where));
			const double Expected = FloorPush(Chassis->GetMass(), Omega, Scene.Habitat->RadiusAt(Where), V);
			Run.RatioSum += FVehicleScene::SpringTotal(Run.Movement) / Expected;
			++Run.Samples;
		}
	}
	for (const FRun& Run : Runs)
	{
		UPrimitiveComponent* Chassis = FVehicleScene::Chassis(Run.Movement);
		const FVector Where = Chassis->GetCenterOfMass();
		const double V = FVector::DotProduct(Chassis->GetPhysicsLinearVelocity(), Scene.Spinward(Where));
		const double Ratio = Run.RatioSum / FMath::Max(Run.Samples, 1);
		const double Weight = Chassis->GetMass() * Scene.Habitat->GravityAt(Where).Size();
		AddInfo(FString::Printf(TEXT("%s: speed %.0f cm/s, exact push / resting weight %.3f, tire load / exact push %.4f"),
			Run.Name, V, FloorPush(Chassis->GetMass(), Omega, Scene.Habitat->RadiusAt(Where), V) / Weight, Ratio));
		TestTrue(FString::Printf(TEXT("%s: still rolling"), Run.Name), FMath::Abs(V) > Speed * 0.9 && V * Run.Sign > 0.0);
		TestNearlyEqual(FString::Printf(TEXT("%s: floor push matches exact"), Run.Name), Ratio, 1.0, 0.01);
		const FVector Unrolled = Scene.Habitat->WorldToUnrolled(Where);
		TestTrue(FString::Printf(TEXT("%s: on the floor"), Run.Name), Unrolled.Z > 10.0 && Unrolled.Z < 90.0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRotatingHabitatVehicleOutsideTest, "RotatingHabitat.Vehicle.LevelGravityOutside", RotatingHabitatVehicleTests::Flags)
bool FRotatingHabitatVehicleOutsideTest::RunTest(const FString& Parameters)
{
	using namespace RotatingHabitatVehicleTests;
	// Outside every habitat the vehicle applies the level's own gravity itself.
	FVehicleScene Scene;
	if (!Scene.Init(*this, -980.0f))
	{
		return false;
	}
	const FTransform Far(FRotator::ZeroRotator, HabitatLocation + FVector(0.0, 0.0, 500000.0));
	URotatingHabitatVehicleMovementComponent* Movement = Scene.Vehicle(Far, 0.5f);
	UPrimitiveComponent* Chassis = FVehicleScene::Chassis(Movement);
	const double Start = Scene.World->GetTimeSeconds();
	Scene.Tick(1.0f);
	const double Elapsed = Scene.World->GetTimeSeconds() - Start;
	TestNull(TEXT("no habitat out here"), Movement->GetHabitat());
	TestFalse(TEXT("engine gravity off on the chassis"), Chassis->IsGravityEnabled());
	const double Fall = Chassis->GetPhysicsLinearVelocity().Z;
	AddInfo(FString::Printf(TEXT("fall speed after %.4f s: %.1f cm/s (exact %.1f)"), Elapsed, Fall, -980.0 * Elapsed));
	TestNearlyEqual(TEXT("falls at the level's gravity"), Fall, -980.0 * Elapsed, 980.0 * 0.005);
	TestNearlyEqual(TEXT("GetGravityZ is the level's"), static_cast<double>(Movement->GetGravityZ()), -980.0, 1.0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
