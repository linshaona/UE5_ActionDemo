// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Utils/CGameFunctionLibrary.h"
#include "CDebugActor.generated.h"

class ACPlayerCharacter;
class ACBaseCharacter;
class APlayerController;
class UAbilitySystemComponent;
class UCCombatComponent;
class UCLockedTargetComponent;
class UCCharacterMovementComponent;
class UCPlayerAttributeSet;
class UCBaseAttributeSet;
class ACSwrdWaveActor;

/**
 * 调试模块分类枚举（支持按键/蓝图动态切换）
 */
UENUM(BlueprintType)
enum class EDebugModuleType : uint8
{
	All				UMETA(DisplayName = "全部 (All)"),
	Movement		UMETA(DisplayName = "移动与输入 (Movement & Input)"),
	LockOn			UMETA(DisplayName = "目标锁定系统 (Lock On)"),
	GAS				UMETA(DisplayName = "GAS 属性与标签 (GAS & Attributes)"),
	Combat			UMETA(DisplayName = "战斗与连段 (Combat & Combos)"),
	MotionWarping	UMETA(DisplayName = "动作对齐与吸附 (Motion Warping & Adsorption)"),
	AttackTrace		UMETA(DisplayName = "武器攻击轨迹扫掠 (Attack Trace & Hitbox)"),
	SwordWave		UMETA(DisplayName = "剑气与弹道 (Sword Wave & Projectiles)"),
	CustomBlueprint	UMETA(DisplayName = "自定义蓝图 (Custom Blueprint)")
};

/**
 * 基础调试类，放置在关卡中或由蓝图继承 (如 BP_DebugActor)
 * 允许在蓝图 Details 面板自由勾选各个 Debug 模块开关与参数，并支持蓝图重写自定义调试事件
 */
UCLASS(Blueprintable, BlueprintType, Category = "Utils|Debug")
class ACTIONDEMO_API ACDebugActor : public AActor
{
	GENERATED_BODY()

public:
	ACDebugActor();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	virtual void Tick(float DeltaTime) override;

	// -------------------------------------------------------------
	// 全局总控与绘制设置
	// -------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Global", meta = (DisplayName = "启用调试总开关 (Enable Debug)"))
	bool bEnableDebug = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Global", meta = (DisplayName = "打印屏幕文字 (On Screen Message)"))
	bool bDrawOnScreen = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Global", meta = (DisplayName = "绘制 3D 空间调试图 (3D World Shapes)"))
	bool bDraw3DWorld = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Global", meta = (DisplayName = "仅在开发/PIE模式下运行 (Development Only)"))
	bool bDevelopmentOnly = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Global", meta = (DisplayName = "调试刷新间隔 (0=每帧, >0=定时秒数)"))
	float UpdateInterval = 0.0f;

