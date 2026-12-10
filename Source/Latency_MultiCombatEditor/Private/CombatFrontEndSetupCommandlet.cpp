#include "CombatFrontEndSetupCommandlet.h"

#include "Animation/AnimationAsset.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CombatFrontEndGameMode.h"
#include "CombatMenuCharacter.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/UCharacterDataAsset.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/PackageName.h"

DEFINE_LOG_CATEGORY_STATIC(LogCombatFrontEndSetup, Log, All);

namespace CombatFrontEndSetup
{
	const FString MapPath = TEXT("/Game/Level/L_FrontEnd");
	const TCHAR* CharacterDataPath = TEXT("/Game/Data/DA_Character_Aemeath.DA_Character_Aemeath");
	const TCHAR* IdleAnimationPath =
		TEXT("/Game/01_Character/99_Test/MyDaughter/Animations/A_Aemeath_RifleIdle.A_Aemeath_RifleIdle");

	void SpawnLighting(UWorld* World)
	{
		// 카메라 쪽 위에서 비추는 해. 메뉴 배경이라 정적 라이팅 빌드 없이 쓰도록 전부 Movable로 둔다.
		ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0.f, 0.f, 600.f), FRotator(-35.f, 200.f, 0.f));
		UDirectionalLightComponent* SunLight = CastChecked<UDirectionalLightComponent>(Sun->GetLightComponent());
		SunLight->SetMobility(EComponentMobility::Movable);
		SunLight->SetIntensity(7.f);
		SunLight->SetAtmosphereSunLight(true);

		World->SpawnActor(ASkyAtmosphere::StaticClass());

		ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0.f, 0.f, 300.f), FRotator::ZeroRotator);
		USkyLightComponent* SkyLight = Sky->GetLightComponent();
		SkyLight->SetMobility(EComponentMobility::Movable);
		SkyLight->bRealTimeCapture = true;

		World->SpawnActor<AExponentialHeightFog>(FVector(0.f, 0.f, -200.f), FRotator::ZeroRotator);
	}

	void SpawnFloor(UWorld* World)
	{
		AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		Floor->SetActorScale3D(FVector(80.f, 80.f, 1.f));
		Floor->SetActorLabel(TEXT("Floor"));
	}

	void SpawnMenuCharacter(UWorld* World)
	{
		// 액터 원점 = 캡슐 중심(바닥 + 90cm). 액터 정면(+X)이 카메라를 향한다.
		const FTransform Transform(FRotator(0.f, -15.f, 0.f), FVector(0.f, 0.f, 90.f));
		ACombatMenuCharacter* Character = World->SpawnActorDeferred<ACombatMenuCharacter>(ACombatMenuCharacter::StaticClass(), Transform);
		Character->CharacterData = TSoftObjectPtr<UCharacterDataAsset>(FSoftObjectPath(CharacterDataPath));
		Character->IdleAnimation = TSoftObjectPtr<UAnimationAsset>(FSoftObjectPath(IdleAnimationPath));
		Character->FinishSpawning(Transform);
		Character->SetActorLabel(TEXT("MenuCharacter"));
		UE_CLOG(!Character->Body->GetSkeletalMeshAsset(), LogCombatFrontEndSetup, Warning,
			TEXT("메뉴 캐릭터 메시를 읽지 못했습니다: %s"), CharacterDataPath);
	}

	void SpawnCamera(UWorld* World)
	{
		// 왼쪽은 메뉴 패널, 오른쪽 1/3 지점에 캐릭터 전신이 오도록 카메라를 +Y로 비켜 둔다.
		ACameraActor* Camera = World->SpawnActor<ACameraActor>(FVector(380.f, 60.f, 105.f), FRotator(-2.f, 180.f, 0.f));
		Camera->GetCameraComponent()->SetFieldOfView(50.f);
		Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
		Camera->SetActorLabel(TEXT("MenuCamera"));
		// AutoActivateForPlayer는 private 프로퍼티라 리플렉션으로 넣는다(디테일 패널에서 고르는 것과 같다).
		if (FByteProperty* AutoActivate = FindFProperty<FByteProperty>(ACameraActor::StaticClass(), TEXT("AutoActivateForPlayer")))
		{
			AutoActivate->SetPropertyValue_InContainer(Camera, static_cast<uint8>(EAutoReceiveInput::Player0));
		}
		else
		{
			UE_LOG(LogCombatFrontEndSetup, Error, TEXT("ACameraActor::AutoActivateForPlayer를 찾지 못했습니다."));
		}
	}
}

UCombatFrontEndSetupCommandlet::UCombatFrontEndSetupCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UCombatFrontEndSetupCommandlet::Main(const FString& Params)
{
	using namespace CombatFrontEndSetup;
	if (FPackageName::DoesPackageExist(MapPath) && !FParse::Param(*Params, TEXT("Rebuild")))
	{
		UE_LOG(LogCombatFrontEndSetup, Display, TEXT("%s가 이미 있어 그대로 둡니다. 새로 만들려면 -Rebuild."), *MapPath);
		return 0;
	}
	UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
	if (!World)
	{
		UE_LOG(LogCombatFrontEndSetup, Error, TEXT("빈 맵을 만들지 못했습니다."));
		return 1;
	}
	SpawnLighting(World);
	SpawnFloor(World);
	SpawnMenuCharacter(World);
	SpawnCamera(World);
	World->GetWorldSettings()->DefaultGameMode = ACombatFrontEndGameMode::StaticClass();
	if (!UEditorLoadingAndSavingUtils::SaveMap(World, MapPath))
	{
		UE_LOG(LogCombatFrontEndSetup, Error, TEXT("%s 저장 실패"), *MapPath);
		return 1;
	}
	UE_LOG(LogCombatFrontEndSetup, Display, TEXT("프런트엔드 맵 저장: %s"), *MapPath);
	return 0;
}
