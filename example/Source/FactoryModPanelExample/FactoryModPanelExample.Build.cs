using UnrealBuildTool;

public class FactoryModPanelExample : ModuleRules
{
    public FactoryModPanelExample(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "FactoryModPanel" });
    }
}
