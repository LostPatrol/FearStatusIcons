// Build the editor authoring module in the game's script namespace.
using UnrealBuildTool;

public class FSDEditorTarget : TargetRules
{
    // The game loads only the commandlet's cooked assets.
    public FSDEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V2;
        ExtraModuleNames.Add("FSD");
    }
}
