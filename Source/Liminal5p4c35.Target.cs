using UnrealBuildTool;
using System.Collections.Generic;

public class Liminal5p4c35Target : TargetRules
{
	public Liminal5p4c35Target(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("LiminalSpace");
	}
}
