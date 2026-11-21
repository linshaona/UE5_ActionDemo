// Fill out your copyright notice in the Description page of Project Settings.


#include "ActionDemo/Public/Player/CPlayerController.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Character/CPlayerCharacter.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/SpectatorPawn.h"
#include "Games/CGameMode.h"
#include "InputKeyEventArgs.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieScene.h"
#include "Network/ACCoopRegion.h"
#include "Network/CGameInstance.h"
#include "Network/CGameState.h"
#include "UI/CMatchOverlayWidget.h"
#include "UI/CPauseMenuWidget.h"
#include "UI/CPlayerWidget.h"
#include "GameplayTags/Tags.h"
#include "Player/CPlayerState.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/UserWidget.h"
#include "EngineUtils.h"
#include "Slate/SGameLayerManager.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSafeZone.h"
#include "Widgets/Text/STextBlock.h"


class UEnhancedInputLocalPlayerSubsystem;

void ACPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// 本地控制器落地即恢复纯游戏输入：UI 输入态的忽略输入位挂在 GameViewportClient（属
	// GameInstance）上跨旅行存活，任何界面若在旅行前没来得及恢复，新关卡将无人复位导致输入冻结。
	// 菜单类控件随后在自身构造中重新接管 UI 输入，不受影响（主菜单地图用的是引擎默认 PC，不走本类）
	if (IsLocalController())
	{
		FInputModeGameOnly GameMode;
		SetInputMode(GameMode);
		bShowMouseCursor = false;
	}

	ApplySpectatorPawnClass();
	TryEnsureMatchOverlay();
	TryBindMatchPhaseListener();
}

void ACPlayerController::ApplySpectatorPawnClass()
{
	// 旁观 Pawn 的 IA 资产配置在 BP 子类上：把本地配置的类同步给 GameMode 的 SpectatorClass
	//（仅服务器端 GameMode 存在需要它；未配置则保持 CMatchGameMode 的 C++ 兜底类）
	if (!HasAuthority() || !SpectatorPawnClass)
	{
		return;
	}

	if (AGameModeBase* GM = GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr)
	{
		GM->SpectatorClass = SpectatorPawnClass;
	}

	// 引擎生成本地旁观 Pawn（APlayerController::SpawnSpectatorPawn）读的是 GameState->SpectatorClass，
	// 该值在 GameMode::InitGameState 时从 GameMode 一次性拷贝，早于任何控制器出生——只改 GameMode 不生效。
	// GameState 的该属性带复制（OnRep→ReceivedSpectatorClass 会让已旁观玩家重新生成），客户端同步拿到 BP 类
	if (AGameStateBase* GS = GetWorld()->GetGameState<AGameStateBase>())
	{
		GS->SpectatorClass = SpectatorPawnClass;
		UE_LOG(LogTemp, Display, TEXT("[Spectate] GameMode/GameState SpectatorClass 已替换为 %s"), *SpectatorPawnClass->GetName());
	}
}

void ACPlayerController::ServerEnterSpectate_Implementation()
{
	// 已在旁观：按钮重复点击防护
	if (IsInState(NAME_Spectating))
	{
		return;
	}

	// 只有已倒下的玩家可以进旁观（Status.Dead 挂在 PlayerState 的 ASC 上，服务器端权威校验）
	const ACPlayerState* PS = GetPlayerState<ACPlayerState>();
	const UAbilitySystemComponent* ASC = PS ? PS->GetAbilitySystemComponent() : nullptr;
	if (!ASC || !ASC->HasMatchingGameplayTag(CTags::Status::Dead))
	{
		UE_LOG(LogTemp, Warning, TEXT("[CPlayerController] 拒绝旁观请求：%s 未处于倒下状态"), *GetNameSafe(this));
		return;
	}

	// StartSpectatingOnly：unpossess 尸体布娃娃 → 引擎按 GameState.SpectatorClass（BeginPlay 已同步为 BP_SpectatorPawn）
	// 在当前镜头位置生成旁观 Pawn 并 possess
	const FVector CorpseLocation = GetPawn() ? GetPawn()->GetActorLocation() : GetSpawnLocation();
	const FRotator ViewRotation = GetControlRotation();
	StartSpectatingOnly();

	// StartSpectatingOnly 只改服务器本地状态（AActor 的 StateName 不复制），不通知客户端：
	// 不补 ClientGotoState 的话，房主能正常旁观而客户端永远停在 Playing 状态、没有旁观 Pawn 可控（不能移动/转视角）。
	// 客户端收到后走同一套 BeginSpectatingState，用复制到本地的 GameState.SpectatorClass 生成本地旁观 Pawn
	//（SpawnSpectatorPawn 内部 SetReplicates(false)，每端各一份）；房主端该 RPC 在本地直接执行，幂等无害
	ClientGotoState(NAME_Spectating);

	// 旁观起始位置同步：客户端生成旁观 Pawn 读的是本地 SpawnLocation（引擎不复制，停留为初始出生点），
	// 不同步的话客户端旁观会从开图出生点开始而不是死亡尸体位置。先于 ClientGotoState 调用（同通道有序）
	ClientEnterSpectateAt(CorpseLocation, ViewRotation);

	UE_LOG(LogTemp, Display, TEXT("[Match] 玩家 %s 进入旁观（起始 %s）"), *GetNameSafe(this), *CorpseLocation.ToString());
}