	/** 手动指定调试的 Actor（留空则自动获取本地玩家角色） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Global", meta = (DisplayName = "指定目标角色 (Target Actor, Optional)"))
	TObjectPtr<AActor> ExplicitTargetActor;

	// -------------------------------------------------------------
	// 模块开关 (可由蓝图勾选或通过按键/函数动态控制)
	// -------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Modules", meta = (DisplayName = "1. 移动与输入调试 (Movement)"))
	bool bDebugMovement = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Modules", meta = (DisplayName = "2. 目标锁定系统调试 (Lock On)"))
	bool bDebugLockOn = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Modules", meta = (DisplayName = "3. GAS 属性与标签调试 (GAS & Attributes)"))
	bool bDebugGAS = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Modules", meta = (DisplayName = "4. 战斗与连段调试 (Combat & Combos)"))
	bool bDebugCombat = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Modules", meta = (DisplayName = "5. 动作对齐与吸附锁定调试 (Motion Warping & Adsorption)"))
	bool bDebugMotionWarping = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Modules", meta = (DisplayName = "6. 武器攻击扫掠轨迹调试 (Attack Trace)"))
	bool bDebugAttackTrace = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Modules", meta = (DisplayName = "7. 剑气与弹道调试 (Sword Wave)"))
	bool bDebugSwordWave = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Modules", meta = (DisplayName = "8. 蓝图自定义调试事件 (Blueprint Custom Event)"))
	bool bDebugCustomBlueprint = true;

	// -------------------------------------------------------------
	// 2. 目标锁定细分调试配置 (Target Lock-On Debug Config)
	// -------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|LockOn", meta = (DisplayName = "绘制锁定搜索范围地面圈 (Draw Search Radius)"))
	bool bDrawLockOnSearchRadius = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|LockOn", meta = (DisplayName = "锁定搜索范围地面圈颜色"))
	FColor LockOnSearchCircleColor = FColor(255, 165, 0, 150); // 橙色半透明

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|LockOn", meta = (DisplayName = "高亮视野内候选敌人 (Draw Target Candidates)"))
	bool bDrawLockOnCandidates = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|LockOn", meta = (DisplayName = "候选敌人标记颜色"))
	FColor LockOnCandidateColor = FColor::Yellow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|LockOn", meta = (DisplayName = "锁定目标高亮与连线颜色"))
	FColor LockOnTargetColor = FColor::Red;

	// -------------------------------------------------------------
	// 5. 战斗动作对齐与吸附突进细分配置 (Motion Warping & Combat Adsorption Config)
	// -------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|MotionWarping", meta = (DisplayName = "绘制吸附与突进检测地面圈 (Draw Combat Warp Circles)"))
	bool bDrawMotionWarpingRadius = true;

	/**
	 * 优先从「当前激活的攻击 GA」读取真实吸附参数（MaxWarpDistance / 身前偏移）来画圈，
	 * 而不是用下面这几个自存字段。关闭、或当前没有攻击 GA 激活时回退到自存字段。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|MotionWarping", meta = (DisplayName = "圈半径读取技能真实值 (Use Runtime Warp Params)"))
	bool bUseRuntimeWarpParams = true;

	/** 锁定状态：攻击有效圈（处于该距离内无需突进，仅对齐朝向）。仅为兜底显示值，运行时已无此判据 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|MotionWarping", meta = (DisplayName = "攻击有效范围圈 (Attack Range, Fallback Only)"))
	float MotionWarpingAttackRange = 150.0f;

	/** 兜底：最大允许突进距离（bUseRuntimeWarpParams 关闭或无攻击 GA 激活时使用） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|MotionWarping", meta = (DisplayName = "最大突进有效距离 (Max Warp Distance, Fallback)"))
	float MotionWarpingMaxDistance = 600.0f;

	/** 未锁定状态：周围敌人探测半径。注意：运行时未锁定走 RemoveWarpTarget（不自动索敌），此圈仅示意 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|MotionWarping", meta = (DisplayName = "未锁定敌人探测半径 (Search Radius, 仅示意)"))
	float MotionWarpingSearchRadius = 500.0f;

	/** 兜底：停在敌人身前的偏移距离 (防止贴脸穿模)。真实值见攻击 GA 的 WarpTargetOffsetDistance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|MotionWarping", meta = (DisplayName = "目标身前停顿偏移 (Target Offset Distance, Fallback)"))
	float MotionWarpingTargetOffset = 100.0f;

	/** 攻击有效圈颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|MotionWarping", meta = (DisplayName = "攻击有效圈颜色 (Attack Range Color)"))
	FColor AttackRangeCircleColor = FColor(255, 215, 0, 200); // 金黄色 (Gold)

	/** 最大突进范围地面圈颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|MotionWarping", meta = (DisplayName = "最大突进圈颜色 (Max Warp Circle Color)"))
	FColor MotionWarpingCircleColor = FColor(64, 224, 208, 200); // 绿松石色 / 青色 (Turquoise)

	/** 未锁定敌人探测圈颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|MotionWarping", meta = (DisplayName = "未锁定探测圈颜色 (Search Radius Color)"))
	FColor SearchRadiusCircleColor = FColor(147, 112, 219, 180); // 紫罗兰色 (MediumPurple)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|MotionWarping", meta = (DisplayName = "绘制理想吸附落点与突进轨迹 (Draw Warp Destination & Trail)"))
	bool bDrawWarpDestination = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|MotionWarping", meta = (DisplayName = "绘制正在生效的 Warp 目标 Transform"))
	bool bDrawActiveWarpTargets = true;

	// -------------------------------------------------------------
	// 6. 武器攻击轨迹细分调试配置 (Attack Trace Debug Config)
	// -------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|AttackTrace", meta = (DisplayName = "扫掠轨迹线条保留时长 (秒)"))
	float AttackTraceDrawDuration = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|AttackTrace", meta = (DisplayName = "扫掠轨迹线条颜色"))
	FColor AttackTraceLineColor = FColor::Yellow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|AttackTrace", meta = (DisplayName = "刀刃末端采样点球体颜色"))
	FColor AttackTraceTipColor = FColor::Red;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|AttackTrace", meta = (DisplayName = "攻击命中点球体颜色"))
	FColor AttackTraceHitColor = FColor::Green;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|AttackTrace", meta = (DisplayName = "实时绘制当前刀刃上的所有采样点"))
	bool bDrawLiveSamplePoints = true;

	// -------------------------------------------------------------
	// 7. 剑气专属细分调试配置 (Sword Wave Debug Config)
	// -------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|SwordWave", meta = (DisplayName = "追踪绘制存活剑气立方体包围盒 (Draw Flight Box)"))
	bool bDrawSwordWaveFlight = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|SwordWave", meta = (DisplayName = "剑气立方体默认半尺寸 (Extent)"))
	FVector SwordWaveDebugBoxExtent = FVector(20.0f, 110.0f, 35.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|SwordWave", meta = (DisplayName = "剑气立方体线框颜色"))
	FColor SwordWaveDebugBoxColor = FColor(0, 255, 255, 255);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|SwordWave", meta = (DisplayName = "剑气命中点球体颜色"))
	FColor SwordWaveDebugHitColor = FColor::Red;

	// -------------------------------------------------------------
	// 样式与参数配置
	// -------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Style", meta = (DisplayName = "屏幕文字基础起始 Key"))
	int32 ScreenMessageKeyOffset = 1000;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Style", meta = (DisplayName = "屏幕文字显示持续时间 (秒)"))
	float ScreenMessageDuration = 0.0f; // 0 表示每帧刷新覆盖

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Style", meta = (DisplayName = "3D 线条厚度"))
	float DebugLineThickness = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Style", meta = (DisplayName = "3D 箭头尺寸"))
	float DebugArrowSize = 15.0f;

	// -------------------------------------------------------------
	// 静态全局查询与访问方法
	// -------------------------------------------------------------
	/** 获取世界中活动的 ACDebugActor 实例 (若存在) */
	UFUNCTION(BlueprintPure, Category = "Debug|Global", meta = (WorldContext = "WorldContextObject"))
	static ACDebugActor* GetDebugActor(const UObject* WorldContextObject);

