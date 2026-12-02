#include "UI/CombatUIConversionLibrary.h"

#define LOCTEXT_NAMESPACE "CombatUIConversion"

FText UCombatUIConversionLibrary::IntToText(int32 Value)
{
	return FText::AsNumber(Value);
}

FText UCombatUIConversionLibrary::RoundToText(float Value)
{
	return FText::AsNumber(FMath::RoundToInt(Value));
}

FText UCombatUIConversionLibrary::OneDecimalToText(float Value)
{
	FNumberFormattingOptions Options;
	Options.MinimumFractionalDigits = 1;
	Options.MaximumFractionalDigits = 1;
	return FText::AsNumber(Value, &Options);
}

FText UCombatUIConversionLibrary::MillisecondsToText(float Milliseconds)
{
	return FText::Format(LOCTEXT("Milliseconds", "{0} ms"), FText::AsNumber(FMath::RoundToInt(Milliseconds)));
}

FText UCombatUIConversionLibrary::LagMsToText(int32 Milliseconds)
{
	return FText::Format(LOCTEXT("LagMs", "{0} ms"), FText::AsNumber(Milliseconds));
}

FText UCombatUIConversionLibrary::FramesPerSecondToText(float FramesPerSecond)
{
	return FText::Format(LOCTEXT("Fps", "{0} fps"), FText::AsNumber(FMath::RoundToInt(FramesPerSecond)));
}

FText UCombatUIConversionLibrary::PercentToText(float Percent)
{
	FNumberFormattingOptions Options;
	Options.MaximumFractionalDigits = 1;
	return FText::Format(LOCTEXT("Percent", "{0}%"), FText::AsNumber(Percent, &Options));
}

FText UCombatUIConversionLibrary::MetersToText(int32 Meters)
{
	return FText::Format(LOCTEXT("Meters", "{0} m"), FText::AsNumber(Meters));
}

FText UCombatUIConversionLibrary::OnOffToText(bool bOn)
{
	return bOn ? LOCTEXT("On", "켜짐") : LOCTEXT("Off", "꺼짐");
}

FText UCombatUIConversionLibrary::FireModeToText(bool bAutomatic)
{
	return bAutomatic ? LOCTEXT("Auto", "연사") : LOCTEXT("Semi", "단발");
}

FText UCombatUIConversionLibrary::TargetMotionToText(bool bMoving)
{
	return bMoving ? LOCTEXT("Moving", "이동") : LOCTEXT("Still", "정지");
}

FText UCombatUIConversionLibrary::ScenarioKindToText(bool bBaseline)
{
	return bBaseline ? LOCTEXT("Baseline", "기준 측정 (보정 끄기)") : LOCTEXT("Comparison", "비교 측정 (끄기/켜기)");
}

ESlateVisibility UCombatUIConversionLibrary::VisibleIf(bool bVisible)
{
	return bVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed;
}

ESlateVisibility UCombatUIConversionLibrary::CollapsedIf(bool bCollapsed)
{
	return VisibleIf(!bCollapsed);
}

ESlateVisibility UCombatUIConversionLibrary::VisibleIfNotEmpty(const FText& Text)
{
	return VisibleIf(!Text.IsEmpty());
}

FSlateColor UCombatUIConversionLibrary::ToSlateColor(FLinearColor Color)
{
	return FSlateColor(Color);
}

#undef LOCTEXT_NAMESPACE