void ACPlayerController::ServerRequestRematch_Implementation()
{
	// 双方确认重开流程：服务器校验结果阶段后登记（阶段/重复确认校验在 ACGameState::AddRematchConfirmation 内）；
	// 监听服务器上房主调用此 RPC 会在本地直接执行，两端路径对称
	ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	if (MatchGS && MatchGS->GetMatchPhase() == EMatchPhase::PvpFinished)
	{
		MatchGS->AddRematchConfirmation(PlayerState);
	}
}

void ACPlayerController::ServerSkipBossIntro_Implementation()
{
	// 跳过校验在 GameMode 内（仅 BossIntro 阶段生效，幂等）；监听服务器房主路径对称
	if (ACGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ACGameMode>() : nullptr)
	{
		GM->SkipBossIntro();
	}
}

void ACPlayerController::ClientEnterSpectateAt_Implementation(FVector_NetQuantize100 SpawnLoc, FRotator SpawnRot)
{
	// 供 SpawnSpectatorPawn 取位（GetSpawnLocation 读该成员），并把视角朝向对齐死者
	SetSpawnLocation(SpawnLoc);
	SetControlRotation(SpawnRot);

	// 若状态切换先于本 RPC 生效（乱序兜底）：把已生成的旁观 Pawn 挪到位
	if (IsInState(NAME_Spectating))
	{
		if (ASpectatorPawn* Spectator = GetSpectatorPawn())
		{
			Spectator->TeleportTo(SpawnLoc, SpawnRot, false, true);
		}
	}
}

void ACPlayerController::BeginSpectatingState()
{
	Super::BeginSpectatingState();
	SetSpectatorMappingContextsActive(true);
}

void ACPlayerController::EndSpectatingState()
{
	SetSpectatorMappingContextsActive(false);
	Super::EndSpectatingState();
}

void ACPlayerController::SetSpectatorMappingContextsActive(bool bActive)
{
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!InputSubsystem)
	{
		return;
	}

	// 旁观升降覆盖常规映射中占用同一按键的动作，普通移动/视角仍由常规映射提供。
	constexpr int32 SpectatorMappingPriority = 1;
	for (const UInputMappingContext* Context : SpectatorMappingContexts)
	{
		if (!Context)
		{
			continue;
		}

		if (bActive)
		{
			InputSubsystem->AddMappingContext(Context, SpectatorMappingPriority);
		}
		else
		{
			InputSubsystem->RemoveMappingContext(Context);
		}
	}
}

void ACPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 客户端进图时 ACGameState 可能尚未复制到位，持续尝试直到对局 HUD 创建完成
	TryEnsureMatchOverlay();
	// 阶段广播同理：GS 复制到位前无法绑定（Boss 入场 CG 的视角/输入锁依赖该广播）
	TryBindMatchPhaseListener();
	if (bBossIntroHUDHidden)
	{
		// 客户端的 Pawn HUD 和头顶控件层都可能在 BossIntro 阶段开始后才创建。
		SetBossIntroHUDHidden(true);
	}
}

void ACPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetBossIntroSkipHintVisible(false);
	SetBossIntroHUDHidden(false);
	if (IsInState(NAME_Spectating))
	{
		SetSpectatorMappingContextsActive(false);
	}

	// CG 序列播放 Actor 是本端临时对象：控制器销毁（断线/旅行）时兜底回收，防止残留空镜头
	if (IsValid(BossIntroSequenceActor))
	{
		BossIntroSequenceActor->Destroy();
		BossIntroSequenceActor = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void ACPlayerController::TryBindMatchPhaseListener()
{
	// 视角与输入锁只对本端本地控制器有意义（远端 PC 的 ViewTarget/输入在各自机器上由本地 PC 管）
	if (!IsLocalController() || bMatchPhaseListenerBound)
	{
		return;
	}

	ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	if (!MatchGS)
	{
		return;
	}

	bMatchPhaseListenerBound = true;
	MatchGS->OnMatchPhaseChanged.AddDynamic(this, &ACPlayerController::HandleMatchPhaseChanged);

	// 补偿：绑定前已处于 CG 阶段（加载慢/中途加入的客户端）立即应用，防止漏锁
	HandleMatchPhaseChanged(MatchGS->GetMatchPhase());
}

void ACPlayerController::HandleMatchPhaseChanged(EMatchPhase NewPhase)
{
	const bool bBossIntro = NewPhase == EMatchPhase::BossIntro;
	bBossIntroSkipRequested = false;
	SetBossIntroViewing(bBossIntro);
	SetBossIntroHUDHidden(bBossIntro);
	SetBossIntroSkipHintVisible(bBossIntro);

	if (UCGameInstance* GI = GetGameInstance<UCGameInstance>())
	{
		GI->UpdateBGMForMatchPhase(NewPhase);
	}
}

void ACPlayerController::SetBossIntroHUDHidden(bool bHideHUD)
{
	if (!bHideHUD && !bBossIntroHUDHidden)
	{
		return;
	}
	bBossIntroHUDHidden = bHideHUD;

	if (!bHideHUD)
	{
		for (const auto& Entry : HUDVisibilityBeforeIntro)
		{
			if (UUserWidget* Widget = Entry.Key.Get())
			{
				Widget->SetVisibility(Entry.Value);
			}
		}
		HUDVisibilityBeforeIntro.Reset();

		if (const TSharedPtr<SWidget> Layer = BossIntroWorldHUDLayer.Pin())
		{
			Layer->SetVisibility(UWidget::ConvertSerializedVisibilityToRuntime(WorldHUDVisibilityBeforeIntro));
		}
		BossIntroWorldHUDLayer.Reset();
		return;
	}

	const auto HideHUD = [this](UUserWidget* Widget)
	{
		if (IsValid(Widget) && Widget->GetVisibility() != ESlateVisibility::Hidden)
		{
			HUDVisibilityBeforeIntro.FindOrAdd(Widget) = Widget->GetVisibility();
			Widget->SetVisibility(ESlateVisibility::Hidden);
		}
	};
	if (const ACPlayerCharacter* PlayerCharacter = GetPawn<ACPlayerCharacter>())
	{
		HideHUD(PlayerCharacter->GetPlayerWidget());
	}
	HideHUD(MatchOverlayWidget);

	// 名牌、敌人血条和锁定标记共用 UWidgetComponent 的默认屏幕层。
	if (ULocalPlayer* LocalPlayer = GetLocalPlayer(); LocalPlayer && LocalPlayer->ViewportClient && !BossIntroWorldHUDLayer.IsValid())
	{
		if (const TSharedPtr<IGameLayerManager> LayerManager = LocalPlayer->ViewportClient->GetGameLayerManager())
		{
			static const FName ScreenLayerName(TEXT("WidgetComponentScreenLayer"));
			if (const TSharedPtr<IGameLayer> Layer = LayerManager->FindLayerForPlayer(LocalPlayer, ScreenLayerName))
			{
				const TSharedRef<SWidget> LayerWidget = Layer->AsWidget();
				WorldHUDVisibilityBeforeIntro = UWidget::ConvertRuntimeToSerializedVisibility(LayerWidget->GetVisibility());
				LayerWidget->SetVisibility(EVisibility::Hidden);
				BossIntroWorldHUDLayer = LayerWidget;
			}
		}
	}
}

void ACPlayerController::SetBossIntroSkipHintVisible(bool bVisible)
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UGameViewportClient* Viewport = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
	if (!bVisible)
	{
		if (Viewport && BossIntroSkipHint)
		{
			Viewport->RemoveViewportWidgetForPlayer(LocalPlayer, BossIntroSkipHint.ToSharedRef());
		}
		BossIntroSkipHint.Reset();
		return;
	}
	if (!Viewport || BossIntroSkipHint)
	{
		return;
	}

	// A separate player layer stays available in both Single and Coop.
	BossIntroSkipHint = SNew(SSafeZone)
		.Visibility(EVisibility::HitTestInvisible)
		.IsTitleSafe(true)
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(28.0f))
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
			.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f))
			.Padding(FMargin(14.0f, 8.0f))
			[
				SNew(STextBlock)
				.Text(NSLOCTEXT("BossIntro", "SkipHint", "按空格或手柄 A（×）跳过演出"))
				.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 18))
				.ColorAndOpacity(FSlateColor(FLinearColor::White))
			]
		];
	Viewport->AddViewportWidgetForPlayer(LocalPlayer, BossIntroSkipHint.ToSharedRef(), 15);
}

