// Compile the editor commandlet and the declarations used to author its Blueprint.
using UnrealBuildTool;

public class FSD : ModuleRules
{
    // Keep the generation dependencies inside the editor project.
    public FSD(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "AIModule", "UnrealEd", "BlueprintGraph", "KismetCompiler", "AssetRegistry"
        });
    }
}
