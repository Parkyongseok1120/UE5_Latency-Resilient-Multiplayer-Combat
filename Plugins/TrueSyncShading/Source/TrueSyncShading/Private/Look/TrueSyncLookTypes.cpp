#include "Look/TrueSyncLookTypes.h"

namespace
{
	/** 방위각은 유지하고 고도만 [MinElevation, MaxElevation] 안으로 넣는다. */
	FVector ClampElevation(const FVector& Direction, float MinElevation, float MaxElevation, const FVector& AzimuthFallback)
	{
		const float Low = FMath::Min(MinElevation, MaxElevation);
		const float High = FMath::Max(MinElevation, MaxElevation);

		const float Elevation = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Direction.Z, -1.0, 1.0)));
		const float Clamped = FMath::Clamp(Elevation, Low, High);
		if (FMath::IsNearlyEqual(Elevation, Clamped, 0.01f))
		{
			return Direction;
		}

		// 수직에 가까우면 방위각이 정해지지 않으므로 고정 방향의 방위각을 빌린다.
		FVector2D Horizontal(Direction.X, Direction.Y);
		if (Horizontal.SizeSquared() < UE_KINDA_SMALL_NUMBER)
		{
			Horizontal = FVector2D(AzimuthFallback.X, AzimuthFallback.Y);
		}
		if (Horizontal.SizeSquared() < UE_KINDA_SMALL_NUMBER)
		{
			Horizontal = FVector2D(1.0, 0.0);
		}
		Horizontal.Normalize();

		float Sin = 0.0f;
		float Cos = 1.0f;
		FMath::SinCos(&Sin, &Cos, FMath::DegreesToRadians(Clamped));
		return FVector(Horizontal.X * Cos, Horizontal.Y * Cos, Sin);
	}
}

FTrueSyncResolvedLook FTrueSyncResolvedLook::Default()
{
	return Resolve(FTrueSyncCharacterLightSettings(), FTrueSyncSceneSun());
}

FTrueSyncResolvedLook FTrueSyncResolvedLook::Resolve(
	const FTrueSyncCharacterLightSettings& Settings,
	const FTrueSyncSceneSun& Sun)
{
	FTrueSyncResolvedLook Result;

	const FVector FixedDirection = (-Settings.FixedLightRotation.Vector()).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);

	FVector Direction = FixedDirection;
	FLinearColor SunTint = FLinearColor::White;
	if (Sun.bValid)
	{
		Direction = FMath::Lerp(FixedDirection, Sun.DirectionToLight, FMath::Clamp(Settings.SunDirectionInfluence, 0.0f, 1.0f))
			.GetSafeNormal(UE_SMALL_NUMBER, FixedDirection);
		SunTint = FMath::Lerp(FLinearColor::White, Sun.Color, FMath::Clamp(Settings.SunColorInfluence, 0.0f, 1.0f));
	}

	Result.LightDirection = ClampElevation(Direction, Settings.MinElevation, Settings.MaxElevation, FixedDirection);

	Result.LightColor = Settings.LightColor * SunTint * FMath::Max(Settings.LightIntensity, 0.0f);
	Result.LightColor.A = 1.0f;

	Result.ShadowTint = Settings.ShadowTint;
	Result.ShadowTint.A = 1.0f;

	Result.RimColor = Settings.RimColor;
	Result.RimColor.A = FMath::Max(Settings.RimIntensity, 0.0f);

	return Result;
}

FTrueSyncResolvedLook FTrueSyncResolvedLook::Lerp(const FTrueSyncResolvedLook& A, const FTrueSyncResolvedLook& B, float Alpha)
{
	FTrueSyncResolvedLook Result;
	Result.LightDirection = FMath::Lerp(A.LightDirection, B.LightDirection, Alpha).GetSafeNormal(UE_SMALL_NUMBER, B.LightDirection);
	Result.LightColor = FMath::Lerp(A.LightColor, B.LightColor, Alpha);
	Result.ShadowTint = FMath::Lerp(A.ShadowTint, B.ShadowTint, Alpha);
	Result.RimColor = FMath::Lerp(A.RimColor, B.RimColor, Alpha);
	return Result;
}
