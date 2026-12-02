#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Look/TrueSyncGlobalParameters.h"
#include "Look/TrueSyncLookTypes.h"
#include "Materials/MaterialParameterCollection.h"
#include "Modules/ModuleInterface.h"
#include "Modules/ModuleManager.h"
#include "Settings/TrueSyncShadingSettings.h"
#include "TrueSyncShadingModule.h"
#include "UObject/UnrealType.h"

/**
 * 에디터 전용 도구 모듈.
 *
 * 지금 하는 일은 하나다: 프로젝트 설정에 지정된 머티리얼 파라미터 컬렉션에, 플러그인이
 * 쓰는 TS_* 파라미터가 빠져 있으면 추가한다. 이름과 기본값은 런타임 모듈의
 * ForEachGlobalVectorParameter 한 곳에서 가져오므로 손으로 맞출 필요가 없다.
 */
class FTrueSyncShadingEditorModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		SettingsChangedHandle = GetMutableDefault<UTrueSyncShadingSettings>()->OnSettingChanged().AddRaw(
			this, &FTrueSyncShadingEditorModule::HandleSettingsChanged);

		SyncCommand = IConsoleManager::Get().RegisterConsoleCommand(
			TEXT("TrueSyncShading.SyncParameterCollection"),
			TEXT("Adds any missing TS_* parameters to the Material Parameter Collection set in Project Settings > Plugins > TrueSync Shading."),
			FConsoleCommandDelegate::CreateRaw(this, &FTrueSyncShadingEditorModule::SyncParameterCollection));
	}

	virtual void ShutdownModule() override
	{
		if (SyncCommand)
		{
			IConsoleManager::Get().UnregisterConsoleObject(SyncCommand);
			SyncCommand = nullptr;
		}

		if (UObjectInitialized())
		{
			GetMutableDefault<UTrueSyncShadingSettings>()->OnSettingChanged().Remove(SettingsChangedHandle);
		}
	}

private:
	void HandleSettingsChanged(UObject* SettingsObject, FPropertyChangedEvent& PropertyChangedEvent)
	{
		if (PropertyChangedEvent.GetPropertyName() == GET_MEMBER_NAME_CHECKED(UTrueSyncShadingSettings, GlobalParameterCollection))
		{
			SyncParameterCollection();
		}
	}

	void SyncParameterCollection()
	{
		UMaterialParameterCollection* Collection =
			UTrueSyncShadingSettings::Get()->GlobalParameterCollection.LoadSynchronous();
		if (!Collection)
		{
			UE_LOG(LogTrueSyncShading, Warning,
				TEXT("No Material Parameter Collection is set in Project Settings > Plugins > TrueSync Shading."));
			return;
		}

		const TArray<FName> ExistingNames = Collection->GetVectorParameterNames();

		TArray<FCollectionVectorParameter> MissingParameters;
		TrueSyncShading::ForEachGlobalVectorParameter(
			FTrueSyncResolvedLook::Default(),
			[&](FName Name, const FLinearColor& DefaultValue)
			{
				if (!ExistingNames.Contains(Name))
				{
					FCollectionVectorParameter& Parameter = MissingParameters.AddDefaulted_GetRef();
					Parameter.ParameterName = Name;
					Parameter.DefaultValue = DefaultValue;
				}
			});

		if (MissingParameters.IsEmpty())
		{
			UE_LOG(LogTrueSyncShading, Log, TEXT("%s already has every TS_* parameter."), *Collection->GetPathName());
			return;
		}

		// 컬렉션은 PreEditChange에서 이전 크기를 기억해 두었다가 PostEditChange에서 비교해
		// 버퍼 레이아웃과 참조 머티리얼을 갱신한다. 그래서 두 호출로 감싼다.
		Collection->PreEditChange(nullptr);
		Collection->Modify();
		Collection->VectorParameters.Append(MissingParameters);
		Collection->PostEditChange();
		Collection->MarkPackageDirty();

		UE_LOG(LogTrueSyncShading, Log,
			TEXT("Added %d TS_* parameter(s) to %s. Save the asset to keep them."),
			MissingParameters.Num(), *Collection->GetPathName());
	}

	FDelegateHandle SettingsChangedHandle;
	IConsoleObject* SyncCommand = nullptr;
};

IMPLEMENT_MODULE(FTrueSyncShadingEditorModule, TrueSyncShadingEditor)
