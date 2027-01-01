using UnrealBuildTool;

public class LiminalSpace : ModuleRules
{
	public LiminalSpace(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Json"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });
	}
}
