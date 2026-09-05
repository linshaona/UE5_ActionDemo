// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SpectatorPawn.h"
#include "CSpectatorPawn.generated.h"

class UInputAction;
struct FInputActionValue;

/**
 * 联机旁观者 Pawn（UE 原生 ASpectatorPawn 体系的 EI 适配版）
 *
 * ASpectatorPawn 默认走旧式轴绑定（bAddDefaultMovementBindings），本项目纯 Enhanced Input，
 * 必须在子类里用 EI 重新绑定，否则旁观时飞不动。
 *
 * IA 资产不在 C++ 指定路径，统一在蓝图中配置：创建 BP_SpectatorPawn（本类的 BP 子类），
 * 在默认值里指定各 InputAction，并在 BP_PlayerController 的 SpectatorPawnClass 里填 BP_SpectatorPawn
 * （未配置时回落 C++ 本类，并在绑定输入时逐项 Warning 提示缺失）：
 *  - 移动/视角沿用玩家现有的 IA_Move / IA_MouseLook / IA_Look 资产（这些 IMC 已在本地玩家子系统常驻，
 *    旁观期间映射继续生效；旧 pawn 已 unpossess，同一按键不会再触发角色逻辑，无冲突）
 *  - 飞行上升/下降使用新 IA（IA_FlyUp / IA_FlyDown，资产在编辑器中创建并绑进键盘 IMC）
 *
 * 视角渲染依赖 APawn 的控制旋转（GetActorEyesViewPoint），无需相机组件。
 */
UCLASS()
class ACTIONDEMO_API ACSpectatorPawn : public ASpectatorPawn
{
	GENERATED_BODY()

public:
	ACSpectatorPawn(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void SetupPlayerInputComponent(UInputComponent* InPlayerInputComponent) override;

	// ---- 输入资产（在 BP_SpectatorPawn 的默认值中配置） ----

	/** 平面移动（WASD/手柄），建议填 IA_Move */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	/** 鼠标视角，建议填 IA_MouseLook */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MouseLookAction;

	/** 手柄视角，建议填 IA_Look */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	/** 飞行上升（IA_FlyUp） */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> FlyUpAction;

	/** 飞行下降（IA_FlyDown） */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> FlyDownAction;

private:
	// ---- EI 处理函数 ----
	void HandleMove(const FInputActionValue& Value);
	void HandleMouseLook(const FInputActionValue& Value);
	void HandleGamepadLook(const FInputActionValue& Value);
	void HandleFlyUp(const FInputActionValue& Value);
	void HandleFlyDown(const FInputActionValue& Value);
};
