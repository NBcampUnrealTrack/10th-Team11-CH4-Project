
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
			"Foliage",
			// 레벨 이동 로딩 화면 · 도착 뒤 셰이더 준비 확인 (UTGTravelSubsystem)
			"MoviePlayer",
			"RenderCore",
		});
	}
}
