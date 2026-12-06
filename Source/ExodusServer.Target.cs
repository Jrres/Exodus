using UnrealBuildTool;

// Dedicated server build. Requires a source build of Unreal Engine (not the Launcher version).
public class ExodusServerTarget : TargetRules
{
	public ExodusServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Exodus");
	}
}
