#include "Look/TrueSyncShadingWorldSubsystem.h"

#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Look/TrueSyncGlobalParameters.h"
#include "Look/TrueSyncLookProfile.h"
#include "Look/TrueSyncLookVolume.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/App.h"
#include "Rendering/TrueSyncShadingViewExtension.h"
#include "SceneViewExtension.h"
#include "Settings/TrueSyncShadingCVars.h"
#include "Settings/TrueSyncShadingSettings.h"
#include "TrueSyncShadingModule.h"

namespace
{
	/** 기본 프로필의 포스트 프로세스가 레벨의 어떤 볼륨보다도 먼저 적용되게 하는 우선순위. */
	constexpr float DefaultLookPriority = -1.0e6f;

	/** 태양을 다시 찾는 주기(초). 라이트가 생기거나 사라져도 이 시간 안에 따라간다. */
	constexpr float SunSearchInterval = 1.0f;

	void WarnOnceIfStencilIsDisabled()
	{
		static bool bChecked = false;
		if (bChecked)
		{
			return;
		}
		bChecked = true;

		const IConsoleVariable* CustomDepth = IConsoleManager::Get().FindConsoleVariable(TEXT("r.CustomDepth"));
		if (CustomDepth && CustomDepth->GetInt() != 3)
		{
			UE_LOG(LogTrueSyncShading, Warning,
				TEXT("r.CustomDepth is %d. Stencil zones need 3 (Enabled with Stencil); in other modes the stencil plane is never written or cleared."),
				CustomDepth->GetInt());
		}
	}
}

bool UTrueSyncShadingWorldSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return FApp::CanEverRender() && Super::ShouldCreateSubsystem(Outer);
}

bool UTrueSyncShadingWorldSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// 프리뷰 월드(머티리얼 에디터, 썸네일 등)에는 만들지 않는다. 그쪽 머티리얼은 파라미터 컬렉션의 기본값으로 보인다.
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}

void UTrueSyncShadingWorldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	ResolvedLook = FTrueSyncResolvedLook::Default();

	UWorld* World = GetWorld();
	World->AddPostProcessVolume(this);
	ViewExtension = FSceneViewExtensions::NewExtension<FTrueSyncShadingViewExtension>(World, this);

#if WITH_EDITOR
	GetMutableDefault<UTrueSyncShadingSettings>()->OnSettingChanged().AddUObject(this, &ThisClass::HandleSettingsChanged);
#endif

	WarnOnceIfStencilIsDisabled();
}

void UTrueSyncShadingWorldSubsystem::Deinitialize()
{
#if WITH_EDITOR
	if (UObjectInitialized())
	{
		GetMutableDefault<UTrueSyncShadingSettings>()->OnSettingChanged().RemoveAll(this);
	}
#endif

	ViewExtension.Reset();

	if (UWorld* World = GetWorld())
	{
		World->RemovePostProcessVolume(this);
	}

	LookVolumes.Reset();

	Super::Deinitialize();
}

void UTrueSyncShadingWorldSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!TrueSyncShading::IsEnabled())
	{
		return;
	}

	// 월드 초기화 도중의 동기 로드를 피하려고 첫 틱까지 미룬다.
	if (!bSettingsAssetsLoaded)
	{
		LoadSettingsAssets();
	}

	ResolvedLook = EvaluateLook(FindSceneSun(DeltaTime), ViewLocation);
	PushToParameterCollection();
}

FTrueSyncResolvedLook UTrueSyncShadingWorldSubsystem::EvaluateLookAtLocation(FVector WorldLocation)
{
	// 틱보다 먼저 불릴 수 있다 (에디터 유틸리티, 커맨드릿).
	if (!bSettingsAssetsLoaded)
	{
		LoadSettingsAssets();
	}

	// DeltaTime 0: 캐시된 태양이 유효하면 그대로 쓰고, 없을 때만 찾는다.
	return EvaluateLook(FindSceneSun(0.0f), WorldLocation);
}

TStatId UTrueSyncShadingWorldSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTrueSyncShadingWorldSubsystem, STATGROUP_Tickables);
}

void UTrueSyncShadingWorldSubsystem::RegisterLookVolume(ATrueSyncLookVolume* Volume)
{
	if (IsValid(Volume))
	{
		LookVolumes.AddUnique(Volume);
	}
}

void UTrueSyncShadingWorldSubsystem::UnregisterLookVolume(ATrueSyncLookVolume* Volume)
{
	LookVolumes.RemoveAll([Volume](const TWeakObjectPtr<ATrueSyncLookVolume>& Entry)
	{
		return !Entry.IsValid() || Entry.Get() == Volume;
	});
}

void UTrueSyncShadingWorldSubsystem::NotifyViewLocation(const FVector& InViewLocation)
{
	if (ViewLocationFrame != GFrameCounter)
	{
		ViewLocationFrame = GFrameCounter;
		ViewLocation = InViewLocation;
	}
}

void UTrueSyncShadingWorldSubsystem::LoadSettingsAssets()
{
	const UTrueSyncShadingSettings* Settings = UTrueSyncShadingSettings::Get();
	DefaultProfile = Settings->DefaultLookProfile.LoadSynchronous();
	ParameterCollection = Settings->GlobalParameterCollection.LoadSynchronous();

	bSettingsAssetsLoaded = true;
	bWarnedMissingParameters = false;
}

