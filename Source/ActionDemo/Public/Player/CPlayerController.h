// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "InputActionValue.h"
#include "GameFramework/PlayerController.h"
#include "CPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class UCMatchOverlayWidget;
class UCPauseMenuWidget;
class UUserWidget;
class ASpectatorPawn;
class ALevelSequenceActor;
class ULevelSequencePlayer;
class ACGameState;
class SWidget;
/**
 *
 */
UCLASS()
class ACTIONDEMO_API ACPlayerController : public APlayerController
{
	GENERATED_BODY()

private:
	UPROPERTY(EditAnywhere,Category = "Input")
	TArray<TObjectPtr<UInputMappingContext>>InputMappingContexts;

	/** 旁观期间动态加/卸的 IMC（BP_PlayerController 中配置为 IMC_SpectatorPawn_Keyboard/Gamepad：
	 *  IA_FlyUp/FlyDown 等旁观专属键位映射）。不做常驻——玩家 IMC 在旁观期间继续生效，
	 *  旁观 IMC 以更高优先级临时叠加，离开旁观即卸下，玩家键位原样恢复 */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<TObjectPtr<UInputMappingContext>> SpectatorMappingContexts;

	UPROPERTY()
	TObjectPtr<UCMatchOverlayWidget> MatchOverlayWidget;

	/** 暂停菜单呼出键（BP_PlayerController 中配置为 IA_Pause；未配置则不监听。IA 需开启 bTriggerWhenPaused，否则单机暂停后无法再按 Esc 关闭） */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> PauseMenuAction;

	/** 暂停菜单控件类（BP_PlayerController 中配置为 WBP_PauseMenu；未配置时呼出仅打警告） */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UCPauseMenuWidget> PauseMenuWidgetClass;

	/** 联机对局 HUD 控件类（BP_PlayerController 中配置；未配置时联机对局无状态 HUD，仅警告一次） */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UCMatchOverlayWidget> MatchOverlayWidgetClass;

	/** MatchOverlayWidgetClass 未配置时的警告只打一次（TryEnsureMatchOverlay 在 Tick 中反复尝试） */
	UPROPERTY(Transient)
	bool bMatchOverlayClassWarned{false};

	/** 当前打开的暂停菜单；按钮/重按关闭后残留在viewport外，以 IsInViewport 判断打开态 */
	UPROPERTY()
	TObjectPtr<UCPauseMenuWidget> PauseMenuWidget;

protected:
	void BeginPlay() override;
	void Tick(float DeltaTime) override;
	void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void SetupInputComponent() override;
	bool InputKey(const FInputKeyEventArgs& Params) override;

	// 每端只在本地控制器的旁观状态边沿更新专用键位。
	void BeginSpectatingState() override;
	void EndSpectatingState() override;

	/** 暂停键（Esc）：未打开时呼出暂停菜单；已打开时再按一次恢复游戏 */
	void HandlePauseInput();

public:
	/** 死亡 UI 的 [进入旁观] 按钮：客户端请求服务器开始旁观。服务器校验：已带 Status.Dead 标签的玩家才允许（未倒下/已在旁观则拒绝或忽略） */
	UFUNCTION(Server, Reliable)
	void ServerEnterSpectate();

	/** 结果页 [重开] 按钮：客户端上报重开意愿。服务器校验结果阶段后登记进 GameState，
	 *  全员确认时由 GameMode 发起 ServerTravel 重开（双方确认重开流程的客户端入口） */
	UFUNCTION(Server, Reliable)
	void ServerRequestRematch();

	/** 跳过 Boss 入场 CG：任一玩家发起，服务器结束演出并开始战斗。 */
	UFUNCTION(Server, Reliable)
	void ServerSkipBossIntro();

	/** 服务器 → 本端：旁观起始位置（尸体位置）与朝向。SpawnSpectatorPawn 读的是本端 SpawnLocation（引擎不复制），
	 *  不同步的话客户端旁观 Pawn 会生在初始出生点而不是死亡位置 */
	UFUNCTION(Client, Reliable)
	void ClientEnterSpectateAt(FVector_NetQuantize100 SpawnLoc, FRotator SpawnRot);

private:
	/** 联机对局的极简状态 HUD：等 ACGameState 同步就绪后创建一次（仅联机对局，单机不创建） */
	void TryEnsureMatchOverlay();

	/** 绑定 ACGameState 阶段广播（GS 可能晚于本 PC 复制到位，Tick 内重试；仅本地控制器） */
	void TryBindMatchPhaseListener();

	/** 阶段变化：进入 BossIntro 锁输入并播本地入场 CG 序列，离开恢复（各端各自由本地 PC 执行） */
	UFUNCTION()
	void HandleMatchPhaseChanged(EMatchPhase NewPhase);

	/** Boss 入场 CG 的进入/退出（幂等：本端本地关卡序列播放（相机轨道接管视角）+ 移动/视角输入锁） */
	void SetBossIntroViewing(bool bActive);
	void SetBossIntroHUDHidden(bool bHideHUD);
	void SetBossIntroSkipHintVisible(bool bVisible);

	TMap<TWeakObjectPtr<UUserWidget>, ESlateVisibility> HUDVisibilityBeforeIntro;
	TWeakPtr<SWidget> BossIntroWorldHUDLayer;
	ESlateVisibility WorldHUDVisibilityBeforeIntro = ESlateVisibility::Visible;
	bool bBossIntroHUDHidden = false;

	TSharedPtr<SWidget> BossIntroSkipHint;
	bool bBossIntroSkipRequested = false;

	/** CG 阶段广播绑定标志 */
	bool bMatchPhaseListenerBound = false;

	/** CG 视角激活态：防重复进入/退出（SetViewTarget 与输入忽略位为幂等敏感操作） */
	bool bBossIntroViewing = false;

	/** CG 期间本端本地序列播放 Actor（相机轨道驱动 ViewTarget，无复制负担，阶段退出/控制器销毁时回收） */
	UPROPERTY(Transient)
	TObjectPtr<ALevelSequenceActor> BossIntroSequenceActor;

	/** 联机对局的旁观者 Pawn 类（在 BP_PlayerController 中配置为 BP_SpectatorPawn；未配置时 GameMode 保持 C++ 兜底类，缺 IA 配置会导致旁观无法移动/转视角） */
	UPROPERTY(EditDefaultsOnly, Category = "Spectating")
	TSubclassOf<ASpectatorPawn> SpectatorPawnClass;

	/** 本地配置了 BP 旁观类时同步给对局 GameMode/GameState 的 SpectatorClass（引擎生成旁观 Pawn 读 GameState 的那份，漏改会导致旁观 Pawn 缺 IA 配置无法移动） */
	void ApplySpectatorPawnClass();

	void SetSpectatorMappingContextsActive(bool bActive);
};
