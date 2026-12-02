#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "CombatButton.generated.h"

class UCommonTextBlock;

// 프로젝트 공용 버튼 베이스. 모양은 WBP_CombatButton과 Common Button Style 에셋이 정하고,
// 각 화면에서는 인스턴스의 Button Text만 바꾼다. 클릭 처리는 화면 WBP의 MVVM 이벤트로 연결한다.
UCLASS(Abstract, Blueprintable)
class LATENCY_MULTICOMBAT_API UCombatButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Button")
	void SetButtonText(const FText& InText);

protected:
	virtual void NativePreConstruct() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Button", meta = (ExposeOnSpawn = "true"))
	FText ButtonText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> Text_Label;
};
