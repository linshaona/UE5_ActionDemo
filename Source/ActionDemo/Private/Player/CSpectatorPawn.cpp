// make by linshao

#include "Player/CSpectatorPawn.h"

#include "Components/SphereComponent.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"

ACSpectatorPawn::ACSpectatorPawn(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 禁用引擎默认旧式轴绑定（本项目纯 Enhanced Input，默认绑定无人触发只会徒增噪音）
	bAddDefaultMovementBindings = false;

	// 旁观者不参与碰撞：不挡子弹、不触发 AI 感知（移动不需要碰撞体）
	GetCollisionComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 自由飞行手感：高极速 + 快加速快减速
	if (UFloatingPawnMovement* FlyMovement = Cast<UFloatingPawnMovement>(MovementComponent))
	{
		FlyMovement->MaxSpeed = 3000.0f;
		FlyMovement->Acceleration = 8192.0f;
		FlyMovement->Deceleration = 8192.0f;
	}
}

void ACSpectatorPawn::SetupPlayerInputComponent(UInputComponent* InPlayerInputComponent)
{
	Super::SetupPlayerInputComponent(InPlayerInputComponent);

	UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InPlayerInputComponent);
	if (!EnhancedInputComponent)
	{
		UE_LOG(LogTemp, Error, TEXT("[CSpectatorPawn] 输入组件不是 EnhancedInputComponent，旁观无法接收输入"));
		return;
	}

	// IA 资产在 BP_SpectatorPawn 默认值中配置；缺哪项警告哪项，其余功能不受影响
	if (MoveAction)
	{
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ACSpectatorPawn::HandleMove);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[CSpectatorPawn] 未配置 MoveAction（建议 IA_Move），旁观无法移动"));
	}

	if (MouseLookAction)
	{
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ACSpectatorPawn::HandleMouseLook);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[CSpectatorPawn] 未配置 MouseLookAction（建议 IA_MouseLook），旁观鼠标视角不可用"));
	}

	if (LookAction)
	{
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ACSpectatorPawn::HandleGamepadLook);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[CSpectatorPawn] 未配置 LookAction（建议 IA_Look），旁观手柄视角不可用"));
	}

	if (FlyUpAction)
	{
		EnhancedInputComponent->BindAction(FlyUpAction, ETriggerEvent::Triggered, this, &ACSpectatorPawn::HandleFlyUp);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[CSpectatorPawn] 未配置 FlyUpAction（IA_FlyUp），旁观无法上升"));
	}

	if (FlyDownAction)
	{
		EnhancedInputComponent->BindAction(FlyDownAction, ETriggerEvent::Triggered, this, &ACSpectatorPawn::HandleFlyDown);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[CSpectatorPawn] 未配置 FlyDownAction（IA_FlyDown），旁观无法下降"));
	}
}

void ACSpectatorPawn::HandleMove(const FInputActionValue& Value)
{
	// 沿控制旋转的前/右方向移动：视角朝哪飞哪（含俯仰，自由飞行手感）
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotator ViewRotation = GetViewRotation();
	const FVector ForwardDir = ViewRotation.Vector();
	const FVector RightDir = FRotationMatrix(ViewRotation).GetScaledAxis(EAxis::Y);

	AddMovementInput(ForwardDir, Axis.Y);
	AddMovementInput(RightDir, Axis.X);
}

void ACSpectatorPawn::HandleMouseLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void ACSpectatorPawn::HandleGamepadLook(const FInputActionValue& Value)
{
	// 手柄按速率转视角（BaseTurnRate/BaseLookUpRate 为 ADefaultPawn 每秒度数）
	const FVector2D Axis = Value.Get<FVector2D>();
	const float DeltaTime = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.0f;
	AddControllerYawInput(Axis.X * BaseTurnRate * DeltaTime);
	AddControllerPitchInput(Axis.Y * BaseLookUpRate * DeltaTime);
}

void ACSpectatorPawn::HandleFlyUp(const FInputActionValue& Value)
{
	// 世界坐标垂直升降：不随俯仰变化，方便观察战场
	AddMovementInput(FVector::UpVector, 1.0f);
}

void ACSpectatorPawn::HandleFlyDown(const FInputActionValue& Value)
{
	AddMovementInput(FVector::UpVector, -1.0f);
}
