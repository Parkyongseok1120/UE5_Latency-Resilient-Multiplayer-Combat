#pragma once

#include "CoreMinimal.h"
#include "Misc/PackageName.h"

class UBlueprint;

DECLARE_LOG_CATEGORY_EXTERN(LogCombatEditorAssets, Log, All);

// 에셋 생성 커맨드렛이 같이 쓰는 저장·컴파일·조회 도구.
namespace CombatEditorAssets
{
	bool SaveAsset(UObject* Asset);

	// 컴파일 경고와 오류를 로그로 남기고, 오류가 없으면 true.
	bool CompileBlueprint(UBlueprint* Blueprint);

	// Folder/Name 패키지가 있으면 그 안의 같은 이름 에셋을 연다. 없으면 nullptr.
	template <typename T>
	T* LoadExisting(const FString& Folder, const FString& Name)
	{
		const FString PackageName = Folder / Name;
		if (!FPackageName::DoesPackageExist(PackageName))
		{
			return nullptr;
		}
		return LoadObject<T>(nullptr, *(PackageName + TEXT(".") + Name));
	}
}
