// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Hunt : ModuleRules
{
	public Hunt(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayTags" });

		PrivateDependencyModuleNames.AddRange(new string[] { "UMG", "Niagara" });
	}
}
