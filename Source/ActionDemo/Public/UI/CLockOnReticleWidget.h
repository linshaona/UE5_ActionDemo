// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CLockOnReticleWidget.generated.h"

/**
 * 锁定标记控件：中心小圆点 + 呼吸外圈
 *
 * 挂载式显示：由目标身上的 UWidgetComponent（Screen 空间）渲染，跟随目标移动，
 * 遮挡由深度测试自动处理；显隐由锁定者本地驱动（只有锁定者自己可见）。
 * 纯 C++ 绘制（NativePaint + RoundedBox 画刷），无需贴图资产；
 * 可在编辑器中创建继承本类的 WBP，调整 ReticleSize 等参数与样式。
 */
UCLASS()
class ACTIONDEMO_API UCLockOnReticleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UCLockOnReticleWidget(const FObjectInitializer& ObjectInitializer);

	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	                          FSlateWindowElementList& OutDrawElements, int32 LayerId,
	                          const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

protected:
	/** 标记整体尺寸（像素），同时作为期望尺寸驱动 WidgetComponent 的渲染大小 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LockOn|Reticle", meta = (ClampMin = "8.0"))
	float ReticleSize{48.0f};

	/** 中心圆点直径 / ReticleSize */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LockOn|Reticle", meta = (ClampMin = "0.05", ClampMax = "0.9"))
	float DotRatio{0.25f};

	/** 外圈描边宽度（像素） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LockOn|Reticle", meta = (ClampMin = "1.0"))
	float RingWidth{2.0f};

private:
	// NativePaint 是 const：画刷在 NativeConstruct 里按参数配置后以 mutable 缓存
	mutable FSlateBrush DotBrush;
	mutable FSlateBrush RingBrush;
};
