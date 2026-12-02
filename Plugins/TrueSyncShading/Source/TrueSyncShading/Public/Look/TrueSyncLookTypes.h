#pragma once

#include "CoreMinimal.h"
#include "TrueSyncLookTypes.generated.h"

/**
 * 캐릭터 머티리얼이 쓰는 "캐릭터 라이트"를 정하는 규칙.
 * 씬의 태양을 그대로 쓰지 않고 제약을 두는 이유는, 해가 낮거나 머리 위에 있어도
 * 얼굴과 몸의 명암이 읽히게 하기 위해서다.
 */
USTRUCT(BlueprintType)
struct TRUESYNCSHADING_API FTrueSyncCharacterLightSettings
{
	GENERATED_BODY()

	/** 0이면 아래 고정 방향만 쓰고, 1이면 레벨의 태양(Directional Light) 방향을 따른다. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Direction", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SunDirectionInfluence = 1.0f;

	/** 태양이 없거나 영향이 0일 때 쓰는 방향. Directional Light 액터의 회전과 같은 의미다. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Direction")
	FRotator FixedLightRotation = FRotator(-45.0f, -35.0f, 0.0f);

	/** 캐릭터 라이트 고도의 하한. 해가 낮아도 그림자가 옆으로 길게 눕지 않게 한다. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Direction", meta = (ClampMin = "-90.0", ClampMax = "90.0", Units = "Degrees"))
	float MinElevation = 20.0f;

	/** 캐릭터 라이트 고도의 상한. 해가 머리 위에 있어도 얼굴 전체가 그림자에 들어가지 않게 한다. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Direction", meta = (ClampMin = "-90.0", ClampMax = "90.0", Units = "Degrees"))
	float MaxElevation = 70.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Color")
	FLinearColor LightColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Color", meta = (ClampMin = "0.0", UIMax = "4.0"))
	float LightIntensity = 1.0f;

	/** 0이면 위의 색만 쓰고, 1이면 태양의 색을 곱한다. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Color", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SunColorInfluence = 0.0f;

	/** 그림자 영역에 곱해지는 색. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Color")
	FLinearColor ShadowTint = FLinearColor(0.72f, 0.76f, 0.88f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rim")
	FLinearColor RimColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rim", meta = (ClampMin = "0.0", UIMax = "4.0"))
	float RimIntensity = 1.0f;
};

/** 씬에서 찾은 태양. 방향은 표면에서 광원을 향하는 단위 벡터다. */
struct FTrueSyncSceneSun
{
	FVector DirectionToLight = FVector::UpVector;
	FLinearColor Color = FLinearColor::White;
	bool bValid = false;
};

/** 규칙과 씬 조명에서 계산한 최종 값. 머티리얼 파라미터로 그대로 넘어간다. */
USTRUCT(BlueprintType)
struct TRUESYNCSHADING_API FTrueSyncResolvedLook
{
	GENERATED_BODY()

	/** 표면에서 광원을 향하는 단위 벡터. */
	UPROPERTY(BlueprintReadOnly, Category = "TrueSync Shading")
	FVector LightDirection = FVector::UpVector;

	/** 강도가 곱해진 색. */
	UPROPERTY(BlueprintReadOnly, Category = "TrueSync Shading")
	FLinearColor LightColor = FLinearColor::White;

	UPROPERTY(BlueprintReadOnly, Category = "TrueSync Shading")
	FLinearColor ShadowTint = FLinearColor::White;

	/** RGB는 색, A는 강도. */
	UPROPERTY(BlueprintReadOnly, Category = "TrueSync Shading")
	FLinearColor RimColor = FLinearColor::White;

	/** 규칙 구조체의 기본값에서 계산한 룩. 프로필이 없을 때와 파라미터 컬렉션의 기본값으로 쓴다. */
	static FTrueSyncResolvedLook Default();

	static FTrueSyncResolvedLook Resolve(const FTrueSyncCharacterLightSettings& Settings, const FTrueSyncSceneSun& Sun);
	static FTrueSyncResolvedLook Lerp(const FTrueSyncResolvedLook& A, const FTrueSyncResolvedLook& B, float Alpha);
};
