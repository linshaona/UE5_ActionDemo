// make by linshao

#include "Enemy/BTService/CBTService_FaceTarget.h"
#include "Enemy/BTService/CBTService_LockedTarget.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"

UCBTService_FaceTarget::UCBTService_FaceTarget()
{
	NodeName = TEXT("Face Target");

	// 对峙面向必须逐帧插值：Interval=0（+RandomDeviation=0）时 ScheduleNextTick 恒 ≤0，
	// 引擎每帧重入 WrappedTickNode（引擎语义实测：bTickIntervals=true 下剩余时间 ≤0 即 tick）
	bNotifyBecomeRelevant = true;
	bNotifyCeaseRelevant = true;
	bNotifyTick = true;
	Interval = 0.0f;
	RandomDeviation = 0.0f;

	// 键限定类型：编辑器下拉只列对应类型键，防选错类型静默失效
	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_FaceTarget, TargetActorKey), AActor::StaticClass());
}

uint16 UCBTService_FaceTarget::GetInstanceMemorySize() const
{
	return sizeof(FBTFaceTargetMemory);
}

void UCBTService_FaceTarget::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);

	FBTFaceTargetMemory* Memory = CastInstanceNodeMemory<FBTFaceTargetMemory>(NodeMemory);
	Memory->bSavedOrientToMovement = false;
	Memory->bSavedOrientValue = false;

	ACharacter* ControlledCharacter = OwnerComp.GetAIOwner() ? Cast<ACharacter>(OwnerComp.GetAIOwner()->GetPawn()) : nullptr;
	UCharacterMovementComponent* MoveComp = ControlledCharacter ? ControlledCharacter->GetCharacterMovement() : nullptr;
	if (MoveComp)
	{
		// 接管朝向：移动不再带旋转（横移切线方向），yaw 由 TickNode 转向目标
		Memory->bSavedOrientToMovement = true;
		Memory->bSavedOrientValue = MoveComp->bOrientRotationToMovement;
		MoveComp->bOrientRotationToMovement = false;
	}
}

void UCBTService_FaceTarget::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
	if (!UCBTService_LockedTarget::IsTurnTaskControllingFacing(OwnerComp))
	{
		FaceTarget(OwnerComp, DeltaSeconds);
	}
}

void UCBTService_FaceTarget::OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	FBTFaceTargetMemory* Memory = CastInstanceNodeMemory<FBTFaceTargetMemory>(NodeMemory);
	if (Memory->bSavedOrientToMovement)
	{
		ACharacter* ControlledCharacter = OwnerComp.GetAIOwner() ? Cast<ACharacter>(OwnerComp.GetAIOwner()->GetPawn()) : nullptr;
		UCharacterMovementComponent* MoveComp = ControlledCharacter ? ControlledCharacter->GetCharacterMovement() : nullptr;
		if (MoveComp)
		{
			// 恢复进入前配置：其余分支回到"朝向跟随移动方向"的历史行为
			MoveComp->bOrientRotationToMovement = Memory->bSavedOrientValue;
		}
		Memory->bSavedOrientToMovement = false;
	}
	Super::OnCeaseRelevant(OwnerComp, NodeMemory);
}

void UCBTService_FaceTarget::FaceTarget(UBehaviorTreeComponent& OwnerComp, float DeltaSeconds)
{
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	APawn* ControlledPawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
	if (!Blackboard || !ControlledPawn)
	{
		return;
	}

	if (bOnlyRotateWhenMoving && ControlledPawn->GetVelocity().Size2D() < 10.0f)
	{
		return;
	}

	const AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetActorKey.SelectedKeyName));
	if (!Target)
	{
		UE_LOG(LogTemp, Warning, TEXT("[FaceTarget] NoTarget（黑板键空，yaw 冻结）"));
		return; // 无目标：保持当前朝向（外层距离装饰器/目标更新服务会停掉本分支）
	}

	// 目标方向 2D；与目标水平重叠时无从转向，保持当前朝向
	const FVector ToTarget = Target->GetActorLocation() - ControlledPawn->GetActorLocation();
	const FVector ToTarget2D = ToTarget.GetSafeNormal2D();
	if (ToTarget2D.IsNearlyZero())
	{
		return;
	}

	// 恒定角速度逼近目标 yaw：帧率无关；RInterpConstantTo 处理 yaw ±180° 环绕
	// （FInterpConstantTo 线性插值会绕远路），目标 pitch/roll 取当前值即只转 yaw 平面
	const FRotator CurrentRot = ControlledPawn->GetActorRotation();
	const float TargetYaw = ToTarget2D.Rotation().Yaw;
	const FRotator NewRot = FMath::RInterpConstantTo(
		CurrentRot, FRotator(CurrentRot.Pitch, TargetYaw, CurrentRot.Roll), DeltaSeconds, FaceTurnRate);
	ControlledPawn->SetActorRotation(NewRot);

	// [FaceTarget-DBG] 临时排查日志：定位后删除
	UE_LOG(LogTemp, Log, TEXT("[FaceTarget] %s yaw=%.0f -> targetYaw=%.0f (目标=%s, dt=%.3f)"),
		*ControlledPawn->GetName(), CurrentRot.Yaw, TargetYaw, *Target->GetName(), DeltaSeconds);
}
