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

	// 中心实心圆点：RoundedBox 画刷 + 半径 = 直径一半即为圆
	DotBrush.TintColor = FLinearColor::White;
	DotBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	DotBrush.ImageType = ESlateBrushImageType::NoImage;
	DotBrush.Margin = FMargin(0.0f);
	DotBrush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(DotSize * 0.5f), FLinearColor::White, 0.0f);

	// 外圈圆环：透明填充 + 白色描边
	RingBrush.TintColor = FLinearColor::Transparent;
	RingBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	RingBrush.ImageType = ESlateBrushImageType::NoImage;
	RingBrush.Margin = FMargin(0.0f);
	RingBrush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(ReticleSize * 0.5f), FLinearColor::White, RingWidth);
}

int32 UCLockOnReticleWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
                                         const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
                                         int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const FVector2f HalfSize(ReticleSize * 0.5f, ReticleSize * 0.5f);
	const FVector2f RingSize(ReticleSize, ReticleSize);
	const float DotSize = ReticleSize * DotRatio;
	const FVector2f DotSize2D(DotSize, DotSize);

	// 外圈呼吸动画：透明度按正弦脉动
	const float Pulse = 0.55f + 0.45f * FMath::Sin(FPlatformTime::Seconds() * 6.0f);

	// 圆环铺满控件自身；圆点按比例居中
	FSlateDrawElement::MakeBox(OutDrawElements, Layer,
		AllottedGeometry.ToPaintGeometry(RingSize, FSlateLayoutTransform(FVector2f::ZeroVector)),
		&RingBrush, ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, Pulse));

	FSlateDrawElement::MakeBox(OutDrawElements, Layer + 1,
		AllottedGeometry.ToPaintGeometry(DotSize2D, FSlateLayoutTransform(HalfSize - DotSize2D * 0.5f)),
		&DotBrush, ESlateDrawEffect::None, FLinearColor::White);

	return Layer + 1;
}
