// NEXUS: Beyond the Future. Originally generated from the Epic Games UE 5.8 Third Person template.

using UnrealBuildTool;

public class Nexus : ModuleRules
{
	public Nexus(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"GameplayTasks",
			"UMG",
			"Slate",
			"SlateCore",
			"DeveloperSettings",
			"Niagara"
		});

		// GPU frame timings for the showcase director's perf probe (Dev/NexusShowcaseDirector)
		PrivateDependencyModuleNames.Add("RHI");

		// Input device mapping for the UI flow QA driver's synthetic gamepad presses (Dev/NexusUIFlowSubsystem)
		PrivateDependencyModuleNames.Add("ApplicationCore");

		// JPEG/PNG encoding for the trailer recorder's frames (Dev/NexusCaptureSubsystem); an engine module, not a plugin
		PrivateDependencyModuleNames.Add("ImageWrapper");
		// FFrameGrabber: the recorder reads frames from the presented back buffer (an engine module, not a plugin)
		PrivateDependencyModuleNames.Add("MovieSceneCapture");
		PrivateDependencyModuleNames.Add("RenderCore");   // FlushRenderingCommands when the recorder stops

		// Editor-only helpers used by the headless level builder (Dev/NexusEditorScriptLibrary)
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}

		PublicIncludePaths.AddRange(new string[] {
			"Nexus",
			"Nexus/AI",
			"Nexus/Combat",
			"Nexus/Core",
			"Nexus/Dev",
			"Nexus/Interaction",
			"Nexus/Objectives",
			"Nexus/Player",
			"Nexus/UI",
			"Nexus/World"
		});
	}
}
