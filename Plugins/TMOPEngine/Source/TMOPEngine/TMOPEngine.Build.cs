using UnrealBuildTool;

public class TMOPEngine : ModuleRules
{
    public TMOPEngine(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
            "AIModule", "NavigationSystem", "GameplayTasks", "UMG", "Slate", "SlateCore",
            "DeveloperSettings", "Json", "JsonUtilities", "Niagara", "MediaAssets",
            "AudioMixer", "EngineSettings", "HairStrandsCore", "HairStrandsCore" // TMOP_PLAYER_GROOM_UE58
        });
        // One-shot notebook render-target readback; no editor-only preview module.
        PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "RHI", "Projects" });
        // Runtime atlas JSON must be staged into packaged builds, not just available in the editor.
        RuntimeDependencies.Add("$(PluginDir)/Content/WorldAtlas/world.json", StagedFileType.UFS);
        RuntimeDependencies.Add("$(PluginDir)/Content/WorldAtlas/coastlines.json", StagedFileType.UFS);
        RuntimeDependencies.Add("$(PluginDir)/Content/WorldAtlas/land_1986.json", StagedFileType.UFS);
        RuntimeDependencies.Add("$(PluginDir)/Content/WorldAtlas/alignments_1986.json", StagedFileType.UFS);
        RuntimeDependencies.Add("$(PluginDir)/Content/WorldAtlas/flags_1986.json", StagedFileType.UFS);
        RuntimeDependencies.Add("$(PluginDir)/Content/WorldAtlas/flags_1986.png", StagedFileType.UFS);
        RuntimeDependencies.Add("$(PluginDir)/Content/WorldAtlas/Portraits/...", StagedFileType.UFS);
        RuntimeDependencies.Add("$(PluginDir)/Content/StockMarket/markets.json", StagedFileType.UFS);
        RuntimeDependencies.Add("$(PluginDir)/Content/WorldAtlas/Flights/flights.json", StagedFileType.UFS);
    }
}
