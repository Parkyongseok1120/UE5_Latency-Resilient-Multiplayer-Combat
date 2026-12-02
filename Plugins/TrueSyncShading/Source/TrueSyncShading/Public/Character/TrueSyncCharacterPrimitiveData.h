#pragma once

#include "CoreMinimal.h"

/**
 * 캐릭터 메시의 Custom Primitive Data 배치.
 *
 * 머티리얼에서는 Vector 파라미터의 "Use Custom Primitive Data"를 켜고 Primitive Data Index에
 * 아래 숫자를 넣는다. Vector 파라미터 하나는 연속된 4칸을 쓴다.
 * 배치를 바꿀 때는 이 파일과 마스터 머티리얼의 인덱스만 함께 고치면 된다.
 *
 * 값이 캐릭터마다 달라야 해서 머티리얼 파라미터 컬렉션(월드에 하나)이 아니라 여기에 둔다.
 */
namespace TrueSyncShading::CharacterPrimitiveData
{
	/** 0~2: 머리가 향하는 방향(월드, 단위 벡터). 얼굴 SDF 그림자에 쓴다. */
	inline constexpr int32 HeadForward = 0;

	/** 4~6: 머리의 오른쪽 방향(월드, 단위 벡터). */
	inline constexpr int32 HeadRight = 4;
}
