#pragma once

#include "CoreMinimal.h"
#include "TrueSyncStencilZone.generated.h"

/**
 * Custom Depth Stencil 값의 의미. 컴포넌트에 스텐실을 넣는 쪽과 화면 공간 패스가
 * 모두 이 enum을 쓴다. 값을 추가하면 TrueSyncDebugViewPass.cpp의 디버그 색 표도 함께 늘린다
 * (static_assert가 빠뜨린 것을 잡아 준다).
 *
 * 스텐실은 컴포넌트 단위라서, 얼굴과 머리카락 값은 그 부위가 별도 메시 컴포넌트일 때만 쓸 수 있다.
 */
UENUM(BlueprintType)
enum class ETrueSyncStencilZone : uint8
{
	None = 0,
	Character = 1,
	CharacterFace = 2,
	CharacterHair = 3,

	Count UMETA(Hidden),
};
