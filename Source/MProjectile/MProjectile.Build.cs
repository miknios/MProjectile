// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class MProjectile : ModuleRules
{
	public MProjectile(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"MDamage",
				"MTeam",
				
				"Core",
			}
		);


		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"MUtility",
				
				"CoreUObject",
				"Engine",
				"Slate",
				"SlateCore",
				"Niagara",
			}
		);
	}
}