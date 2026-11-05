// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class TaeGeuk : ModuleRules
{
	public TaeGeuk(ReadOnlyTargetRules Target) : base(Target)
	{
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicIncludePaths.Add(ModuleDirectory);

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "EnhancedInput",
            "AIModule",
            "NavigationSystem",

			"GameplayAbilities",
            "GameplayTags",
            "GameplayTasks",
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "Niagara",
			"UMG",
			"Slate",
            "SlateCore",
        });
    }
}