	/** 静态辅助：查询剑气调试是否已开启 */
	UFUNCTION(BlueprintPure, Category = "Debug|SwordWave", meta = (WorldContext = "WorldContextObject"))
	static bool IsSwordWaveDebugActive(const UObject* WorldContextObject);

	/** 静态辅助：查询武器攻击扫掠轨迹调试是否已开启 */
	UFUNCTION(BlueprintPure, Category = "Debug|AttackTrace", meta = (WorldContext = "WorldContextObject"))
	static bool IsAttackTraceDebugActive(const UObject* WorldContextObject);

	/** 静态辅助：获取武器攻击扫掠轨迹调试时长 */
	UFUNCTION(BlueprintPure, Category = "Debug|AttackTrace", meta = (WorldContext = "WorldContextObject"))
	static float GetAttackTraceDebugDuration(const UObject* WorldContextObject, float DefaultDuration = 1.0f);

	// -------------------------------------------------------------
	// 蓝图可重写事件 (供蓝图子类扩展专属逻辑)
	// -------------------------------------------------------------
	/**
	 * 当 Debug Tick 执行时调用，供蓝图子类绘制自定义 3D 图形或打印信息
	 * @param TargetActor 当前调试的目标角色
	 * @param DeltaTime 帧间隔时间
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Debug|Custom", meta = (DisplayName = "On Draw Custom Debug"))
	void OnDrawCustomDebug(AActor* TargetActor, float DeltaTime);

	// -------------------------------------------------------------
	// 蓝图可调用的控制与查询函数
	// -------------------------------------------------------------
	/** 一键切换某个模块的开启/关闭状态（适合在蓝图中绑定按键如 F1~F8 快速切换） */
	UFUNCTION(BlueprintCallable, Category = "Debug|Control")
	void ToggleDebugModule(EDebugModuleType ModuleType);

