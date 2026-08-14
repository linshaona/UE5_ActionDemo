// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "Utils/UCustomCollisionTrace.h"


#include "CLockedTargetComponent.generated.h"


// Struct to store candidate target info
struct FTargetCandidate
{
	AActor* Actor;
	float TotalScore; // 以屏幕中心为标准，靠近中心的分数越低，筛选最优目标
	FVector2D ScreenPosition; //在屏幕的位置
 
	FTargetCandidate(AActor* InActor, float InScore, FVector2D InScreenPos)
		: Actor(InActor), TotalScore(InScore), ScreenPosition(InScreenPos) {}
 
	// 重载小于运算符，用于排序
	bool operator<(const FTargetCandidate& Other) const
	{
		return TotalScore < Other.TotalScore;
	}
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UCLockedTargetComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UCLockedTargetComponent();

	
protected:
	// Called when the game starts
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
							   FActorComponentTickFunction* ThisTickFunction) override;
	
protected:
	UPROPERTY()
	TObjectPtr<ACharacter>OwnerCharacter;
	//UPROPERTY()
	//TObjectPtr<APlayerController>PlayerController;
	UPROPERTY(EditAnywhere)
	FName EnemyTag = TEXT("Enemy");
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<AActor> CurTargetActor;
	
	bool bIsLocked{false};
	UPROPERTY()
	TObjectPtr<AActor> CurLockedTarget;
	
	UPROPERTY(EditAnywhere)
	float LockedSearchRadius{3000.0f};
	
	UPROPERTY(EditAnywhere)
	float TurnInterpSpeed {15.0f};
	
	UPROPERTY(EditAnywhere)
	float LockedPitchOffset {-20.0f};
	//UPROPERTY(EditAnywhere)
	//FVector LockedTargetOffset{0.0f,0.0f,30.0f};//距离物体的一个锁定点

public:
	UFUNCTION(BlueprintCallable, Category="Locked")
	/**
	 * @brief 通过sphere检测一定半径内的actor,计算候选目标的最终锁定评分
	 * @param OwningPlayer 拥有者玩家
	 * @param SearchRadius 搜索半径
	 * @param ScreenCenterWeight 屏幕中心权重
	 * @return 候选目标
	 */
	AActor* FindBestScreenTarget(AActor* OwningPlayer, float SearchRadius, float ScreenCenterWeight = 0.6f);
	
	UFUNCTION(BlueprintCallable, Category="Locked")
	void HandleLocked();
	
		
	UFUNCTION(BlueprintCallable, Category="Locked")
	void SetLockedMovement(const bool Value);
	
	UFUNCTION(BlueprintCallable, Category="Locked")
	void SetLockOn(const bool Value);
	
	UFUNCTION(BlueprintCallable, Category="Locked")
	void LookAtLockedTarget(float DeltaTime);

	
	UFUNCTION(BlueprintCallable, Category="Input")
	bool GetLocked() const { return bIsLocked; }
};
