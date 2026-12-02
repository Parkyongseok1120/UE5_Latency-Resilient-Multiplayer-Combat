#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Styling/SlateColor.h"
#include "CombatUIConversionLibrary.generated.h"

// MVVM View Binding의 Conversion Function 목록에 나오는 표시용 변환 함수.
// 인자가 하나뿐이라 WBP에서 소스 필드 하나를 그대로 연결할 수 있다. 문구·단위는 여기서만 바꾼다.
UCLASS()
class LATENCY_MULTICOMBAT_API UCombatUIConversionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FText IntToText(int32 Value);

	// 소수점 없이 반올림한 정수 텍스트(체력 등).
	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FText RoundToText(float Value);

	// 소수점 한 자리(지표 표).
	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FText OneDecimalToText(float Value);

	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FText MillisecondsToText(float Milliseconds);

	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FText LagMsToText(int32 Milliseconds);

	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FText FramesPerSecondToText(float FramesPerSecond);

	// 이미 백분율(0~100)인 값.
	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FText PercentToText(float Percent);

	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FText MetersToText(int32 Meters);

	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FText OnOffToText(bool bOn);

	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FText FireModeToText(bool bAutomatic);

	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FText TargetMotionToText(bool bMoving);

	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FText ScenarioKindToText(bool bBaseline);

	// HUD 요소는 클릭을 받지 않으므로 보일 때도 SelfHitTestInvisible로 둔다.
	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static ESlateVisibility VisibleIf(bool bVisible);

	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static ESlateVisibility CollapsedIf(bool bCollapsed);

	// 비어 있는 알림 문구는 접는다.
	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static ESlateVisibility VisibleIfNotEmpty(const FText& Text);

	UFUNCTION(BlueprintPure, Category = "Combat UI|Conversion")
	static FSlateColor ToSlateColor(FLinearColor Color);
};
