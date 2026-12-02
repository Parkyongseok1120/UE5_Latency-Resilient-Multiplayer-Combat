using UnrealBuildTool;

// 에디터 전용 도구(에셋 스캐폴드 커맨드렛 등). 게임 빌드에는 들어가지 않는다.
public class Latency_MultiCombatEditor : ModuleRules
{
	public Latency_MultiCombatEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"Slate",
			"SlateCore",
			"UMG",
			"UMGEditor",
			"UnrealEd",
			"Kismet",
			"BlueprintGraph",
			"AssetRegistry",
			"CommonUI",
			"CommonInput",
			"FieldNotification",
			"ModelViewViewModel",
			"ModelViewViewModelBlueprint",
			"ModelViewViewModelEditor",
			"AnimGraph",
			"AnimGraphRuntime",
			"MeshUtilitiesCommon",
			"MeshUtilitiesEngine",
			"PhysicsCore",
			"PhysicsUtilities",
			"TrueSyncShading",
			"Latency_MultiCombat"
		});
	}
}
