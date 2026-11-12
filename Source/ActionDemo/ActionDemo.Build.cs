// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class ActionDemo : ModuleRules
{
	public ActionDemo(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", 
			"CoreUObject", 
			"Engine", 
			"InputCore", 
			"EnhancedInput",
			"GameplayTags",
			"GameplayTasks",
			"UMG",
			"Niagara", 
			"GameplayAbilities",
			"MotionWarping",
			// Boss 入场 CG（BossIntro 阶段）各端本地播放关卡序列
			"LevelSequence",
			"MovieScene"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {"AIModule", "NavigationSystem", "AnimGraphRuntime", "AnimGraphRuntime" });

		// 联机对局 HUD（UCMatchOverlayWidget）在 C++ 中构建 UMG 控件树需要 Slate
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