bool ACPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	const bool bIsSkipKey = Params.Key == EKeys::SpaceBar || Params.Key == EKeys::Gamepad_FaceButton_Bottom;
	if (bIsSkipKey && Params.Event == IE_Pressed && IsLocalController()
		&& (!IsValid(PauseMenuWidget) || !PauseMenuWidget->IsInViewport()))
	{
		const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
		if (MatchGS && MatchGS->GetMatchPhase() == EMatchPhase::BossIntro)
		{
			if (!bBossIntroSkipRequested)
			{
				bBossIntroSkipRequested = true;
				SetBossIntroSkipHintVisible(false);
				ServerSkipBossIntro();
			}
			return true;
		}
	}
	return Super::InputKey(Params);
}

void ACPlayerController::SetBossIntroViewing(const bool bActive)
{
	// 幂等守卫：阶段广播、绑定补偿、死亡收口等多路径触发，只按状态边沿执行一次
	if (bActive == bBossIntroViewing)
	{
		return;
	}

	// 退出：停掉本地序列播放，恢复玩家输入与视角（先切回再销毁，防止黑屏帧）
	if (!bActive)
	{
		bBossIntroViewing = false;
		SetIgnoreMoveInput(false);
		SetIgnoreLookInput(false);

		if (IsValid(BossIntroSequenceActor))
		{
			// 序列相机可能正被 ViewTarget 引用：先切回玩家（0.4s 混合）再停播销毁
			AActor* RestoreTarget = GetPawn() ? GetPawn() : static_cast<AActor*>(this);
			FViewTargetTransitionParams Blend;
			Blend.BlendTime = 0.4f;
			SetViewTarget(RestoreTarget, Blend);

			if (ULevelSequencePlayer* SequencePlayer = BossIntroSequenceActor->GetSequencePlayer())
			{
				SequencePlayer->Stop();
			}
			BossIntroSequenceActor->Destroy();
			BossIntroSequenceActor = nullptr;
		}
		UE_LOG(LogTemp, Display, TEXT("[BossIntro] 视角与输入已恢复"));
		return;
	}

	// 进入：区域未配入场序列（纯小怪区/序列为空）时不播 CG，阶段推进仍由服务器计时兜底
	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	if (!MatchGS)
	{
		return;
	}

	// 各端按复制区域索引反查本地区域 Actor 取序列（区域 Actor 在 persistent 关卡，各端都有）
	ACCoopRegion* Region = nullptr;
	for (TActorIterator<ACCoopRegion> It(GetWorld()); It; ++It)
	{
		if (It->GetRegionIndex() == MatchGS->GetReplicatedRegionIndex())
		{
			Region = *It;
			break;
		}
	}

	ULevelSequence* IntroSequence = Region ? Region->GetIntroSequence() : nullptr;
	if (!IntroSequence || !IntroSequence->GetMovieScene())
	{
		return;
	}

	bBossIntroViewing = true;
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);

	// 本端本地创建序列播放器：相机轨道的 Camera Cut 自动接管 ViewTarget（无复制负担，退出即销毁）。
	// 区域子关卡经 ULevelStreamingDynamic 按 Region_N 重命名加载，须在 Play() 前通过
	// SetSourceActorContext 指明流送子关卡的 StreamingWorld 与原资产路径，子关卡内 Boss Possessable
	// 才能由引擎定位器正确解析；主关卡相机因资产路径不同仍走主关卡解析，互不干扰
	if (GetWorld())
	{
		FMovieSceneSequencePlaybackSettings Settings;
		Settings.bAutoPlay = false;
		ALevelSequenceActor* SequenceActor = nullptr;
		ULevelSequencePlayer* SequencePlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(
			GetWorld(), IntroSequence, Settings, /*OutLevelSequenceActor=*/SequenceActor);
		BossIntroSequenceActor = SequenceActor;
		if (SequencePlayer && BossIntroSequenceActor)
		{
			const int32 RegionIndex = MatchGS->GetReplicatedRegionIndex();
			if (UWorld* StreamingWorld = MatchGS->GetRegionStreamingWorld(RegionIndex))
			{
				const FSoftObjectPath RegionLevelPath = Region->GetRegionLevel().ToSoftObjectPath();
				const FString CleanPackageName = UWorld::RemovePIEPrefix(RegionLevelPath.GetLongPackageName());
				const FName AssetName = RegionLevelPath.GetAssetFName();
				if (!CleanPackageName.IsEmpty() && !AssetName.IsNone())
				{
					SequencePlayer->SetSourceActorContext(
						StreamingWorld,
						FActorContainerID::GetMainContainerID(),
						FTopLevelAssetPath(FName(*CleanPackageName), AssetName));
				}
			}

			SequencePlayer->Play();
			UE_LOG(LogTemp, Display, TEXT("[BossIntro] 播放入场 CG 序列（%s）"), *IntroSequence->GetName());
		}
	}
}