FTrueSyncSceneSun UTrueSyncShadingWorldSubsystem::FindSceneSun(float DeltaTime)
{
	SunSearchCountdown -= DeltaTime;
	if (!CachedSun.IsValid() || SunSearchCountdown <= 0.0f)
	{
		SunSearchCountdown = SunSearchInterval;
		CachedSun.Reset();

		// 대기(Sky Atmosphere)의 0번 태양으로 지정된 라이트를 우선한다. 머티리얼의
		// SkyAtmosphereLightDirection 노드가 가리키던 라이트와 같은 것이다.
		UDirectionalLightComponent* FirstVisible = nullptr;
		for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
		{
			UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(It->GetLightComponent());
			if (!Light || !Light->IsVisible())
			{
				continue;
			}

			if (Light->IsUsedAsAtmosphereSunLight() && Light->GetAtmosphereSunLightIndex() == 0)
			{
				CachedSun = Light;
				break;
			}

			if (!FirstVisible)
			{
				FirstVisible = Light;
			}
		}

		if (!CachedSun.IsValid())
		{
			CachedSun = FirstVisible;
		}
	}

	FTrueSyncSceneSun Sun;
	if (const UDirectionalLightComponent* Light = CachedSun.Get())
	{
		Sun.DirectionToLight = -Light->GetDirection();
		Sun.Color = Light->GetLightColor();
		Sun.bValid = true;
	}
	return Sun;
}

FTrueSyncResolvedLook UTrueSyncShadingWorldSubsystem::EvaluateLook(const FTrueSyncSceneSun& Sun, const TOptional<FVector>& Location) const
{
	FTrueSyncResolvedLook Result = FTrueSyncResolvedLook::Resolve(
		DefaultProfile ? DefaultProfile->CharacterLight : FTrueSyncCharacterLightSettings(),
		Sun);

	TArray<const ATrueSyncLookVolume*, TInlineAllocator<8>> ActiveVolumes;
	for (const TWeakObjectPtr<ATrueSyncLookVolume>& Entry : LookVolumes)
	{
		const ATrueSyncLookVolume* Volume = Entry.Get();
		if (Volume && Volume->IsLookActive())
		{
			ActiveVolumes.Add(Volume);
		}
	}

	// 엔진의 포스트 프로세스 볼륨과 같은 순서: 우선순위가 낮은 것부터 적용하고, 높은 것이 덮어쓴다.
	ActiveVolumes.StableSort([](const ATrueSyncLookVolume& A, const ATrueSyncLookVolume& B)
	{
		return A.Priority < B.Priority;
	});

	for (const ATrueSyncLookVolume* Volume : ActiveVolumes)
	{
		const float Weight = Volume->ComputeBlendWeight(Location);
		if (Weight > 0.0f)
		{
			Result = FTrueSyncResolvedLook::Lerp(
				Result,
				FTrueSyncResolvedLook::Resolve(Volume->Profile->CharacterLight, Sun),
				Weight);
		}
	}

	return Result;
}

void UTrueSyncShadingWorldSubsystem::PushToParameterCollection()
{
	if (!ParameterCollection)
	{
		return;
	}

	UMaterialParameterCollectionInstance* Instance = GetWorld()->GetParameterCollectionInstance(ParameterCollection);
	if (!Instance)
	{
		return;
	}

	// SetVectorParameterValue는 값이 바뀔 때만 렌더 상태를 갱신하므로 매 프레임 불러도 된다.
	bool bAllFound = true;
	TrueSyncShading::ForEachGlobalVectorParameter(ResolvedLook, [&](FName Name, const FLinearColor& Value)
	{
		bAllFound &= Instance->SetVectorParameterValue(Name, Value);
	});

	if (!bAllFound && !bWarnedMissingParameters)
	{
		bWarnedMissingParameters = true;
		UE_LOG(LogTrueSyncShading, Warning,
			TEXT("%s is missing TS_* parameters. Run the console command TrueSyncShading.SyncParameterCollection in the editor."),
			*ParameterCollection->GetPathName());
	}
}

bool UTrueSyncShadingWorldSubsystem::EncompassesPoint(FVector Point, float SphereRadius, float* OutDistanceToPoint)
{
	if (OutDistanceToPoint)
	{
		*OutDistanceToPoint = 0.0f;
	}
	return true;
}

FPostProcessVolumeProperties UTrueSyncShadingWorldSubsystem::GetProperties() const
{
	// 프로필이 없을 때도 포인터는 유효해야 한다.
	static const FPostProcessSettings EmptySettings;

	FPostProcessVolumeProperties Properties;
	Properties.Settings = DefaultProfile ? &DefaultProfile->PostProcess : &EmptySettings;
	Properties.Priority = DefaultLookPriority;
	Properties.BlendRadius = 0.0f;
	Properties.BlendWeight = 1.0f;
	Properties.bIsEnabled = DefaultProfile != nullptr && TrueSyncShading::IsEnabled();
	Properties.bIsUnbound = true;
	return Properties;
}

#if DEBUG_POST_PROCESS_VOLUME_ENABLE
FString UTrueSyncShadingWorldSubsystem::GetDebugName() const
{
	return TEXT("TrueSync Default Look");
}
#endif

#if WITH_EDITOR
void UTrueSyncShadingWorldSubsystem::HandleSettingsChanged(UObject* SettingsObject, FPropertyChangedEvent& PropertyChangedEvent)
{
	// 다음 틱에 기본 프로필과 컬렉션을 다시 읽는다.
	bSettingsAssetsLoaded = false;
}
#endif
