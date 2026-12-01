#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CombatTelemetryGraphWidget.generated.h"

class UCombatTelemetryViewModel;

UENUM(BlueprintType)
enum class ECombatTelemetryGraph : uint8
{
	// 왕복 시간·프레임 시간 선 그래프.
	NetworkLines,
	// 발사별 응답 시간 막대 + 리와인드 되감기 시간 내부 막대.
	ShotBars
};

// 링버퍼 시계열을 자기에게 할당된 영역 안에만 그린다. 위치·크기·배경·제목·범례는 WBP에서 배치하고,
// 색상·선 두께는 Details 패널에서 바꾼다.
UCLASS(Blueprintable)
class LATENCY_MULTICOMBAT_API UCombatTelemetryGraphWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId,
		const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graph")
	ECombatTelemetryGraph GraphKind = ECombatTelemetryGraph::NetworkLines;

	UPROPERTY(EditAnywhere, Category = "Graph|Style")
	FLinearColor GridColor = FLinearColor(1.f, 1.f, 1.f, 0.10f);
	UPROPERTY(EditAnywhere, Category = "Graph|Style")
	FLinearColor BaselineColor = FLinearColor(1.f, 1.f, 1.f, 0.28f);
	UPROPERTY(EditAnywhere, Category = "Graph|Style")
	FLinearColor RttColor = FLinearColor(0.2f, 0.9f, 1.f, 0.95f);
	UPROPERTY(EditAnywhere, Category = "Graph|Style")
	FLinearColor FrameColor = FLinearColor(1.f, 0.88f, 0.25f, 0.90f);
	UPROPERTY(EditAnywhere, Category = "Graph|Style")
	FLinearColor HitColor = FLinearColor(0.20f, 0.88f, 0.42f, 0.88f);
	UPROPERTY(EditAnywhere, Category = "Graph|Style")
	FLinearColor MissColor = FLinearColor(0.55f, 0.60f, 0.66f, 0.78f);
	UPROPERTY(EditAnywhere, Category = "Graph|Style")
	FLinearColor RejectedColor = FLinearColor(0.95f, 0.22f, 0.22f, 0.90f);
	UPROPERTY(EditAnywhere, Category = "Graph|Style")
	FLinearColor RewindColor = FLinearColor(0.15f, 0.92f, 1.f, 0.95f);
	UPROPERTY(EditAnywhere, Category = "Graph|Style")
	FLinearColor RewindLimitColor = FLinearColor(1.f, 0.35f, 0.35f, 0.55f);
	UPROPERTY(EditAnywhere, Category = "Graph|Style", meta = (ClampMin = "0.5"))
	float RttThickness = 1.6f;
	UPROPERTY(EditAnywhere, Category = "Graph|Style", meta = (ClampMin = "0.5"))
	float FrameThickness = 1.3f;

private:
	void PaintNetworkLines(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;
	void PaintShotBars(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;
	void PaintHorizontal(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId,
		float Ratio, const FLinearColor& Color) const;

	UPROPERTY(Transient)
	TObjectPtr<UCombatTelemetryViewModel> ViewModel;
};
