#pragma once

#include "CoreMinimal.h"
#include "View/MVVMViewModelContextResolver.h"
#include "CombatViewModelResolver.generated.h"

// WBP의 Viewmodels 패널에서 Creation Type = Resolver, Resolver = Combat HUD Viewmodel Resolver로 고르면
// 소유 플레이어의 ACombatHUD가 만든 ViewModel(메뉴 VM은 UI 매니저의 것)을 받는다. 중첩된 자식 WBP도 같은 인스턴스를 공유한다.
UCLASS(DisplayName = "Combat HUD Viewmodel Resolver")
class LATENCY_MULTICOMBAT_API UCombatViewModelResolver : public UMVVMViewModelContextResolver
{
	GENERATED_BODY()

public:
	virtual UObject* CreateInstance(
		const UClass* ExpectedType, const UUserWidget* UserWidget, const UMVVMView* View) const override;
	virtual void DestroyInstance(UObject* ViewModel, const UMVVMView* View) const override {}
#if WITH_EDITOR
	virtual bool DoesSupportViewModelClass(const UClass* Class) const override;
#endif
};
