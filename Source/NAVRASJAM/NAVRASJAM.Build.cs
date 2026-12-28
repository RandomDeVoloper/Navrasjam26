using UnrealBuildTool;

public class NAVRASJAM : ModuleRules
{
	public NAVRASJAM(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Water: okyanus yuzeyinin yuksekligini ve egimini okumak icin.
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "Water" });
        PublicDependencyModuleNames.Add("UMG");
		// Slate: ekran yazılarının fontu (RaftHUD).
		// AnimationCore: elleri modüle oturtan iki kemikli IK (RaftAnimInstance).
		// CableComponent: harpunun ipi (RaftHarpoon).
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "AnimationCore", "CableComponent", "PhysicsCore" });

		// Yalnız geliştirmede: oyunu kare kare videoya yazan RaftFilm.
		if (Target.Configuration != UnrealTargetConfiguration.Shipping)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "RHI", "RenderCore" });
		}
	}
}