void ACPlayerController::TryEnsureMatchOverlay()
{
	if (IsValid(MatchOverlayWidget) || !IsLocalController())
	{
		return;
	}

	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;

	// 仅联机对局创建（Single 模式也挂 ACGameState，但不需要对局状态 HUD）；退出联机回单机时 HUD 随 PlayerController 生命周期结束
	if (!MatchGS || MatchGS->GetMatchMode() == EMatchMode::Single)
	{
		return;
	}

	// HUD 控件类在 BP_PlayerController 类默认值中配置（与 PauseMenuWidgetClass 同源），C++ 不指定具体控件类
	if (!MatchOverlayWidgetClass)
	{
		if (!bMatchOverlayClassWarned)
		{
			bMatchOverlayClassWarned = true;
			UE_LOG(LogTemp, Warning, TEXT("[CPlayerController] 未配置 MatchOverlayWidgetClass（UI 分类），联机对局状态 HUD 不会显示；请在 BP_PlayerController 类默认值中指定"));
		}
		return;
	}

	MatchOverlayWidget = CreateWidget<UCMatchOverlayWidget>(this, MatchOverlayWidgetClass);
	if (MatchOverlayWidget)
	{
		MatchOverlayWidget->AddToViewport(10);
	}
}

void ACPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	

	if (IsValid(InputSubsystem))
	{
		for (UInputMappingContext* Context:InputMappingContexts)
		{
			InputSubsystem->AddMappingContext(Context,0);
		}
	}
	
	UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent);
	if (!IsValid(EnhancedInputComponent)) return;

	// 暂停菜单呼出键；绑定在控制器上（死亡界面/暂停菜单均为 GameAndUI，Esc 在两者之外的任意时刻可用）
	if (PauseMenuAction)
	{
		EnhancedInputComponent->BindAction(PauseMenuAction, ETriggerEvent::Started, this, &ACPlayerController::HandlePauseInput);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[CPlayerController] 未配置 PauseMenuAction（IA_Pause），暂停菜单无法呼出"));
	}
}

void ACPlayerController::HandlePauseInput()
{
	// 已打开：再按一次恢复游戏（ResumeGame 内部解除暂停、恢复输入并移除界面）
	// 打开态用 IsInViewport 而非 IsValid 判断：按钮关闭后控件尚未 GC，IsValid 仍为真
	const bool bWidgetValid = IsValid(PauseMenuWidget);
	const bool bInViewport = bWidgetValid && PauseMenuWidget->IsInViewport();

	if (bInViewport)
	{
		PauseMenuWidget->ResumeGame();
		PauseMenuWidget = nullptr;
		return;
	}

	// 死亡时不呼出：死亡界面已捕获输入，暂停菜单叠上去还会冻结单机世界的重生倒计时
	if (const ACPlayerState* PS = GetPlayerState<ACPlayerState>())
	{
		const UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent();
		if (ASC && ASC->GetTagCount(CTags::Status::Dead) > 0)
		{
			UE_LOG(LogTemp, Display, TEXT("[CPlayerController] 玩家死亡中，忽略暂停呼出"));
			return;
		}
	}

	// 呼出暂停菜单：仅本端创建（输入绑定只在本地端触发，天然不含远程端）
	if (!PauseMenuWidgetClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CPlayerController] 未配置 PauseMenuWidgetClass（WBP_PauseMenu），无法打开暂停菜单"));
		return;
	}

	PauseMenuWidget = CreateWidget<UCPauseMenuWidget>(this, PauseMenuWidgetClass);
	if (PauseMenuWidget)
	{
		// ZOrder 高于对局 HUD（10），保证覆盖在所有界面之上
		PauseMenuWidget->AddToViewport(20);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[CPlayerController] CreateWidget(%s) 返回空，暂停菜单创建失败"), *PauseMenuWidgetClass->GetName());
	}
}

