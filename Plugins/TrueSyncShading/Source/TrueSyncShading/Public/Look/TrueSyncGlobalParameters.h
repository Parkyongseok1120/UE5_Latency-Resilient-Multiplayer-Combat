#pragma once

#include "CoreMinimal.h"

struct FTrueSyncResolvedLook;

namespace TrueSyncShading
{
	/**
	 * 머티리얼 파라미터 컬렉션에 쓰는 이름과 값의 단일 정의.
	 *
	 * 런타임(서브시스템이 매 프레임 값을 쓴다)과 에디터(컬렉션 에셋에 빠진 파라미터를 추가한다)가
	 * 모두 이 함수 하나를 거치므로, 파라미터를 추가할 때는 구현부 한 곳만 고치면 된다.
	 */
	TRUESYNCSHADING_API void ForEachGlobalVectorParameter(
		const FTrueSyncResolvedLook& Look,
		TFunctionRef<void(FName Name, const FLinearColor& Value)> Visitor);
}
