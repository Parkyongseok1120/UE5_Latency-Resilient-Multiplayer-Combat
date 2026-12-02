#include "Look/TrueSyncLookVolume.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Look/TrueSyncLookProfile.h"
#include "Look/TrueSyncShadingWorldSubsystem.h"
#include "Settings/TrueSyncShadingCVars.h"

ATrueSyncLookVolume::ATrueSyncLookVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	Bounds->InitBoxExtent(FVector(600.0f, 600.0f, 300.0f));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetGenerateOverlapEvents(false);
	Bounds->SetCanEverAffectNavigation(false);
	Bounds->SetHiddenInGame(true);
	RootComponent = Bounds;
}

void ATrueSyncLookVolume::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();

	if (UWorld* World = GetWorld())
	{
		World->AddPostProcessVolume(this);

		if (UTrueSyncShadingWorldSubsystem* Subsystem = World->GetSubsystem<UTrueSyncShadingWorldSubsystem>())
		{
			Subsystem->RegisterLookVolume(this);
		}
	}
}

void ATrueSyncLookVolume::PostUnregisterAllComponents()
{
	Super::PostUnregisterAllComponents();

	// 종료 중에는 월드가 없을 수 있다.
	if (UWorld* World = GetWorld())
	{
		World->RemovePostProcessVolume(this);

		if (UTrueSyncShadingWorldSubsystem* Subsystem = World->GetSubsystem<UTrueSyncShadingWorldSubsystem>())
		{
			Subsystem->UnregisterLookVolume(this);
		}
	}
}

float ATrueSyncLookVolume::ComputeDistanceToBounds(const FVector& WorldLocation) const
{
	if (!Bounds)
	{
		return UE_BIG_NUMBER;
	}

	// 스케일은 익스텐트 쪽(GetScaledBoxExtent)에 이미 들어 있으므로, 위치는 스케일 없이 로컬로 옮긴다.
	const FVector LocalPosition = Bounds->GetComponentTransform().InverseTransformPositionNoScale(WorldLocation);
	const FVector Outside = (LocalPosition.GetAbs() - Bounds->GetScaledBoxExtent()).ComponentMax(FVector::ZeroVector);
	return static_cast<float>(Outside.Size());
}

float ATrueSyncLookVolume::ComputeBlendWeight(const TOptional<FVector>& ViewLocation) const
{
	float Weight = FMath::Clamp(BlendWeight, 0.0f, 1.0f);
	if (bUnbound)
	{
		return Weight;
	}

	if (!ViewLocation.IsSet())
	{
		return 0.0f;
	}

	const float Distance = ComputeDistanceToBounds(ViewLocation.GetValue());
	if (Distance > BlendRadius)
	{
		return 0.0f;
	}

	// 반경이 사실상 0이면 경계에서 바로 전환된다 (엔진 DoPostProcessVolume과 같은 처리).
	if (BlendRadius >= 1.0f)
	{
		Weight *= 1.0f - Distance / BlendRadius;
	}
	return Weight;
}

bool ATrueSyncLookVolume::IsLookActive() const
{
	return bEnabled && Profile != nullptr && TrueSyncShading::IsEnabled();
}

bool ATrueSyncLookVolume::EncompassesPoint(FVector Point, float SphereRadius, float* OutDistanceToPoint)
{
	const float Distance = ComputeDistanceToBounds(Point);
	if (OutDistanceToPoint)
	{
		*OutDistanceToPoint = Distance;
	}
	return Distance <= SphereRadius;
}

FPostProcessVolumeProperties ATrueSyncLookVolume::GetProperties() const
{
	// 프로필이 없을 때도 포인터는 유효해야 한다.
	static const FPostProcessSettings EmptySettings;

	FPostProcessVolumeProperties Properties;
	Properties.Settings = Profile ? &Profile->PostProcess : &EmptySettings;
	Properties.Priority = Priority;
	Properties.BlendRadius = BlendRadius;
	Properties.BlendWeight = BlendWeight;
	Properties.bIsEnabled = IsLookActive();
	Properties.bIsUnbound = bUnbound;
	if (!bUnbound && Bounds)
	{
		const FVector Extent = Bounds->GetScaledBoxExtent();
		Properties.Size = 8.0 * Extent.X * Extent.Y * Extent.Z;
	}
	return Properties;
}

#if DEBUG_POST_PROCESS_VOLUME_ENABLE
FString ATrueSyncLookVolume::GetDebugName() const
{
	return GetActorNameOrLabel();
}
#endif
