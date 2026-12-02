#include "Look/TrueSyncGlobalParameters.h"

#include "Look/TrueSyncLookTypes.h"

void TrueSyncShading::ForEachGlobalVectorParameter(
	const FTrueSyncResolvedLook& Look,
	TFunctionRef<void(FName Name, const FLinearColor& Value)> Visitor)
{
	static const FName CharacterLightDirection(TEXT("TS_CharacterLightDirection"));
	static const FName CharacterLightColor(TEXT("TS_CharacterLightColor"));
	static const FName ShadowTint(TEXT("TS_ShadowTint"));
	static const FName RimColor(TEXT("TS_RimColor"));

	// XYZ: 표면에서 광원을 향하는 단위 벡터 (SkyAtmosphereLightDirection 노드와 같은 방향 규약).
	Visitor(CharacterLightDirection, FLinearColor(Look.LightDirection));
	// RGB: 강도가 곱해진 라이트 색.
	Visitor(CharacterLightColor, Look.LightColor);
	// RGB: 그림자 영역에 곱하는 색.
	Visitor(ShadowTint, Look.ShadowTint);
	// RGB: 림 색, A: 림 강도.
	Visitor(RimColor, Look.RimColor);
}
