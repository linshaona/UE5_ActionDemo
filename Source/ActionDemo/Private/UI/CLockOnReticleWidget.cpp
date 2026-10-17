// make by linshao

#include "UI/CLockOnReticleWidget.h"

UCLockOnReticleWidget::UCLockOnReticleWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 标记纯展示，不拦截鼠标输入
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UCLockOnReticleWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// WidgetComponent 以 DrawAtDesiredSize 挂载：期望尺寸即标记的实际渲染尺寸
	SetMinimumDesiredSize(FVector2D(ReticleSize, ReticleSize));

	const float DotSize = ReticleSize * DotRatio;

	// 中心实心白色圆点：RoundedBox 画刷 + 半径 = 直径一半即为圆
	DotBrush.TintColor = FLinearColor::White;
	DotBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	DotBrush.ImageType = ESlateBrushImageType::NoImage;
	DotBrush.Margin = FMargin(0.0f);
	DotBrush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(DotSize * 0.5f), FLinearColor::White, 0.0f);
}

int32 UCLockOnReticleWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
                                         const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
                                         int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const FVector2f HalfSize(ReticleSize * 0.5f, ReticleSize * 0.5f);
	const float DotSize = ReticleSize * DotRatio;
	const FVector2f DotSize2D(DotSize, DotSize);

	// 仅绘制居中白色圆点
	FSlateDrawElement::MakeBox(OutDrawElements, Layer,
		AllottedGeometry.ToPaintGeometry(DotSize2D, FSlateLayoutTransform(HalfSize - DotSize2D * 0.5f)),
		&DotBrush, ESlateDrawEffect::None, FLinearColor::White);

	return Layer;
}
