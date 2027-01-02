// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

using UnrealBuildTool;

public class Arleon : ModuleRules
{
	public Arleon(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"Arleon",
			"Arleon/Variant_Platforming",
			"Arleon/Variant_Platforming/Animation",
			"Arleon/Variant_Combat",
			"Arleon/Variant_Combat/AI",
			"Arleon/Variant_Combat/Animation",
			"Arleon/Variant_Combat/Gameplay",
			"Arleon/Variant_Combat/Interfaces",
			"Arleon/Variant_Combat/UI",
			"Arleon/Variant_SideScrolling",
			"Arleon/Variant_SideScrolling/AI",
			"Arleon/Variant_SideScrolling/Gameplay",
			"Arleon/Variant_SideScrolling/Interfaces",
			"Arleon/Variant_SideScrolling/UI",
			"Arleon/Magic",
			"Arleon/Movement",
			"Arleon/Magic/Spells",
			"Arleon/Magic/Souls",
			"Arleon/Combat",
			"Arleon/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
