#include "UI/Widgets/CombatTelemetryGraphWidget.h"
#include "CombatHUD.h"
#include "Components/CombatTelemetryComponent.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "UI/ViewModels/CombatTelemetryViewModel.h"

void UCombatTelemetryGraphWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ViewModel = ACombatHUD::FindViewModelForPlayer<UCombatTelemetryViewModel>(GetOwningPlayer());
}

int32 UCombatTelemetryGraphWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId,
	const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 MaxLayer =
		Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const int32 GraphLayer = MaxLayer + 1;
	if (GraphKind == ECombatTelemetryGraph::NetworkLines)
	{
		PaintNetworkLines(AllottedGeometry, OutDrawElements, GraphLayer);
	}
	else
	{
		PaintShotBars(AllottedGeometry, OutDrawElements, GraphLayer);
	}
	return GraphLayer + 1;
}

void UCombatTelemetryGraphWidget::PaintHorizontal(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, float Ratio, const FLinearColor& Color) const
{
	const FVector2D Size = Geometry.GetLocalSize();
	const float Y = Size.Y * (1.f - Ratio);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geometry.ToPaintGeometry(),
		TArray<FVector2D>{FVector2D(0.f, Y), FVector2D(Size.X, Y)}, ESlateDrawEffect::None, Color, true, 1.f);
}

void UCombatTelemetryGraphWidget::PaintNetworkLines(
	const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
{
	for (int32 Grid = 1; Grid <= 4; ++Grid)
	{
		PaintHorizontal(Geometry, OutDrawElements, LayerId, Grid * 0.25f, GridColor);
	}
	PaintHorizontal(Geometry, OutDrawElements, LayerId, 0.f, BaselineColor);

	const UCombatTelemetryComponent* Telemetry = ViewModel ? ViewModel->GetTelemetry() : nullptr;
	const int32 Count = Telemetry ? Telemetry->GetNetSampleCount() : 0;
	if (Count < 2)
	{
		return;
	}
	const FVector2D Size = Geometry.GetLocalSize();
	const float Scale = UCombatTelemetryViewModel::ComputeNetGraphScaleMs(Telemetry);
	const int32 MaxPoints = UCombatTelemetryComponent::MaxNetSamples;
	TArray<FVector2D> RttPoints;
	TArray<FVector2D> FramePoints;
	RttPoints.Reserve(Count);
	FramePoints.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FCombatNetSample& Sample = Telemetry->GetNetSampleAt(Index);
		const float X = (static_cast<float>(Index) / (MaxPoints - 1)) * Size.X;
		RttPoints.Add(FVector2D(X, Size.Y * (1.f - FMath::Clamp(Sample.RttMs / Scale, 0.f, 1.f))));
		FramePoints.Add(FVector2D(X, Size.Y * (1.f - FMath::Clamp(Sample.FrameMs / Scale, 0.f, 1.f))));
	}
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, Geometry.ToPaintGeometry(), RttPoints,
		ESlateDrawEffect::None, RttColor, true, RttThickness);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, Geometry.ToPaintGeometry(), FramePoints,
		ESlateDrawEffect::None, FrameColor, true, FrameThickness);
}

void UCombatTelemetryGraphWidget::PaintShotBars(
	const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
{
	for (int32 Grid = 1; Grid <= 2; ++Grid)
	{
		PaintHorizontal(Geometry, OutDrawElements, LayerId, Grid * 0.5f, GridColor);
	}
	PaintHorizontal(Geometry, OutDrawElements, LayerId, 0.f, BaselineColor);

	const UCombatTelemetryComponent* Telemetry = ViewModel ? ViewModel->GetTelemetry() : nullptr;
	const float Scale = UCombatTelemetryViewModel::ComputeShotGraphScaleMs(Telemetry);
	const float MaxRewindMs = ViewModel ? ViewModel->GetMaxRewindMs() : 0.f;
	if (MaxRewindMs > 0.f && MaxRewindMs <= Scale)
	{
		PaintHorizontal(Geometry, OutDrawElements, LayerId, MaxRewindMs / Scale, RewindLimitColor);
	}
	const int32 Count = Telemetry ? Telemetry->GetShotSampleCount() : 0;
	if (Count <= 0)
	{
		return;
	}
	const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox"));
	const FVector2D Size = Geometry.GetLocalSize();
	const float SlotW = Size.X / UCombatTelemetryComponent::MaxShotSamples;
	const float BarW = FMath::Max(3.f, SlotW - 3.f);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FCombatShotTelemetry& Shot = Telemetry->GetShotSampleAt(Index);
		const float BarX = Index * SlotW + 1.5f;
		const float AckH = FMath::Clamp(Shot.AckMs / Scale, 0.04f, 1.f) * Size.Y;
		const FLinearColor& BarColor = Shot.Rejection != EShotRejection::None ? RejectedColor
			: Shot.bDamagedPlayer											 ? HitColor
																			 : MissColor;
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
			Geometry.ToPaintGeometry(FVector2f(BarW, AckH), FSlateLayoutTransform(FVector2f(BarX, Size.Y - AckH))),
			White, ESlateDrawEffect::None, BarColor);
		if (Shot.bUsedRewind && Shot.TargetAgeMs > 0.f)
		{
			const float RewindH = FMath::Clamp(Shot.TargetAgeMs / Scale, 0.03f, 1.f) * Size.Y;
			const float InnerW = FMath::Max(2.f, BarW * 0.48f);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2,
				Geometry.ToPaintGeometry(FVector2f(InnerW, RewindH),
					FSlateLayoutTransform(FVector2f(BarX + (BarW - InnerW) * 0.5f, Size.Y - RewindH))),
				White, ESlateDrawEffect::None, RewindColor);
		}
	}
}
