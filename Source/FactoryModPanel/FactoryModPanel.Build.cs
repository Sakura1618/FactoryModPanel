using System.IO;
using UnrealBuildTool;

public class FactoryModPanel : ModuleRules
{
    public FactoryModPanel(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bEnableExceptions = true; // Page callbacks from other mods may throw.
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "FactoryGame", "SML", "Projects",
            "InputCore", "ApplicationCore", "Slate", "SlateCore", "UMG", "AkAudio"
        });

        foreach (string file in Directory.GetFiles(Path.Combine(PluginDirectory, "Localization"), "*.ini"))
        {
            RuntimeDependencies.Add("$(PluginDir)/Localization/" + Path.GetFileName(file), StagedFileType.NonUFS);
        }
        RuntimeDependencies.Add("$(PluginDir)/LICENSE", StagedFileType.NonUFS);
    }
}
