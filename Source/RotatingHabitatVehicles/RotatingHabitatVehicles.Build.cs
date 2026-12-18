// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

using UnrealBuildTool;

public class RotatingHabitatVehicles : ModuleRules
{
	public RotatingHabitatVehicles(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		IWYUSupport = IWYUSupport.Full;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"ChaosVehicles",
			"ChaosVehiclesCore",
			"RotatingHabitat",
		});

		SetupModulePhysicsSupport(Target);
	}
}
