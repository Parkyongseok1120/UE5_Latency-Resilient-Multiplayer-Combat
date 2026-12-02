#include "CombatEditorAssetUtils.h"

#include "Engine/Blueprint.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY(LogCombatEditorAssets);

namespace CombatEditorAssets
{
	bool SaveAsset(UObject* Asset)
	{
		UPackage* Package = Asset->GetPackage();
		Package->MarkPackageDirty();
		const FString Filename =
			FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.SaveFlags = SAVE_NoError;
		const bool bSaved = UPackage::SavePackage(Package, Asset, *Filename, Args);
		UE_CLOG(!bSaved, LogCombatEditorAssets, Error, TEXT("저장 실패: %s"), *Package->GetName());
		UE_CLOG(bSaved, LogCombatEditorAssets, Display, TEXT("저장: %s"), *Package->GetName());
		return bSaved;
	}

	bool CompileBlueprint(UBlueprint* Blueprint)
	{
		FCompilerResultsLog Results;
		FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::SkipGarbageCollection, &Results);
		for (const TSharedRef<FTokenizedMessage>& Message : Results.Messages)
		{
			if (Message->GetSeverity() <= EMessageSeverity::Warning)
			{
				UE_LOG(LogCombatEditorAssets, Warning, TEXT("[%s] %s"), *Blueprint->GetName(), *Message->ToText().ToString());
			}
		}
		if (Blueprint->Status == BS_Error)
		{
			UE_LOG(LogCombatEditorAssets, Error, TEXT("컴파일 실패: %s"), *Blueprint->GetPathName());
			return false;
		}
		return true;
	}
}
