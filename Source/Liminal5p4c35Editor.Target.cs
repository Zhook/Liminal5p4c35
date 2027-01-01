using UnrealBuildTool;
using System.Collections.Generic;

public class Liminal5p4c35EditorTarget : TargetRules
{
	public Liminal5p4c35EditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("LiminalSpace");
	}
}