	/** 设置某个模块的开启状态 */
	UFUNCTION(BlueprintCallable, Category = "Debug|Control")
	void SetDebugModuleEnabled(EDebugModuleType ModuleType, bool bEnabled);

	/** 获取当前生效的调试目标角色 */
	UFUNCTION(BlueprintPure, Category = "Debug|Target")
	AActor* GetResolvedTargetActor() const;

	/** 获取当前目标角色的玩家角色对象 (若有效) */
	UFUNCTION(BlueprintPure, Category = "Debug|Target")
	ACPlayerCharacter* GetTargetPlayerCharacter() const;

	/** 获取当前目标角色的 ASC 组件 */
	UFUNCTION(BlueprintPure, Category = "Debug|Target")
	UAbilitySystemComponent* GetTargetASC() const;

	/** 获取当前目标角色的战斗组件 */
	UFUNCTION(BlueprintPure, Category = "Debug|Target")
	UCCombatComponent* GetTargetCombatComponent() const;

	/** 获取当前目标角色的锁定组件 */
	UFUNCTION(BlueprintPure, Category = "Debug|Target")
	UCLockedTargetComponent* GetTargetLockedComponent() const;

	// -------------------------------------------------------------
	// 蓝图辅助调试绘制与打印方法
	// -------------------------------------------------------------
	/** 在屏幕上输出格式化的键值对调试文字 */
	UFUNCTION(BlueprintCallable, Category = "Debug|Drawing")
	void PrintScreenDebug(const FString& Section, const FString& Key, const FString& Value, FColor Color = FColor::White);

	/** 在 3D 世界中绘制方向箭头向量 */
	UFUNCTION(BlueprintCallable, Category = "Debug|Drawing", meta = (WorldContext = "WorldContextObject"))
	void DrawDebugDirectionArrow(const FVector& StartLocation, const FVector& Direction, float Length, FColor Color, const FString& Label = TEXT(""));

	/** 在 3D 世界中绘制地面圆环 */
	UFUNCTION(BlueprintCallable, Category = "Debug|Drawing")
	void DrawDebugGroundCircle(const FVector& CenterLocation, float Radius, FColor Color, int32 Segments = 32);

	/** 在 3D 世界中目标头上绘制状态球与文字 */
	UFUNCTION(BlueprintCallable, Category = "Debug|Drawing")
	void DrawDebugTargetIndicator(AActor* Target, const FString& HeaderText, FColor Color, float SphereRadius = 25.0f);

protected:
	// 内部各子系统具体调试实现
	virtual void DrawMovementDebug(AActor* Target, float DeltaTime);
	virtual void DrawLockOnDebug(AActor* Target, float DeltaTime);
	virtual void DrawGASDebug(AActor* Target, float DeltaTime);
	virtual void DrawCombatDebug(AActor* Target, float DeltaTime);
	virtual void DrawMotionWarpingDebug(AActor* Target, float DeltaTime);
	virtual void DrawAttackTraceDebug(AActor* Target, float DeltaTime);
	virtual void DrawSwordWaveDebug(AActor* Target, float DeltaTime);

	// 辅助屏幕消息自增 Key 计数器
	int32 CurrentMessageKey = 0;
	float ElapsedTimeSinceUpdate = 0.0f;

	void ResetScreenMessageCounter();
	void AddFormattedScreenMessage(const FString& Message, const FColor& Color);

private:
	static TWeakObjectPtr<ACDebugActor> ActiveDebugActorInstance;
};
