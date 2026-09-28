// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "CKnockdownRecover.generated.h"

/**
 * 破韧倒地恢复 GE (Instant)：Additive 修正 Poise，增量经 SetByCaller(CTags.Data.Poise.Recover) 注入。
 * GA_PoiseBreak 在起身时机注入 MaxPoise——当前韧性非负，加上 Max 后由属性集
 * PreAttributeChange 的 [0, MaxPoise] 钳制恰好回到满值。
 * 复位必须经 GE：直接 SetNumericAttributeBase 只改服务端本地，客户端韧性变化收不到
 */
UCLASS()
class ACTIONDEMO_API UCKnockdownRecover : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UCKnockdownRecover(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
