using UnrealBuildTool;

public class BlueprintBridge : ModuleRules
{
    public BlueprintBridge(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "BlueprintGraph", "KismetCompiler", "Json", "AssetRegistry"
        });
    }
}
