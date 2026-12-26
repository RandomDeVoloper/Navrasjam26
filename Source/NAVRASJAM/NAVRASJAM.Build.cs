using UnrealBuildTool;

public class NAVRASJAM : ModuleRules
{
	public NAVRASJAM(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Water: okyanus yuzeyinin yuksekligini ve egimini okumak icin.
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "Water" });

		// Slate, SlateCore, UMG: ekran arayuzu (RaftHUD ve RaftHudWidgets).
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "UMG" });
	}
}
