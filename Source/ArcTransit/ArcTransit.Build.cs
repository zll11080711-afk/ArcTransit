using UnrealBuildTool;
public class ArcTransit : ModuleRules
{
    public ArcTransit(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivatePCHHeaderFile = "Private/ArcTransitPCH.h";
        MinFilesUsingPrecompiledHeaderOverride = 1;
        bUseUnity = false;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "FactoryGame", "SML" });
        PrivateDependencyModuleNames.AddRange(new[] { "InputCore", "EnhancedInput", "Slate", "SlateCore", "UMG",
            "DeveloperSettings", "RenderCore", "RHI", "PhysicsCore", "AbstractInstance", "NetCore","AssetRegistry" });
    }
}

