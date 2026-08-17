// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class RacingPartyGameCplus : ModuleRules
{
	public RacingPartyGameCplus(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"ChaosVehicles",
			"PhysicsCore",
			"UMG",
			"Slate"
		});

		PublicIncludePaths.AddRange(new string[] {
			"RacingPartyGameCplus",
			"RacingPartyGameCplus/Physics",
			"RacingPartyGameCplus/SportsCar",
			"RacingPartyGameCplus/OffroadCar",
			"RacingPartyGameCplus/Variant_OffRoad",
			"RacingPartyGameCplus/Variant_TimeTrial",
			"RacingPartyGameCplus/Variant_TimeTrial/UI"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
