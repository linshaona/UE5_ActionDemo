// Fill out your copyright notice in the Description page of Project Settings.

#include "Games/CGameMode.h"
#include "AbilitySystemGlobals.h"

void ACGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// 初始化 GAS 全局数据（初始化 GameplayCueManager 并加载 Cue 路径）
	UAbilitySystemGlobals::Get().InitGlobalData();
}
