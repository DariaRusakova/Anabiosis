// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Anabiosis : ModuleRules
{
	public Anabiosis(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AnimGraphRuntime",
        "Niagara",
			"AIModule",
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate", "SlateCore", "MoviePlayer"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("UnrealEd");

		PublicIncludePaths.AddRange(new string[] {
			"Anabiosis",
			"Anabiosis/Variant_Horror",
			"Anabiosis/Variant_Horror/UI",
			"Anabiosis/Variant_Shooter",
			"Anabiosis/Variant_Shooter/AI",
			"Anabiosis/Variant_Shooter/UI",
			"Anabiosis/Variant_Shooter/Weapons"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
