#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CombatMenuCharacter.generated.h"

class UAnimationAsset;
class UCharacterDataAsset;
class USkeletalMeshComponent;
class UTrueSyncCharacterShadingComponent;

// 메뉴 배경에 세워 두는 캐릭터. 전투 캐릭터와 같은 UCharacterDataAsset(메시·오프셋·룩·기본 무기)을 읽어
// 겉모습을 맞추고, 애니메이션 블루프린트 대신 대기 애니메이션 하나를 반복한다. 에디터 뷰포트에서도 보인다.
UCLASS()
class LATENCY_MULTICOMBAT_API ACombatMenuCharacter : public AActor
{
	GENERATED_BODY()

public:
	ACombatMenuCharacter();

	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu Character")
	TSoftObjectPtr<UCharacterDataAsset> CharacterData;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu Character")
	TSoftObjectPtr<UAnimationAsset> IdleAnimation;

	// 액터 원점은 캡슐 중심 높이다(전투 캐릭터와 같은 메시 오프셋을 쓰기 때문). 바닥에 세우려면 Z를 캡슐 반높이만큼 올린다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> Weapon;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UTrueSyncCharacterShadingComponent> Shading;

private:
	void ApplyCharacter();
};
