// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CWeapon.generated.h"

UCLASS()
class ACTIONDEMO_API ACWeapon : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	ACWeapon();

	virtual void Tick(float DeltaTime) override;

	/** 切换武器材质颜色（供 GameplayCue 或外部调用，支持在蓝图中重写） */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Weapon|Visual")
	void SwitchModeColor(const int32 Mode);
	virtual void SwitchModeColor_Implementation(const int32 Mode);

protected:
	virtual void BeginPlay() override;

protected:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	TObjectPtr<USceneComponent> WeaponRootComp;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	TObjectPtr<UStaticMeshComponent> WeaponMesh;

	/** 对应各个攻击模式的材质列表，在蓝图武器中配置 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Materials")
	TArray<TObjectPtr<UMaterialInterface>> InterfaceMaterial;
};
