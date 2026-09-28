// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "CKnockdownRecover.generated.h"

/**
 * 破韧清零 GE (Instant)：Additive 修正 Poise，增量经 SetByCaller(CTags.Data.Poise.Recover) 注入。
 * GA_PoiseBreak 在破韧激活瞬间注入 -MaxPoise——削韧累加值已饱和至 MaxPoise（钳制上限），
 * 减去 Max 后恰好清零，UI 韧性条随之立即回满；锁内削韧被 ExecCalc 跳过，起身满条重来。
 * 清零必须经 GE：直接 SetNumericAttributeBase 只改服务端本地，客户端韧性变化收不到
 */
UCLASS()
class ACTIONDEMO_API UCKnockdownRecover : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UCKnockdownRecover(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
