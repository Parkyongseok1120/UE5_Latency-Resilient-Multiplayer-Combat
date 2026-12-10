#include "CombatUIScaffoldCommandlet.h"
#include "CombatEditorAssetUtils.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Bindings/MVVMBindingHelper.h"
#include "Types/MVVMBindingName.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "CommonButtonBase.h"
#include "CommonInputBaseTypes.h"
#include "CommonTextBlock.h"
#include "CommonUITypes.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ListView.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/Spacer.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "EdGraphSchema_K2.h"
#include "Editor.h"
#include "Engine/DataTable.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "MVVMBlueprintView.h"
#include "MVVMBlueprintViewBinding.h"
#include "MVVMBlueprintViewConversionFunction.h"
#include "MVVMBlueprintViewEvent.h"
#include "MVVMBlueprintViewModelContext.h"
#include "MVVMEditorSubsystem.h"
#include "MVVMPropertyPath.h"
#include "UObject/Package.h"
#include "WidgetBlueprint.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "UI/CombatUIConversionLibrary.h"
#include "UI/CombatViewModelResolver.h"
#include "UI/ViewModels/CombatExperimentViewModel.h"
#include "UI/ViewModels/CombatMatchViewModel.h"
#include "UI/ViewModels/CombatMenuViewModel.h"
#include "CombatUserSettings.h"
#include "UI/ViewModels/CombatPlayerViewModel.h"
#include "UI/ViewModels/CombatTelemetryViewModel.h"
#include "UI/Widgets/CombatActivatableWidget.h"
#include "UI/Widgets/CombatButton.h"
#include "UI/Widgets/CombatConfirmationDialog.h"
#include "UI/Widgets/CombatExperimentControlsWidget.h"
#include "UI/Widgets/CombatListEntryWidget.h"
#include "UI/Widgets/CombatMenuScreenWidgets.h"
#include "UI/Widgets/CombatOptionsWidget.h"
#include "UI/Widgets/CombatRootLayout.h"
#include "UI/Widgets/CombatTelemetryGraphWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogCombatUIScaffold, Log, All);

#define LOCTEXT_NAMESPACE "CombatUIScaffold"

namespace CombatUIScaffold
{
	const FString FoundationFolder = TEXT("/Game/UI/Foundation");
	const FString ComponentsFolder = TEXT("/Game/UI/Components");
	const FString LayoutFolder = TEXT("/Game/UI/Layout");
	const FString HUDFolder = TEXT("/Game/UI/HUD");
	const FString MenusFolder = TEXT("/Game/UI/Menus");
	const FString FontFolder = TEXT("/Game/UI/Fonts");

	namespace Palette
	{
		const FLinearColor Panel(0.015f, 0.022f, 0.035f, 0.80f);
		const FLinearColor PanelLine(0.40f, 0.90f, 1.00f, 0.25f);
		const FLinearColor Accent(0.40f, 0.90f, 1.00f, 1.f);
		const FLinearColor Text(0.95f, 0.97f, 1.00f, 1.f);
		const FLinearColor Muted(0.62f, 0.68f, 0.74f, 1.f);
		const FLinearColor Warning(1.00f, 0.78f, 0.30f, 1.f);
		const FLinearColor Danger(1.00f, 0.32f, 0.30f, 1.f);
		const FLinearColor RedTeam(0.95f, 0.28f, 0.24f, 1.f);
		const FLinearColor BlueTeam(0.28f, 0.58f, 1.00f, 1.f);
		const FLinearColor ButtonNormal(0.09f, 0.13f, 0.17f, 0.95f);
		const FLinearColor ButtonHovered(0.13f, 0.25f, 0.32f, 1.f);
		const FLinearColor ButtonPressed(0.10f, 0.42f, 0.52f, 1.f);
		const FLinearColor ButtonDisabled(0.07f, 0.08f, 0.09f, 0.70f);
		const FLinearColor Track(1.f, 1.f, 1.f, 0.12f);
	}

	FSlateBrush MakeRoundedBrush(const FLinearColor& Color, float Radius = 4.f)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Color);
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		return Brush;
	}

	FSlateBrush MakeOutlinedPanelBrush()
	{
		FSlateBrush Brush = MakeRoundedBrush(Palette::Panel, 6.f);
		Brush.OutlineSettings.Color = FSlateColor(Palette::PanelLine);
		Brush.OutlineSettings.Width = 1.f;
		return Brush;
	}

	using CombatEditorAssets::CompileBlueprint;
	using CombatEditorAssets::LoadExisting;
	using CombatEditorAssets::SaveAsset;

	// 일반 블루프린트(스타일·입력 데이터처럼 CDO 값만 쓰는 클래스)를 만들거나 기존 것을 연다.
	UBlueprint* CreateOrLoadBlueprint(UClass* ParentClass, const FString& Folder, const FString& Name, bool& bOutCreated)
	{
		if (UBlueprint* Existing = LoadExisting<UBlueprint>(Folder, Name))
		{
			bOutCreated = false;
			UE_LOG(LogCombatUIScaffold, Display, TEXT("기존 에셋 사용: %s"), *Existing->GetPathName());
			return Existing;
		}
		UPackage* Package = CreatePackage(*(Folder / Name));
		UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(ParentClass, Package, FName(*Name), BPTYPE_Normal,
			UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
		FAssetRegistryModule::AssetCreated(Blueprint);
		CompileBlueprint(Blueprint);
		bOutCreated = true;
		return Blueprint;
	}

	UWidgetBlueprint* CreateOrLoadWidgetBlueprint(UClass* ParentClass, const FString& Folder, const FString& Name, bool& bOutCreated)
	{
		if (UWidgetBlueprint* Existing = LoadExisting<UWidgetBlueprint>(Folder, Name))
		{
			bOutCreated = false;
			UE_LOG(LogCombatUIScaffold, Display, TEXT("기존 WBP 사용(수정하지 않음): %s"), *Existing->GetPathName());
			return Existing;
		}
		UPackage* Package = CreatePackage(*(Folder / Name));
		UWidgetBlueprint* Blueprint = CastChecked<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(ParentClass,
			Package, FName(*Name), BPTYPE_Normal, UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
		FAssetRegistryModule::AssetCreated(Blueprint);
		bOutCreated = true;
		return Blueprint;
	}

	void SetClassProperty(UObject* Object, FName PropertyName, UClass* Value)
	{
		FClassProperty* Property = FindFProperty<FClassProperty>(Object->GetClass(), PropertyName);
		if (ensureMsgf(Property, TEXT("%s에 %s 클래스 프로퍼티가 없습니다."), *Object->GetClass()->GetName(), *PropertyName.ToString()))
		{
			Property->SetObjectPropertyValue_InContainer(Object, Value);
		}
	}

	FName FirstInputParameter(const UFunction* Function)
	{
		for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			// const 참조 인자도 UE에서는 CPF_OutParm이 붙으므로 CPF_ConstParm으로 입력을 가린다.
			const bool bOutput = It->HasAnyPropertyFlags(CPF_ReturnParm) ||
				(It->HasAnyPropertyFlags(CPF_OutParm) && !It->HasAnyPropertyFlags(CPF_ConstParm));
			if (!bOutput)
			{
				return It->GetFName();
			}
		}
		return NAME_None;
	}

	UFunction* Conversion(const TCHAR* Name)
	{
		UFunction* Function = UCombatUIConversionLibrary::StaticClass()->FindFunctionByName(Name);
		check(Function);
		return Function;
	}

	// ---------------------------------------------------------------------------------------------
	// 위젯 트리 구성

	class FTreeBuilder
	{
	public:
		explicit FTreeBuilder(UWidgetBlueprint* InBlueprint) : Blueprint(InBlueprint) {}

		template <typename T>
		T* Add(const TCHAR* Name, TSubclassOf<T> Class = T::StaticClass())
		{
			T* Widget = Blueprint->WidgetTree->ConstructWidget<T>(Class, FName(Name));
			check(Widget);
			Widget->bIsVariable = false;
			Blueprint->OnVariableAdded(Widget->GetFName());
			return Widget;
		}

		UCommonTextBlock* Text(const TCHAR* Name, TSubclassOf<UCommonTextStyle> Style, const FText& Value)
		{
			UCommonTextBlock* TextBlock = Add<UCommonTextBlock>(Name);
			TextBlock->SetStyle(Style);
			TextBlock->SetText(Value);
			return TextBlock;
		}

		UCombatButton* Button(const TCHAR* Name, TSubclassOf<UCombatButton> Class, const FText& Label)
		{
			UCombatButton* NewButton = Add<UCombatButton>(Name, Class);
			NewButton->SetButtonText(Label);
			return NewButton;
		}

		UBorder* Panel(const TCHAR* Name, float Padding = 12.f)
		{
			UBorder* Border = Add<UBorder>(Name);
			Border->SetBrush(MakeOutlinedPanelBrush());
			Border->SetPadding(FMargin(Padding));
			return Border;
		}

		void SetRoot(UWidget* Root)
		{
			Blueprint->WidgetTree->RootWidget = Root;
		}

	private:
		UWidgetBlueprint* Blueprint;
	};

	UCanvasPanelSlot* PlaceOnCanvas(UCanvasPanel* Canvas, UWidget* Widget, FVector2D Anchor, FVector2D Alignment, FVector2D Position)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		Slot->SetAlignment(Alignment);
		Slot->SetPosition(Position);
		Slot->SetAutoSize(true);
		return Slot;
	}

	UVerticalBoxSlot* AddRow(UVerticalBox* Box, UWidget* Widget, float Top = 4.f)
	{
		UVerticalBoxSlot* Slot = Box->AddChildToVerticalBox(Widget);
		Slot->SetPadding(FMargin(0.f, Top, 0.f, 0.f));
		Slot->SetHorizontalAlignment(HAlign_Fill);
		return Slot;
	}

	UHorizontalBoxSlot* AddColumn(UHorizontalBox* Box, UWidget* Widget, float Left = 8.f, bool bFill = false)
	{
		UHorizontalBoxSlot* Slot = Box->AddChildToHorizontalBox(Widget);
		Slot->SetPadding(FMargin(Left, 0.f, 0.f, 0.f));
		Slot->SetVerticalAlignment(VAlign_Center);
		if (bFill)
		{
			Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		return Slot;
	}

	USizeBox* Sized(FTreeBuilder& Tree, const TCHAR* Name, UWidget* Content, float Width, float Height)
	{
		USizeBox* Box = Tree.Add<USizeBox>(Name);
		if (Width > 0.f)
		{
			Box->SetWidthOverride(Width);
		}
		if (Height > 0.f)
		{
			Box->SetHeightOverride(Height);
		}
		Box->SetContent(Content);
		return Box;
	}

	// ---------------------------------------------------------------------------------------------
	// MVVM View Binding 구성

	class FViewBuilder
	{
	public:
		explicit FViewBuilder(UWidgetBlueprint* InBlueprint)
			: Blueprint(InBlueprint)
			, Editor(GEditor->GetEditorSubsystem<UMVVMEditorSubsystem>())
		{
			check(Editor);
			View = Editor->RequestView(Blueprint);
			check(View);
		}

		FGuid AddResolvedViewModel(UClass* Class, FName Name)
		{
			return AddViewModel(Class, Name, EMVVMBlueprintViewModelContextCreationType::Resolver);
		}

		// 리스트 엔트리처럼 바깥에서 인스턴스를 넣어 주는 ViewModel.
		FGuid AddManualViewModel(UClass* Class, FName Name)
		{
			return AddViewModel(Class, Name, EMVVMBlueprintViewModelContextCreationType::Manual);
		}

		void Bind(FGuid ViewModel, FName Source, FName Widget, FName Destination, const UFunction* ConversionFunction = nullptr)
		{
			FMVVMBlueprintViewBinding& Binding = Editor->AddBinding(Blueprint);
			Editor->SetDestinationPathForBinding(Blueprint, Binding, WidgetField(Widget, Destination), false);
			if (ConversionFunction)
			{
				Editor->SetSourceToDestinationConversionFunction(
					Blueprint, Binding, FMVVMBlueprintFunctionReference(Blueprint, ConversionFunction));
				if (!Binding.Conversion.SourceToDestinationConversion)
				{
					UE_LOG(LogCombatUIScaffold, Error, TEXT("[%s] %s -> %s.%s: 변환 함수 %s를 쓸 수 없습니다."),
						*Blueprint->GetName(), *Source.ToString(), *Widget.ToString(), *Destination.ToString(),
						*ConversionFunction->GetName());
					return;
				}
				const FMVVMBlueprintPinId Argument(TArray<FName>{FirstInputParameter(ConversionFunction)});
				if (!Binding.Conversion.SourceToDestinationConversion->GetOrCreateGraphPin(Blueprint, Argument))
				{
					UE_LOG(LogCombatUIScaffold, Error, TEXT("[%s] %s: 변환 함수 %s의 입력 핀이 없습니다."),
						*Blueprint->GetName(), *Widget.ToString(), *ConversionFunction->GetName());
					return;
				}
				Editor->SetPathForConversionFunctionArgument(
					Blueprint, Binding, Argument, ViewModelField(ViewModel, Source), true);
			}
			else
			{
				Editor->SetSourcePathForBinding(Blueprint, Binding, ViewModelField(ViewModel, Source));
			}
		}

		// 버튼 클릭을 ViewModel 명령에 연결한다. Arguments는 명령 함수 인자의 고정값이다.
		void OnClicked(FName ButtonName, FGuid ViewModel, FName Command, const TArray<TPair<FName, FString>>& Arguments = {})
		{
			UMVVMBlueprintViewEvent* Event = Editor->AddEvent(Blueprint);
			Editor->SetEventPath(Event, WidgetField(ButtonName, TEXT("OnButtonBaseClicked")), false);
			Editor->SetEventDestinationPath(Event, ViewModelField(ViewModel, Command));
			const UEdGraphSchema_K2* Schema = GetDefault<UEdGraphSchema_K2>();
			for (const TPair<FName, FString>& Argument : Arguments)
			{
				if (UEdGraphPin* Pin = Event->GetOrCreateGraphPin(FMVVMBlueprintPinId(TArray<FName>{Argument.Key})))
				{
					Schema->TrySetDefaultValue(*Pin, Argument.Value);
				}
				else
				{
					UE_LOG(LogCombatUIScaffold, Error, TEXT("[%s] %s.%s: 인자 %s를 찾지 못했습니다."), *Blueprint->GetName(),
						*ButtonName.ToString(), *Command.ToString(), *Argument.Key.ToString());
				}
			}
			Event->SavePinValues();
		}

	private:
		FGuid AddViewModel(UClass* Class, FName Name, EMVVMBlueprintViewModelContextCreationType CreationType)
		{
			const FGuid Id = Editor->AddViewModel(Blueprint, Class);
			FMVVMBlueprintViewModelContext* Context = View->FindViewModel(Id);
			check(Context);
			Context->CreationType = CreationType;
			if (CreationType == EMVVMBlueprintViewModelContextCreationType::Resolver)
			{
				Context->Resolver = NewObject<UCombatViewModelResolver>(Blueprint, NAME_None, RF_Public);
			}
			else if (CreationType == EMVVMBlueprintViewModelContextCreationType::Manual)
			{
				Context->bCreateSetterFunction = true;
			}
			if (Context->GetViewModelName() != Name)
			{
				FText Error;
				Editor->RenameViewModel(Blueprint, Context->GetViewModelName(), Name, Error);
			}
			ViewModelClasses.Add(Id, Class);
			return Id;
		}

		UE::MVVM::FMVVMConstFieldVariant FindField(const UStruct* Owner, FName Name) const
		{
			const UE::MVVM::FMVVMFieldVariant Field =
				UE::MVVM::BindingHelper::FindFieldByName(Owner, FMVVMBindingName(Name));
			UE_CLOG(Field.IsEmpty(), LogCombatUIScaffold, Error, TEXT("[%s] %s에 %s 필드가 없습니다."), *Blueprint->GetName(),
				*Owner->GetName(), *Name.ToString());
			return UE::MVVM::FMVVMConstFieldVariant(Field);
		}

		FMVVMBlueprintPropertyPath ViewModelField(FGuid ViewModel, FName Field) const
		{
			FMVVMBlueprintPropertyPath Path;
			Path.SetViewModelId(ViewModel);
			Path.SetPropertyPath(Blueprint, FindField(ViewModelClasses.FindChecked(ViewModel), Field));
			return Path;
		}

		FMVVMBlueprintPropertyPath WidgetField(FName WidgetName, FName Field) const
		{
			UWidget* Widget = Blueprint->WidgetTree->FindWidget(WidgetName);
			check(Widget);
			// 바인딩 대상 위젯은 생성 클래스에 변수로 있어야 한다.
			Widget->bIsVariable = true;
			FMVVMBlueprintPropertyPath Path;
			Path.SetWidgetName(WidgetName);
			Path.SetPropertyPath(Blueprint, FindField(Widget->GetClass(), Field));
			return Path;
		}

		UWidgetBlueprint* Blueprint;
		UMVVMEditorSubsystem* Editor;
		UMVVMBlueprintView* View;
		TMap<FGuid, UClass*> ViewModelClasses;
	};

	// ---------------------------------------------------------------------------------------------
	// 공통 기반 에셋

	struct FFoundation
	{
		UFont* Font = nullptr;
		TSubclassOf<UCommonTextStyle> Title;
		TSubclassOf<UCommonTextStyle> Heading;
		TSubclassOf<UCommonTextStyle> Body;
		TSubclassOf<UCommonTextStyle> Caption;
		TSubclassOf<UCommonTextStyle> Value;
		TSubclassOf<UCommonTextStyle> ButtonLabel;
		TSubclassOf<UCommonTextStyle> ButtonLabelDisabled;
		TSubclassOf<UCommonButtonStyle> ButtonStyle;
		TSubclassOf<UCombatButton> Button;
	};

	UFont* CreateFontFamily()
	{
		const FString Name = TEXT("F_NanumSquareNeo");
		if (UFont* Existing = LoadExisting<UFont>(FontFolder, Name))
		{
			return Existing;
		}
		UFontFace* Regular = LoadExisting<UFontFace>(FontFolder, TEXT("FF_NanumSquareNeo_Regular"));
		UFontFace* Bold = LoadExisting<UFontFace>(FontFolder, TEXT("FF_NanumSquareNeo_Bold"));
		if (!Regular || !Bold)
		{
			UE_LOG(LogCombatUIScaffold, Error, TEXT("NanumSquareNeo 폰트 페이스가 없습니다."));
			return nullptr;
		}
		UPackage* Package = CreatePackage(*(FontFolder / Name));
		UFont* Font = NewObject<UFont>(Package, FName(*Name), RF_Public | RF_Standalone | RF_Transactional);
		Font->FontCacheType = EFontCacheType::Runtime;
		FTypeface& Typeface = Font->GetMutableInternalCompositeFont().DefaultTypeface;
		Typeface.Fonts.Add(FTypefaceEntry(TEXT("Regular")));
		Typeface.Fonts.Last().Font = FFontData(Regular);
		Typeface.Fonts.Add(FTypefaceEntry(TEXT("Bold")));
		Typeface.Fonts.Last().Font = FFontData(Bold);
		FAssetRegistryModule::AssetCreated(Font);
		SaveAsset(Font);
		return Font;
	}

	TSubclassOf<UCommonTextStyle> CreateTextStyle(
		const FString& Name, UFont* Font, FName Typeface, float Size, const FLinearColor& Color, bool bShadow)
	{
		bool bCreated = false;
		UBlueprint* Blueprint = CreateOrLoadBlueprint(UCommonTextStyle::StaticClass(), FoundationFolder, Name, bCreated);
		if (bCreated)
		{
			UCommonTextStyle* Style = Blueprint->GeneratedClass->GetDefaultObject<UCommonTextStyle>();
			Style->Font = FSlateFontInfo(Font, Size, Typeface);
			Style->Color = Color;
			Style->bUsesDropShadow = bShadow;
			Style->ShadowOffset = FVector2D(1.f, 1.f);
			Style->ShadowColor = FLinearColor(0.f, 0.f, 0.f, 0.65f);
			SaveAsset(Blueprint);
		}
		return Blueprint->GeneratedClass.Get();
	}

	TSubclassOf<UCommonButtonStyle> CreateButtonStyle(const FFoundation& Foundation)
	{
		bool bCreated = false;
		UBlueprint* Blueprint =
			CreateOrLoadBlueprint(UCommonButtonStyle::StaticClass(), FoundationFolder, TEXT("BS_Combat_Button"), bCreated);
		if (bCreated)
		{
			UCommonButtonStyle* Style = Blueprint->GeneratedClass->GetDefaultObject<UCommonButtonStyle>();
			Style->NormalBase = MakeRoundedBrush(Palette::ButtonNormal);
			Style->NormalHovered = MakeRoundedBrush(Palette::ButtonHovered);
			Style->NormalPressed = MakeRoundedBrush(Palette::ButtonPressed);
			Style->SelectedBase = MakeRoundedBrush(Palette::ButtonPressed);
			Style->SelectedHovered = MakeRoundedBrush(Palette::ButtonPressed);
			Style->SelectedPressed = MakeRoundedBrush(Palette::ButtonHovered);
			Style->Disabled = MakeRoundedBrush(Palette::ButtonDisabled);
			Style->ButtonPadding = FMargin(12.f, 6.f);
			Style->MinWidth = 36;
			Style->MinHeight = 30;
			Style->NormalTextStyle = Foundation.ButtonLabel;
			Style->NormalHoveredTextStyle = Foundation.ButtonLabel;
			Style->SelectedTextStyle = Foundation.ButtonLabel;
			Style->SelectedHoveredTextStyle = Foundation.ButtonLabel;
			Style->DisabledTextStyle = Foundation.ButtonLabelDisabled;
			SaveAsset(Blueprint);
		}
		return Blueprint->GeneratedClass.Get();
	}

	void CreateInputData()
	{
		const FString TableName = TEXT("DT_CombatUIInputActions");
		UDataTable* Table = LoadExisting<UDataTable>(FoundationFolder, TableName);
		if (!Table)
		{
			UPackage* Package = CreatePackage(*(FoundationFolder / TableName));
			Table = NewObject<UDataTable>(Package, FName(*TableName), RF_Public | RF_Standalone | RF_Transactional);
			Table->RowStruct = FCommonInputActionDataBase::StaticStruct();
			const FString Rows = TEXT(R"([
				{ "Name": "Confirm", "DisplayName": "확인",
				  "KeyboardInputTypeInfo": { "Key": "Enter" },
				  "DefaultGamepadInputTypeInfo": { "Key": "Gamepad_FaceButton_Bottom" } },
				{ "Name": "Back", "DisplayName": "뒤로",
				  "KeyboardInputTypeInfo": { "Key": "Escape" },
				  "DefaultGamepadInputTypeInfo": { "Key": "Gamepad_FaceButton_Right" } }
			])");
			for (const FString& Problem : Table->CreateTableFromJSONString(Rows))
			{
				// 생략한 필드는 기본값으로 남는다. 그 외 문제만 오류로 본다.
				UE_CLOG(!Problem.Contains(TEXT("is missing an entry")), LogCombatUIScaffold, Error, TEXT("%s: %s"),
					*TableName, *Problem);
			}
			FAssetRegistryModule::AssetCreated(Table);
			SaveAsset(Table);
		}

		bool bCreated = false;
		UBlueprint* Blueprint =
			CreateOrLoadBlueprint(UCommonUIInputData::StaticClass(), FoundationFolder, TEXT("BP_CombatUIInputData"), bCreated);
		if (bCreated)
		{
			UCommonUIInputData* InputData = Blueprint->GeneratedClass->GetDefaultObject<UCommonUIInputData>();
			InputData->DefaultClickAction.DataTable = Table;
			InputData->DefaultClickAction.RowName = TEXT("Confirm");
			InputData->DefaultBackAction.DataTable = Table;
			InputData->DefaultBackAction.RowName = TEXT("Back");
			SaveAsset(Blueprint);
		}
	}

	TSubclassOf<UCombatButton> CreateButtonWidget(const FFoundation& Foundation)
	{
		bool bCreated = false;
		UWidgetBlueprint* Blueprint =
			CreateOrLoadWidgetBlueprint(UCombatButton::StaticClass(), ComponentsFolder, TEXT("WBP_CombatButton"), bCreated);
		if (bCreated)
		{
			FTreeBuilder Tree(Blueprint);
			UOverlay* Root = Tree.Add<UOverlay>(TEXT("Root"));
			UCommonTextBlock* Label = Tree.Text(TEXT("Text_Label"), Foundation.ButtonLabel, LOCTEXT("ButtonDefault", "버튼"));
			Label->SetJustification(ETextJustify::Center);
			UOverlaySlot* LabelSlot = Root->AddChildToOverlay(Label);
			LabelSlot->SetHorizontalAlignment(HAlign_Center);
			LabelSlot->SetVerticalAlignment(VAlign_Center);
			Tree.SetRoot(Root);
			if (CompileBlueprint(Blueprint))
			{
				SetClassProperty(Blueprint->GeneratedClass->GetDefaultObject(), TEXT("Style"), Foundation.ButtonStyle);
				SaveAsset(Blueprint);
			}
		}
		return Blueprint->GeneratedClass.Get();
	}

	FFoundation CreateFoundation()
	{
		FFoundation Foundation;
		UFont* Font = CreateFontFamily();
		Foundation.Font = Font;
		Foundation.Title = CreateTextStyle(TEXT("TS_Combat_Title"), Font, TEXT("Bold"), 40.f, Palette::Text, true);
		Foundation.Heading = CreateTextStyle(TEXT("TS_Combat_Heading"), Font, TEXT("Bold"), 17.f, Palette::Accent, true);
		Foundation.Body = CreateTextStyle(TEXT("TS_Combat_Body"), Font, TEXT("Regular"), 15.f, Palette::Text, true);
		Foundation.Caption = CreateTextStyle(TEXT("TS_Combat_Caption"), Font, TEXT("Regular"), 12.f, Palette::Muted, true);
		Foundation.Value = CreateTextStyle(TEXT("TS_Combat_Value"), Font, TEXT("Bold"), 30.f, Palette::Text, true);
		Foundation.ButtonLabel = CreateTextStyle(TEXT("TS_Combat_ButtonLabel"), Font, TEXT("Bold"), 13.f, Palette::Text, false);
		Foundation.ButtonLabelDisabled =
			CreateTextStyle(TEXT("TS_Combat_ButtonLabelDisabled"), Font, TEXT("Bold"), 13.f, Palette::Muted * 0.7f, false);
		Foundation.ButtonStyle = CreateButtonStyle(Foundation);
		Foundation.Button = CreateButtonWidget(Foundation);
		CreateInputData();
		return Foundation;
	}

	// ---------------------------------------------------------------------------------------------
	// 화면 WBP

	void CreateRootLayout()
	{
		bool bCreated = false;
		UWidgetBlueprint* Blueprint =
			CreateOrLoadWidgetBlueprint(UCombatRootLayout::StaticClass(), LayoutFolder, TEXT("WBP_RootLayout"), bCreated);
		if (!bCreated)
		{
			return;
		}
		FTreeBuilder Tree(Blueprint);
		UOverlay* Root = Tree.Add<UOverlay>(TEXT("Root"));
		// 뒤에 추가한 레이어가 위에 그려진다. Game(HUD) < Menu < Modal.
		for (const TCHAR* LayerName : {TEXT("GameLayer"), TEXT("MenuLayer"), TEXT("ModalLayer")})
		{
			UCommonActivatableWidgetStack* Stack = Tree.Add<UCommonActivatableWidgetStack>(LayerName);
			UOverlaySlot* Slot = Root->AddChildToOverlay(Stack);
			Slot->SetHorizontalAlignment(HAlign_Fill);
			Slot->SetVerticalAlignment(VAlign_Fill);
		}
		Tree.SetRoot(Root);
		if (CompileBlueprint(Blueprint))
		{
			SaveAsset(Blueprint);
		}
	}

	TSubclassOf<UUserWidget> CreateRosterEntry(const FFoundation& Style)
	{
		bool bCreated = false;
		UWidgetBlueprint* Blueprint =
			CreateOrLoadWidgetBlueprint(UCombatListEntryWidget::StaticClass(), HUDFolder, TEXT("WBP_RosterEntry"), bCreated);
		if (bCreated)
		{
			FTreeBuilder Tree(Blueprint);
			UHorizontalBox* Row = Tree.Add<UHorizontalBox>(TEXT("Row"));
			AddColumn(Row, Tree.Text(TEXT("Text_LocalMarker"), Style.Caption, LOCTEXT("LocalMarker", "▶")), 0.f);
			// PIE 기기 이름처럼 긴 이름이 옆 칸 위로 넘치지 않게, 남는 폭 안에서 말줄임한다.
			UCommonTextBlock* Name = Tree.Text(TEXT("Text_Name"), Style.Body, LOCTEXT("PlayerName", "플레이어"));
			Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
			Name->SetClipping(EWidgetClipping::ClipToBounds);
			AddColumn(Row, Name, 4.f, true);
			AddColumn(Row, Tree.Text(TEXT("Caption_Health"), Style.Caption, LOCTEXT("HealthShort", "체력")));
			// 고정 폭이면 "100"이 옆 캡션 위로 넘친다. 최소 폭으로 열은 맞추고, 넘치면 옆 칸을 민다.
			USizeBox* HealthBox = Sized(Tree, TEXT("Box_Health"), Tree.Text(TEXT("Text_Health"), Style.Body, FText::AsNumber(100)), 0.f, 0.f);
			HealthBox->SetMinDesiredWidth(36.f);
			AddColumn(Row, HealthBox, 4.f);
			AddColumn(Row, Tree.Text(TEXT("Caption_KD"), Style.Caption, LOCTEXT("KillDeathShort", "처치/사망")), 10.f);
			AddColumn(Row, Tree.Text(TEXT("Text_Kills"), Style.Body, FText::AsNumber(0)), 4.f);
			AddColumn(Row, Tree.Text(TEXT("Text_Slash"), Style.Caption, FText::FromString(TEXT("/"))), 2.f);
			AddColumn(Row, Tree.Text(TEXT("Text_Deaths"), Style.Body, FText::AsNumber(0)), 2.f);
			Tree.SetRoot(Row);

			FViewBuilder View(Blueprint);
			const FGuid Entry = View.AddManualViewModel(UCombatRosterEntryViewModel::StaticClass(), TEXT("RosterEntry"));
			View.Bind(Entry, TEXT("PlayerName"), TEXT("Text_Name"), TEXT("Text"));
			View.Bind(Entry, TEXT("TeamColor"), TEXT("Text_Name"), TEXT("ColorAndOpacity"), Conversion(TEXT("ToSlateColor")));
			View.Bind(Entry, TEXT("bIsLocalPlayer"), TEXT("Text_LocalMarker"), TEXT("Visibility"), Conversion(TEXT("VisibleIf")));
			View.Bind(Entry, TEXT("Health"), TEXT("Text_Health"), TEXT("Text"), Conversion(TEXT("RoundToText")));
			View.Bind(Entry, TEXT("Kills"), TEXT("Text_Kills"), TEXT("Text"), Conversion(TEXT("IntToText")));
			View.Bind(Entry, TEXT("Deaths"), TEXT("Text_Deaths"), TEXT("Text"), Conversion(TEXT("IntToText")));
			if (CompileBlueprint(Blueprint))
			{
				SaveAsset(Blueprint);
			}
		}
		return Blueprint->GeneratedClass.Get();
	}

	TSubclassOf<UUserWidget> CreateMetricRow(const FFoundation& Style)
	{
		bool bCreated = false;
		UWidgetBlueprint* Blueprint =
			CreateOrLoadWidgetBlueprint(UCombatListEntryWidget::StaticClass(), HUDFolder, TEXT("WBP_MetricRow"), bCreated);
		if (bCreated)
		{
			FTreeBuilder Tree(Blueprint);
			UHorizontalBox* Row = Tree.Add<UHorizontalBox>(TEXT("Row"));
			AddColumn(Row, Tree.Text(TEXT("Text_Label"), Style.Caption, LOCTEXT("MetricLabel", "지표")), 0.f, true);
			const TCHAR* Values[] = {TEXT("Current"), TEXT("Average"), TEXT("Minimum"), TEXT("Maximum")};
			for (const TCHAR* Value : Values)
			{
				const FString TextName = FString::Printf(TEXT("Text_%s"), Value);
				UCommonTextBlock* Number = Tree.Text(*TextName, Style.Body, FText::FromString(TEXT("--")));
				Number->SetJustification(ETextJustify::Right);
				AddColumn(Row, Sized(Tree, *FString::Printf(TEXT("Box_%s"), Value), Number, 56.f, 0.f), 4.f);
			}
			Tree.SetRoot(Row);

			FViewBuilder View(Blueprint);
			const FGuid Metric = View.AddManualViewModel(UCombatMetricRowViewModel::StaticClass(), TEXT("MetricRow"));
			View.Bind(Metric, TEXT("Label"), TEXT("Text_Label"), TEXT("Text"));
			for (const TCHAR* Value : Values)
			{
				View.Bind(Metric, Value, *FString::Printf(TEXT("Text_%s"), Value), TEXT("Text"), Conversion(TEXT("OneDecimalToText")));
			}
			if (CompileBlueprint(Blueprint))
			{
				SaveAsset(Blueprint);
			}
		}
		return Blueprint->GeneratedClass.Get();
	}

	void CreateGameHUD(const FFoundation& Style, TSubclassOf<UUserWidget> RosterEntry, TSubclassOf<UUserWidget> MetricRow)
	{
		bool bCreated = false;
		UWidgetBlueprint* Blueprint =
			CreateOrLoadWidgetBlueprint(UCombatActivatableWidget::StaticClass(), HUDFolder, TEXT("WBP_GameHUD"), bCreated);
		if (!bCreated)
		{
			return;
		}
		FTreeBuilder Tree(Blueprint);
		UCanvasPanel* Canvas = Tree.Add<UCanvasPanel>(TEXT("Canvas"));
		Tree.SetRoot(Canvas);

		// 조준점: 가운데 4방향 막대.
		{
			UOverlay* Cross = Tree.Add<UOverlay>(TEXT("Overlay_Crosshair"));
			struct FBar { const TCHAR* Name; FVector2D Size; EHorizontalAlignment H; EVerticalAlignment V; };
			const FBar Bars[] = {
				{TEXT("Image_CrossTop"), FVector2D(2.f, 8.f), HAlign_Center, VAlign_Top},
				{TEXT("Image_CrossBottom"), FVector2D(2.f, 8.f), HAlign_Center, VAlign_Bottom},
				{TEXT("Image_CrossLeft"), FVector2D(8.f, 2.f), HAlign_Left, VAlign_Center},
				{TEXT("Image_CrossRight"), FVector2D(8.f, 2.f), HAlign_Right, VAlign_Center},
			};
			for (const FBar& Bar : Bars)
			{
				UImage* Image = Tree.Add<UImage>(Bar.Name);
				FSlateBrush Brush;
				Brush.ImageSize = Bar.Size;
				Brush.TintColor = FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.9f));
				Image->SetBrush(Brush);
				UOverlaySlot* Slot = Cross->AddChildToOverlay(Image);
				Slot->SetHorizontalAlignment(Bar.H);
				Slot->SetVerticalAlignment(Bar.V);
			}
			USizeBox* Box = Sized(Tree, TEXT("Crosshair"), Cross, 26.f, 26.f);
			PlaceOnCanvas(Canvas, Box, FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
		}

		// 사망 안내.
		PlaceOnCanvas(Canvas, Tree.Text(TEXT("Text_Dead"), Style.Body, LOCTEXT("Dead", "사망했습니다 · 재생성 대기 중")),
			FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.f), FVector2D(0.f, 40.f));

		// 상단 가운데: 팀 점수와 승리 배너.
		{
			UVerticalBox* Column = Tree.Add<UVerticalBox>(TEXT("Column_Score"));
			UHorizontalBox* Score = Tree.Add<UHorizontalBox>(TEXT("Row_Score"));
			UCommonTextBlock* Red = Tree.Text(TEXT("Text_RedScore"), Style.Value, FText::AsNumber(0));
			Red->SetColorAndOpacity(FSlateColor(Palette::RedTeam));
			UCommonTextBlock* Blue = Tree.Text(TEXT("Text_BlueScore"), Style.Value, FText::AsNumber(0));
			Blue->SetColorAndOpacity(FSlateColor(Palette::BlueTeam));
			AddColumn(Score, Red, 0.f);
			AddColumn(Score, Tree.Text(TEXT("Text_ScoreColon"), Style.Value, FText::FromString(TEXT(":"))), 12.f);
			AddColumn(Score, Blue, 12.f);
			UHorizontalBox* Goal = Tree.Add<UHorizontalBox>(TEXT("Row_ScoreGoal"));
			AddColumn(Goal, Tree.Text(TEXT("Caption_ScoreToWin"), Style.Caption, LOCTEXT("ScoreToWin", "목표 점수")), 0.f);
			AddColumn(Goal, Tree.Text(TEXT("Text_ScoreToWin"), Style.Caption, FText::AsNumber(0)), 4.f);
			AddRow(Column, Score, 0.f)->SetHorizontalAlignment(HAlign_Center);
			AddRow(Column, Goal, 0.f)->SetHorizontalAlignment(HAlign_Center);
			UCommonTextBlock* Winner = Tree.Text(TEXT("Text_Winner"), Style.Value, LOCTEXT("Winner", "승리"));
			AddRow(Column, Winner, 12.f)->SetHorizontalAlignment(HAlign_Center);
			PlaceOnCanvas(Canvas, Column, FVector2D(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.f, 18.f));
		}

		// 좌상단: 네트워크 상태 요약과 로스터.
		{
			UBorder* Panel = Tree.Panel(TEXT("Panel_Status"));
			UVerticalBox* Column = Tree.Add<UVerticalBox>(TEXT("Column_Status"));
			Panel->SetContent(Column);
			AddRow(Column, Tree.Text(TEXT("Heading_Status"), Style.Heading, LOCTEXT("StatusHeading", "현재 상태")), 0.f);
			AddRow(Column, Tree.Text(TEXT("Text_NetMode"), Style.Caption, FText::GetEmpty()));
			UHorizontalBox* Net = Tree.Add<UHorizontalBox>(TEXT("Row_Net"));
			AddColumn(Net, Tree.Text(TEXT("Caption_Rtt"), Style.Caption, LOCTEXT("Rtt", "왕복")), 0.f);
			AddColumn(Net, Tree.Text(TEXT("Text_Rtt"), Style.Body, FText::FromString(TEXT("0 ms"))), 4.f);
			AddColumn(Net, Tree.Text(TEXT("Caption_Fps"), Style.Caption, LOCTEXT("Fps", "프레임")), 14.f);
			AddColumn(Net, Tree.Text(TEXT("Text_Fps"), Style.Body, FText::FromString(TEXT("0 fps"))), 4.f);
			AddRow(Column, Net);
			UHorizontalBox* Condition = Tree.Add<UHorizontalBox>(TEXT("Row_Condition"));
			AddColumn(Condition, Tree.Text(TEXT("Caption_Lag"), Style.Caption, LOCTEXT("Lag", "지연(편도)")), 0.f);
			AddColumn(Condition, Tree.Text(TEXT("Text_Lag"), Style.Body, FText::FromString(TEXT("0 ms"))), 4.f);
			AddColumn(Condition, Tree.Text(TEXT("Caption_Rewind"), Style.Caption, LOCTEXT("Rewind", "리와인드")), 14.f);
			AddColumn(Condition, Tree.Text(TEXT("Text_Rewind"), Style.Body, FText::GetEmpty()), 4.f);
			AddRow(Column, Condition);
			AddRow(Column, Tree.Text(TEXT("Caption_PanelHint"), Style.Caption,
				LOCTEXT("PanelHint", "Tab 상세 지표 · 1 실험 조작")), 6.f);
			UListView* Roster = Tree.Add<UListView>(TEXT("List_Roster"));
			SetClassProperty(Roster, TEXT("EntryWidgetClass"), RosterEntry);
			Roster->SetSelectionMode(ESelectionMode::None);
			AddRow(Column, Tree.Text(TEXT("Heading_Roster"), Style.Heading, LOCTEXT("RosterHeading", "플레이어")), 10.f);
			AddRow(Column, Sized(Tree, TEXT("Box_Roster"), Roster, 360.f, 150.f));
			PlaceOnCanvas(Canvas, Panel, FVector2D(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(18.f, 18.f));
		}

		// 좌하단: 조작 안내, 팀·체력·전적.
		{
			UVerticalBox* Column = Tree.Add<UVerticalBox>(TEXT("Column_Vitals"));
			AddRow(Column, Tree.Text(TEXT("Caption_ControlsMove"), Style.Caption,
				LOCTEXT("ControlsMove", "WASD 이동 · 마우스 조준 · Space 점프")), 0.f);
			AddRow(Column, Tree.Text(TEXT("Caption_ControlsFire"), Style.Caption,
				LOCTEXT("ControlsFire", "좌클릭 발사 · 우클릭 정조준 · R 재장전 · B 단발/연사")), 2.f);
			UBorder* Panel = Tree.Panel(TEXT("Panel_Vitals"));
			UVerticalBox* Inner = Tree.Add<UVerticalBox>(TEXT("Column_VitalsInner"));
			Panel->SetContent(Inner);
			UHorizontalBox* Header = Tree.Add<UHorizontalBox>(TEXT("Row_VitalsHeader"));
			AddColumn(Header, Tree.Text(TEXT("Text_Team"), Style.Heading, LOCTEXT("Team", "팀")), 0.f, true);
			AddColumn(Header, Tree.Text(TEXT("Caption_Health"), Style.Caption, LOCTEXT("Health", "체력")));
			AddColumn(Header, Tree.Text(TEXT("Text_Health"), Style.Body, FText::AsNumber(100)), 4.f);
			AddRow(Inner, Header, 0.f);
			UProgressBar* Bar = Tree.Add<UProgressBar>(TEXT("Bar_Health"));
			FProgressBarStyle BarStyle = Bar->GetWidgetStyle();
			BarStyle.BackgroundImage = MakeRoundedBrush(Palette::Track, 2.f);
			BarStyle.FillImage = MakeRoundedBrush(FLinearColor::White, 2.f);
			Bar->SetWidgetStyle(BarStyle);
			Bar->SetPercent(1.f);
			AddRow(Inner, Sized(Tree, TEXT("Box_HealthBar"), Bar, 300.f, 10.f), 6.f);
			UHorizontalBox* Score = Tree.Add<UHorizontalBox>(TEXT("Row_KD"));
			AddColumn(Score, Tree.Text(TEXT("Caption_Kills"), Style.Caption, LOCTEXT("Kills", "처치")), 0.f);
			AddColumn(Score, Tree.Text(TEXT("Text_Kills"), Style.Body, FText::AsNumber(0)), 4.f);
			AddColumn(Score, Tree.Text(TEXT("Caption_Deaths"), Style.Caption, LOCTEXT("Deaths", "사망")), 14.f);
			AddColumn(Score, Tree.Text(TEXT("Text_Deaths"), Style.Body, FText::AsNumber(0)), 4.f);
			AddRow(Inner, Score, 6.f);
			AddRow(Column, Panel, 8.f);
			PlaceOnCanvas(Canvas, Column, FVector2D(0.f, 1.f), FVector2D(0.f, 1.f), FVector2D(18.f, -18.f));
		}

		// 우하단: 탄약과 사격 모드.
		{
			UBorder* Panel = Tree.Panel(TEXT("Panel_Weapon"));
			UVerticalBox* Column = Tree.Add<UVerticalBox>(TEXT("Column_Weapon"));
			Panel->SetContent(Column);
			UHorizontalBox* Ammo = Tree.Add<UHorizontalBox>(TEXT("Row_Ammo"));
			AddColumn(Ammo, Tree.Text(TEXT("Text_Magazine"), Style.Value, FText::AsNumber(0)), 0.f);
			AddColumn(Ammo, Tree.Text(TEXT("Text_AmmoSlash"), Style.Body, FText::FromString(TEXT("/"))), 8.f);
			AddColumn(Ammo, Tree.Text(TEXT("Text_Reserve"), Style.Body, FText::AsNumber(0)), 8.f);
			AddRow(Column, Ammo, 0.f)->SetHorizontalAlignment(HAlign_Right);
			UHorizontalBox* Mode = Tree.Add<UHorizontalBox>(TEXT("Row_FireMode"));
			UCommonTextBlock* Reloading = Tree.Text(TEXT("Text_Reloading"), Style.Body, LOCTEXT("Reloading", "재장전 중"));
			Reloading->SetColorAndOpacity(FSlateColor(Palette::Warning));
			AddColumn(Mode, Reloading, 0.f);
			AddColumn(Mode, Tree.Text(TEXT("Text_FireMode"), Style.Caption, FText::GetEmpty()), 10.f);
			AddRow(Column, Mode)->SetHorizontalAlignment(HAlign_Right);
			PlaceOnCanvas(Canvas, Panel, FVector2D(1.f, 1.f), FVector2D(1.f, 1.f), FVector2D(-18.f, -18.f));
		}

		// 하단 가운데: 실험 알림.
		{
			UCommonTextBlock* Notice = Tree.Text(TEXT("Text_Notice"), Style.Body, FText::GetEmpty());
			Notice->SetColorAndOpacity(FSlateColor(Palette::Warning));
			PlaceOnCanvas(Canvas, Notice, FVector2D(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -120.f));
		}

		// 우측: 상세 텔레메트리 패널(Tab).
		{
			UBorder* Panel = Tree.Panel(TEXT("Panel_Telemetry"));
			UVerticalBox* Column = Tree.Add<UVerticalBox>(TEXT("Column_Telemetry"));
			Panel->SetContent(Column);
			AddRow(Column, Tree.Text(TEXT("Heading_Telemetry"), Style.Heading, LOCTEXT("TelemetryHeading", "실시간 실험 지표")), 0.f);
			AddRow(Column, Tree.Text(TEXT("Caption_NetGraph"), Style.Caption,
				LOCTEXT("NetGraph", "왕복(하늘색) · 프레임(노랑)")), 8.f);
			UCombatTelemetryGraphWidget* NetGraph = Tree.Add<UCombatTelemetryGraphWidget>(TEXT("Graph_Network"));
			AddRow(Column, Sized(Tree, TEXT("Box_NetGraph"), NetGraph, 0.f, 120.f), 4.f);
			AddRow(Column, Tree.Text(TEXT("Caption_ShotGraph"), Style.Caption,
				LOCTEXT("ShotGraph", "사격 응답 · 되감기 (초록 명중 · 회색 빗나감 · 빨강 거절 · 하늘 되감기)")), 8.f);
			UCombatTelemetryGraphWidget* ShotGraph = Tree.Add<UCombatTelemetryGraphWidget>(TEXT("Graph_Shots"));
			if (FProperty* GraphKind = FindFProperty<FProperty>(UCombatTelemetryGraphWidget::StaticClass(), TEXT("GraphKind")))
			{
				*GraphKind->ContainerPtrToValuePtr<uint8>(ShotGraph) = static_cast<uint8>(ECombatTelemetryGraph::ShotBars);
			}
			AddRow(Column, Sized(Tree, TEXT("Box_ShotGraph"), ShotGraph, 0.f, 120.f), 4.f);

			UHorizontalBox* Header = Tree.Add<UHorizontalBox>(TEXT("Row_MetricHeader"));
			AddColumn(Header, Tree.Text(TEXT("Caption_Metric"), Style.Caption, LOCTEXT("Metric", "지표 (ms)")), 0.f, true);
			const TPair<const TCHAR*, FText> Columns[] = {
				{TEXT("Caption_Current"), LOCTEXT("Current", "현재")},
				{TEXT("Caption_Average"), LOCTEXT("Average", "평균")},
				{TEXT("Caption_Minimum"), LOCTEXT("Minimum", "최소")},
				{TEXT("Caption_Maximum"), LOCTEXT("Maximum", "최대")},
			};
			for (const TPair<const TCHAR*, FText>& HeaderColumn : Columns)
			{
				UCommonTextBlock* Caption = Tree.Text(HeaderColumn.Key, Style.Caption, HeaderColumn.Value);
				Caption->SetJustification(ETextJustify::Right);
				AddColumn(Header, Sized(Tree, *FString::Printf(TEXT("Box_%s"), HeaderColumn.Key), Caption, 56.f, 0.f), 4.f);
			}
			AddRow(Column, Header, 10.f);
			UListView* Metrics = Tree.Add<UListView>(TEXT("List_Metrics"));
			SetClassProperty(Metrics, TEXT("EntryWidgetClass"), MetricRow);
			Metrics->SetSelectionMode(ESelectionMode::None);
			AddRow(Column, Sized(Tree, TEXT("Box_Metrics"), Metrics, 0.f, 150.f), 2.f);

			UHorizontalBox* Shots = Tree.Add<UHorizontalBox>(TEXT("Row_Shots"));
			const TPair<const TCHAR*, FText> ShotColumns[] = {
				{TEXT("Submitted"), LOCTEXT("Submitted", "요청")},
				{TEXT("Accepted"), LOCTEXT("Accepted", "승인")},
				{TEXT("Rejected"), LOCTEXT("Rejected", "거절")},
				{TEXT("Hits"), LOCTEXT("Hits", "명중")},
				{TEXT("HitRate"), LOCTEXT("HitRate", "명중률")},
			};
			for (const TPair<const TCHAR*, FText>& ShotColumn : ShotColumns)
			{
				AddColumn(Shots, Tree.Text(*FString::Printf(TEXT("Caption_%s"), ShotColumn.Key), Style.Caption, ShotColumn.Value),
					ShotColumn.Key == ShotColumns[0].Key ? 0.f : 12.f);
				AddColumn(Shots, Tree.Text(*FString::Printf(TEXT("Text_%s"), ShotColumn.Key), Style.Body, FText::AsNumber(0)), 4.f);
			}
			AddRow(Column, Shots, 8.f);
			AddRow(Column, Tree.Text(TEXT("Text_LastShot"), Style.Caption, FText::GetEmpty()), 4.f);
			AddRow(Column, Tree.Text(TEXT("Text_ScenarioProgress"), Style.Body, FText::GetEmpty()), 4.f);
			USizeBox* Box = Sized(Tree, TEXT("Box_Telemetry"), Panel, 430.f, 0.f);
			PlaceOnCanvas(Canvas, Box, FVector2D(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-18.f, 18.f));
		}

		FViewBuilder View(Blueprint);
		const FGuid Player = View.AddResolvedViewModel(UCombatPlayerViewModel::StaticClass(), TEXT("Player"));
		const FGuid Match = View.AddResolvedViewModel(UCombatMatchViewModel::StaticClass(), TEXT("Match"));
		const FGuid Experiment = View.AddResolvedViewModel(UCombatExperimentViewModel::StaticClass(), TEXT("Experiment"));
		const FGuid Telemetry = View.AddResolvedViewModel(UCombatTelemetryViewModel::StaticClass(), TEXT("Telemetry"));

		View.Bind(Player, TEXT("bCrosshairVisible"), TEXT("Crosshair"), TEXT("Visibility"), Conversion(TEXT("VisibleIf")));
		View.Bind(Player, TEXT("bIsDead"), TEXT("Text_Dead"), TEXT("Visibility"), Conversion(TEXT("VisibleIf")));
		View.Bind(Player, TEXT("TeamName"), TEXT("Text_Team"), TEXT("Text"));
		View.Bind(Player, TEXT("TeamColor"), TEXT("Text_Team"), TEXT("ColorAndOpacity"), Conversion(TEXT("ToSlateColor")));
		View.Bind(Player, TEXT("Health"), TEXT("Text_Health"), TEXT("Text"), Conversion(TEXT("RoundToText")));
		View.Bind(Player, TEXT("GetHealthPercent"), TEXT("Bar_Health"), TEXT("Percent"));
		View.Bind(Player, TEXT("TeamColor"), TEXT("Bar_Health"), TEXT("FillColorAndOpacity"));
		View.Bind(Player, TEXT("Kills"), TEXT("Text_Kills"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Player, TEXT("Deaths"), TEXT("Text_Deaths"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Player, TEXT("bHasWeapon"), TEXT("Panel_Weapon"), TEXT("Visibility"), Conversion(TEXT("VisibleIf")));
		View.Bind(Player, TEXT("MagazineAmmo"), TEXT("Text_Magazine"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Player, TEXT("ReserveAmmo"), TEXT("Text_Reserve"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Player, TEXT("bReloading"), TEXT("Text_Reloading"), TEXT("Visibility"), Conversion(TEXT("VisibleIf")));
		View.Bind(Player, TEXT("bAutomaticFire"), TEXT("Text_FireMode"), TEXT("Text"), Conversion(TEXT("FireModeToText")));

		View.Bind(Match, TEXT("RedScore"), TEXT("Text_RedScore"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Match, TEXT("BlueScore"), TEXT("Text_BlueScore"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Match, TEXT("ScoreToWin"), TEXT("Text_ScoreToWin"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Match, TEXT("bMatchEnded"), TEXT("Text_Winner"), TEXT("Visibility"), Conversion(TEXT("VisibleIf")));
		View.Bind(Match, TEXT("WinnerText"), TEXT("Text_Winner"), TEXT("Text"));
		View.Bind(Match, TEXT("WinnerColor"), TEXT("Text_Winner"), TEXT("ColorAndOpacity"), Conversion(TEXT("ToSlateColor")));
		View.Bind(Match, TEXT("Roster"), TEXT("List_Roster"), TEXT("BP_SetListItems"));

		View.Bind(Experiment, TEXT("NetModeText"), TEXT("Text_NetMode"), TEXT("Text"));
		View.Bind(Experiment, TEXT("PacketLagMs"), TEXT("Text_Lag"), TEXT("Text"), Conversion(TEXT("LagMsToText")));
		View.Bind(Experiment, TEXT("bRewindEnabled"), TEXT("Text_Rewind"), TEXT("Text"), Conversion(TEXT("OnOffToText")));
		View.Bind(Experiment, TEXT("NoticeText"), TEXT("Text_Notice"), TEXT("Text"));
		View.Bind(Experiment, TEXT("NoticeText"), TEXT("Text_Notice"), TEXT("Visibility"), Conversion(TEXT("VisibleIfNotEmpty")));
		View.Bind(Experiment, TEXT("bPanelOpen"), TEXT("Box_Telemetry"), TEXT("Visibility"), Conversion(TEXT("VisibleIf")));
		View.Bind(Experiment, TEXT("ScenarioProgressText"), TEXT("Text_ScenarioProgress"), TEXT("Text"));

		View.Bind(Telemetry, TEXT("CurrentRttMs"), TEXT("Text_Rtt"), TEXT("Text"), Conversion(TEXT("MillisecondsToText")));
		View.Bind(Telemetry, TEXT("CurrentFps"), TEXT("Text_Fps"), TEXT("Text"), Conversion(TEXT("FramesPerSecondToText")));
		View.Bind(Telemetry, TEXT("MetricRows"), TEXT("List_Metrics"), TEXT("BP_SetListItems"));
		View.Bind(Telemetry, TEXT("TotalSubmitted"), TEXT("Text_Submitted"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Telemetry, TEXT("TotalAccepted"), TEXT("Text_Accepted"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Telemetry, TEXT("TotalRejected"), TEXT("Text_Rejected"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Telemetry, TEXT("TotalHits"), TEXT("Text_Hits"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Telemetry, TEXT("HitRatePercent"), TEXT("Text_HitRate"), TEXT("Text"), Conversion(TEXT("PercentToText")));
		View.Bind(Telemetry, TEXT("LastShotText"), TEXT("Text_LastShot"), TEXT("Text"));

		if (CompileBlueprint(Blueprint))
		{
			SaveAsset(Blueprint);
		}
	}

	void CreateExperimentControls(const FFoundation& Style)
	{
		bool bCreated = false;
		UWidgetBlueprint* Blueprint = CreateOrLoadWidgetBlueprint(
			UCombatExperimentControlsWidget::StaticClass(), MenusFolder, TEXT("WBP_ExperimentControls"), bCreated);
		if (!bCreated)
		{
			return;
		}
		FTreeBuilder Tree(Blueprint);
		UCanvasPanel* Canvas = Tree.Add<UCanvasPanel>(TEXT("Canvas"));
		Tree.SetRoot(Canvas);
		UBorder* Panel = Tree.Panel(TEXT("Panel_Controls"), 16.f);
		UVerticalBox* Column = Tree.Add<UVerticalBox>(TEXT("Column_Controls"));
		Panel->SetContent(Column);
		PlaceOnCanvas(Canvas, Sized(Tree, TEXT("Box_Controls"), Panel, 480.f, 0.f), FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.5f),
			FVector2D::ZeroVector);

		UHorizontalBox* Title = Tree.Add<UHorizontalBox>(TEXT("Row_Title"));
		AddColumn(Title, Tree.Text(TEXT("Heading_Controls"), Style.Heading, LOCTEXT("ControlsHeading", "실험 조작")), 0.f, true);
		AddColumn(Title, Tree.Text(TEXT("Caption_CloseHint"), Style.Caption, LOCTEXT("CloseHint", "1 / Tab 닫기")));
		AddRow(Column, Title, 0.f);

		// 라벨 + 버튼들 + 현재 값으로 이루어진 한 줄.
		auto AddSettingRow = [&](const TCHAR* RowName, const FText& Label, TArray<UWidget*> Widgets)
		{
			UHorizontalBox* Row = Tree.Add<UHorizontalBox>(RowName);
			AddColumn(Row, Sized(Tree, *FString::Printf(TEXT("Box_%s"), RowName),
				Tree.Text(*FString::Printf(TEXT("Caption_%s"), RowName), Style.Caption, Label), 110.f, 0.f), 0.f);
			for (UWidget* Widget : Widgets)
			{
				AddColumn(Row, Widget, 6.f);
			}
			AddRow(Column, Row, 8.f);
		};
		auto Button = [&](const TCHAR* Name, const FText& Label) { return Tree.Button(Name, Style.Button, Label); };
		auto Value = [&](const TCHAR* Name) { return Tree.Text(Name, Style.Body, FText::GetEmpty()); };
		auto Section = [&](const TCHAR* Name, const FText& Label)
		{ AddRow(Column, Tree.Text(Name, Style.Heading, Label), 14.f); };

		Section(TEXT("Heading_Rewind"), LOCTEXT("RewindSection", "리와인드 보정과 지연"));
		AddSettingRow(TEXT("Row_Rewind"), LOCTEXT("RewindLabel", "리와인드"),
			{Button(TEXT("DefaultFocusWidget"), LOCTEXT("TurnOn", "켜기")), Button(TEXT("Btn_RewindOff"), LOCTEXT("TurnOff", "끄기")),
				Value(TEXT("Text_Rewind"))});
		AddSettingRow(TEXT("Row_Lag"), LOCTEXT("LagLabel", "지연(편도)"),
			{Button(TEXT("Btn_LagDown"), FText::FromString(TEXT("-"))), Value(TEXT("Text_Lag")),
				Button(TEXT("Btn_LagUp"), FText::FromString(TEXT("+")))});
		AddSettingRow(TEXT("Row_Reset"), LOCTEXT("MetricsLabel", "측정값"),
			{Button(TEXT("Btn_ResetMetrics"), LOCTEXT("ResetMetrics", "측정 초기화"))});

		Section(TEXT("Heading_Scenario"), LOCTEXT("ScenarioSection", "실험 설정"));
		AddSettingRow(TEXT("Row_Kind"), LOCTEXT("KindLabel", "종류"),
			{Button(TEXT("Btn_Baseline"), LOCTEXT("Baseline", "기준")), Button(TEXT("Btn_Comparison"), LOCTEXT("Comparison", "비교")),
				Value(TEXT("Text_Kind"))});
		AddSettingRow(TEXT("Row_Target"), LOCTEXT("TargetLabel", "표적"),
			{Button(TEXT("Btn_TargetStill"), LOCTEXT("TargetStill", "정지")),
				Button(TEXT("Btn_TargetMoving"), LOCTEXT("TargetMoving", "이동")), Value(TEXT("Text_Target"))});
		AddSettingRow(TEXT("Row_Misses"), LOCTEXT("MissesLabel", "의도적 빗맞힘"),
			{Button(TEXT("Btn_MissesOff"), LOCTEXT("MissesOff", "끄기")), Button(TEXT("Btn_MissesOn"), LOCTEXT("MissesOn", "켜기")),
				Value(TEXT("Text_Misses"))});
		AddSettingRow(TEXT("Row_Distance"), LOCTEXT("DistanceLabel", "거리"),
			{Button(TEXT("Btn_DistanceDown"), FText::FromString(TEXT("-"))), Value(TEXT("Text_Distance")),
				Button(TEXT("Btn_DistanceUp"), FText::FromString(TEXT("+")))});
		AddSettingRow(TEXT("Row_Shots"), LOCTEXT("ShotsLabel", "발사 수 / 구간"),
			{Button(TEXT("Btn_ShotsDown"), FText::FromString(TEXT("-"))), Value(TEXT("Text_Shots")),
				Button(TEXT("Btn_ShotsUp"), FText::FromString(TEXT("+")))});
		AddSettingRow(TEXT("Row_Repetitions"), LOCTEXT("RepetitionsLabel", "반복 / 모드"),
			{Button(TEXT("Btn_RepetitionsDown"), FText::FromString(TEXT("-"))), Value(TEXT("Text_Repetitions")),
				Button(TEXT("Btn_RepetitionsUp"), FText::FromString(TEXT("+")))});
		AddSettingRow(TEXT("Row_Plan"), LOCTEXT("PlanLabel", "예정"),
			{Tree.Text(TEXT("Caption_Passes"), Style.Caption, LOCTEXT("Passes", "구간")), Value(TEXT("Text_Passes")),
				Tree.Text(TEXT("Caption_PlannedShots"), Style.Caption, LOCTEXT("PlannedShots", "총 발수")),
				Value(TEXT("Text_PlannedShots"))});
		AddSettingRow(TEXT("Row_Run"), LOCTEXT("RunLabel", "실행"),
			{Button(TEXT("Btn_Start"), LOCTEXT("Start", "시작")), Button(TEXT("Btn_Stop"), LOCTEXT("Stop", "중지"))});
		AddRow(Column, Tree.Text(TEXT("Text_Progress"), Style.Body, FText::GetEmpty()), 10.f);
		UCommonTextBlock* Notice = Tree.Text(TEXT("Text_Notice"), Style.Body, FText::GetEmpty());
		Notice->SetColorAndOpacity(FSlateColor(Palette::Warning));
		AddRow(Column, Notice, 4.f);
		AddRow(Column, Button(TEXT("Btn_Close"), LOCTEXT("Close", "닫기")), 14.f)->SetHorizontalAlignment(HAlign_Right);

		FViewBuilder View(Blueprint);
		const FGuid Experiment = View.AddResolvedViewModel(UCombatExperimentViewModel::StaticClass(), TEXT("Experiment"));
		const TArray<TPair<FName, FString>> True = {{TEXT("bEnabled"), TEXT("true")}};
		const TArray<TPair<FName, FString>> False = {{TEXT("bEnabled"), TEXT("false")}};

		View.OnClicked(TEXT("DefaultFocusWidget"), Experiment, TEXT("SetRewindEnabled"), True);
		View.OnClicked(TEXT("Btn_RewindOff"), Experiment, TEXT("SetRewindEnabled"), False);
		View.OnClicked(TEXT("Btn_LagDown"), Experiment, TEXT("StepLag"), {{TEXT("Direction"), TEXT("-1")}});
		View.OnClicked(TEXT("Btn_LagUp"), Experiment, TEXT("StepLag"), {{TEXT("Direction"), TEXT("1")}});
		View.OnClicked(TEXT("Btn_ResetMetrics"), Experiment, TEXT("ResetMetrics"));
		View.OnClicked(TEXT("Btn_Baseline"), Experiment, TEXT("SelectBaselinePreset"));
		View.OnClicked(TEXT("Btn_Comparison"), Experiment, TEXT("SelectComparisonPreset"));
		View.OnClicked(TEXT("Btn_TargetStill"), Experiment, TEXT("SetMovingTarget"), {{TEXT("bMoving"), TEXT("false")}});
		View.OnClicked(TEXT("Btn_TargetMoving"), Experiment, TEXT("SetMovingTarget"), {{TEXT("bMoving"), TEXT("true")}});
		View.OnClicked(TEXT("Btn_MissesOff"), Experiment, TEXT("SetIntentionalMisses"), False);
		View.OnClicked(TEXT("Btn_MissesOn"), Experiment, TEXT("SetIntentionalMisses"), True);
		View.OnClicked(TEXT("Btn_DistanceDown"), Experiment, TEXT("AdjustDistance"), {{TEXT("Delta"), TEXT("-1")}});
		View.OnClicked(TEXT("Btn_DistanceUp"), Experiment, TEXT("AdjustDistance"), {{TEXT("Delta"), TEXT("1")}});
		View.OnClicked(TEXT("Btn_ShotsDown"), Experiment, TEXT("AdjustShots"), {{TEXT("Delta"), TEXT("-1")}});
		View.OnClicked(TEXT("Btn_ShotsUp"), Experiment, TEXT("AdjustShots"), {{TEXT("Delta"), TEXT("1")}});
		View.OnClicked(TEXT("Btn_RepetitionsDown"), Experiment, TEXT("AdjustRepetitions"), {{TEXT("Delta"), TEXT("-1")}});
		View.OnClicked(TEXT("Btn_RepetitionsUp"), Experiment, TEXT("AdjustRepetitions"), {{TEXT("Delta"), TEXT("1")}});
		View.OnClicked(TEXT("Btn_Start"), Experiment, TEXT("StartScenario"));
		View.OnClicked(TEXT("Btn_Stop"), Experiment, TEXT("StopScenario"));
		View.OnClicked(TEXT("Btn_Close"), Experiment, TEXT("CloseControls"));

		for (const TCHAR* EditButton : {TEXT("DefaultFocusWidget"), TEXT("Btn_RewindOff"), TEXT("Btn_ResetMetrics"),
				 TEXT("Btn_Baseline"), TEXT("Btn_Comparison"), TEXT("Btn_TargetStill"), TEXT("Btn_TargetMoving"),
				 TEXT("Btn_MissesOff"), TEXT("Btn_MissesOn"), TEXT("Btn_DistanceDown"), TEXT("Btn_DistanceUp"),
				 TEXT("Btn_ShotsDown"), TEXT("Btn_ShotsUp"), TEXT("Btn_RepetitionsDown"), TEXT("Btn_RepetitionsUp"),
				 TEXT("Btn_Start")})
		{
			View.Bind(Experiment, TEXT("bCanEdit"), EditButton, TEXT("bIsEnabled"));
		}
		View.Bind(Experiment, TEXT("bCanDecreaseLag"), TEXT("Btn_LagDown"), TEXT("bIsEnabled"));
		View.Bind(Experiment, TEXT("bCanIncreaseLag"), TEXT("Btn_LagUp"), TEXT("bIsEnabled"));
		View.Bind(Experiment, TEXT("bCanStopScenario"), TEXT("Btn_Stop"), TEXT("bIsEnabled"));

		View.Bind(Experiment, TEXT("bRewindEnabled"), TEXT("Text_Rewind"), TEXT("Text"), Conversion(TEXT("OnOffToText")));
		View.Bind(Experiment, TEXT("PacketLagMs"), TEXT("Text_Lag"), TEXT("Text"), Conversion(TEXT("LagMsToText")));
		View.Bind(Experiment, TEXT("bBaselineScenario"), TEXT("Text_Kind"), TEXT("Text"), Conversion(TEXT("ScenarioKindToText")));
		View.Bind(Experiment, TEXT("bMovingTarget"), TEXT("Text_Target"), TEXT("Text"), Conversion(TEXT("TargetMotionToText")));
		View.Bind(Experiment, TEXT("bIntentionalMisses"), TEXT("Text_Misses"), TEXT("Text"), Conversion(TEXT("OnOffToText")));
		View.Bind(Experiment, TEXT("DistanceMeters"), TEXT("Text_Distance"), TEXT("Text"), Conversion(TEXT("MetersToText")));
		View.Bind(Experiment, TEXT("ShotsPerRun"), TEXT("Text_Shots"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Experiment, TEXT("Repetitions"), TEXT("Text_Repetitions"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Experiment, TEXT("PlannedPasses"), TEXT("Text_Passes"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Experiment, TEXT("PlannedShots"), TEXT("Text_PlannedShots"), TEXT("Text"), Conversion(TEXT("IntToText")));
		View.Bind(Experiment, TEXT("ScenarioProgressText"), TEXT("Text_Progress"), TEXT("Text"));
		View.Bind(Experiment, TEXT("NoticeText"), TEXT("Text_Notice"), TEXT("Text"));
		View.Bind(Experiment, TEXT("NoticeText"), TEXT("Text_Notice"), TEXT("Visibility"), Conversion(TEXT("VisibleIfNotEmpty")));

		if (CompileBlueprint(Blueprint))
		{
			SaveAsset(Blueprint);
		}
	}

	// ---------------------------------------------------------------------------------------------
	// 메뉴 화면(메인 메뉴·게임 메뉴·확인 창)

	// 화면 전체를 덮는 반투명 배경. 뒤의 게임 화면을 어둡게 해 메뉴에 시선을 모은다.
	UBorder* Shade(FTreeBuilder& Tree, const TCHAR* Name, float Opacity)
	{
		UBorder* Border = Tree.Add<UBorder>(Name);
		Border->SetBrush(MakeRoundedBrush(FLinearColor(0.f, 0.f, 0.f, Opacity), 0.f));
		return Border;
	}

	// BindWidget으로 C++에 묶이는 위젯은 생성 클래스의 변수여야 한다.
	template <typename T>
	T* Bound(T* Widget)
	{
		Widget->bIsVariable = true;
		return Widget;
	}

	UOverlaySlot* AddCentered(UOverlay* Overlay, UWidget* Widget)
	{
		UOverlaySlot* Slot = Overlay->AddChildToOverlay(Widget);
		Slot->SetHorizontalAlignment(HAlign_Center);
		Slot->SetVerticalAlignment(VAlign_Center);
		return Slot;
	}

	UOverlaySlot* AddFilled(UOverlay* Overlay, UWidget* Widget)
	{
		UOverlaySlot* Slot = Overlay->AddChildToOverlay(Widget);
		Slot->SetHorizontalAlignment(HAlign_Fill);
		Slot->SetVerticalAlignment(VAlign_Fill);
		return Slot;
	}

	void CreateConfirmationDialog(const FFoundation& Style)
	{
		bool bCreated = false;
		UWidgetBlueprint* Blueprint = CreateOrLoadWidgetBlueprint(
			UCombatConfirmationDialog::StaticClass(), MenusFolder, TEXT("WBP_ConfirmationDialog"), bCreated);
		if (!bCreated)
		{
			return;
		}
		FTreeBuilder Tree(Blueprint);
		UOverlay* Root = Tree.Add<UOverlay>(TEXT("Root"));
		Tree.SetRoot(Root);
		AddFilled(Root, Shade(Tree, TEXT("Shade"), 0.6f));
		UBorder* Panel = Tree.Panel(TEXT("Panel_Dialog"), 20.f);
		AddCentered(Root, Sized(Tree, TEXT("Box_Dialog"), Panel, 460.f, 0.f));
		UVerticalBox* Column = Tree.Add<UVerticalBox>(TEXT("Column_Dialog"));
		Panel->SetContent(Column);
		AddRow(Column, Bound(Tree.Text(TEXT("Text_Title"), Style.Heading, LOCTEXT("DialogTitle", "확인"))), 0.f);
		UCommonTextBlock* Body = Bound(Tree.Text(TEXT("Text_Body"), Style.Body, FText::GetEmpty()));
		Body->SetAutoWrapText(true);
		AddRow(Column, Body, 12.f);
		UHorizontalBox* Buttons = Tree.Add<UHorizontalBox>(TEXT("Row_Buttons"));
		AddColumn(Buttons, Tree.Add<USpacer>(TEXT("Spacer_Buttons")), 0.f, true);
		AddColumn(Buttons, Sized(Tree, TEXT("Box_Cancel"),
			Bound(Tree.Button(TEXT("Btn_Cancel"), Style.Button, LOCTEXT("DialogCancel", "취소"))), 110.f, 38.f), 0.f);
		AddColumn(Buttons, Sized(Tree, TEXT("Box_Confirm"),
			Bound(Tree.Button(TEXT("Btn_Confirm"), Style.Button, LOCTEXT("DialogConfirm", "확인"))), 110.f, 38.f), 8.f);
		AddRow(Column, Buttons, 20.f);
		if (CompileBlueprint(Blueprint))
		{
			SaveAsset(Blueprint);
		}
	}

	void CreateMainMenu(const FFoundation& Style)
	{
		bool bCreated = false;
		UWidgetBlueprint* Blueprint =
			CreateOrLoadWidgetBlueprint(UCombatMainMenuWidget::StaticClass(), MenusFolder, TEXT("WBP_MainMenu"), bCreated);
		if (!bCreated)
		{
			return;
		}
		FTreeBuilder Tree(Blueprint);
		UCanvasPanel* Canvas = Tree.Add<UCanvasPanel>(TEXT("Canvas"));
		Tree.SetRoot(Canvas);
		// 왼쪽 띠만 어둡게 해서 오른쪽의 배경 캐릭터는 그대로 보이게 한다.
		UCanvasPanelSlot* ShadeSlot = Canvas->AddChildToCanvas(Shade(Tree, TEXT("Shade_Left"), 0.5f));
		ShadeSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 1.f));
		ShadeSlot->SetOffsets(FMargin(0.f, 0.f, 560.f, 0.f));

		UVerticalBox* Column = Tree.Add<UVerticalBox>(TEXT("Column_Menu"));
		PlaceOnCanvas(Canvas, Column, FVector2D(0.f, 0.5f), FVector2D(0.f, 0.5f), FVector2D(96.f, 0.f));
		AddRow(Column, Tree.Text(TEXT("Text_GameTitle"), Style.Title, LOCTEXT("GameTitle", "LATENCY COMBAT")), 0.f);
		AddRow(Column, Tree.Text(TEXT("Caption_Subtitle"), Style.Caption, LOCTEXT("Subtitle", "지연 보정 멀티플레이 전투 실험")), 2.f);

		const float MenuWidth = 340.f;
		AddRow(Column, Sized(Tree, TEXT("Box_Host"),
			Tree.Button(TEXT("DefaultFocusWidget"), Style.Button, LOCTEXT("Host", "게임 호스트")), MenuWidth, 46.f), 40.f)
			->SetHorizontalAlignment(HAlign_Left);
		AddRow(Column, Tree.Text(TEXT("Caption_Address"), Style.Caption, LOCTEXT("AddressLabel", "서버 주소 (host 또는 host:port)")), 20.f);

		UEditableTextBox* Address = Bound(Tree.Add<UEditableTextBox>(TEXT("Input_Address")));
		FEditableTextBoxStyle AddressStyle = Address->GetWidgetStyle();
		AddressStyle.SetFont(FSlateFontInfo(Style.Font, 14, TEXT("Regular")))
			.SetBackgroundImageNormal(MakeRoundedBrush(Palette::ButtonNormal))
			.SetBackgroundImageHovered(MakeRoundedBrush(Palette::ButtonHovered))
			.SetBackgroundImageFocused(MakeRoundedBrush(Palette::ButtonHovered))
			.SetBackgroundImageReadOnly(MakeRoundedBrush(Palette::ButtonDisabled))
			.SetForegroundColor(FSlateColor(Palette::Text))
			.SetFocusedForegroundColor(FSlateColor(Palette::Text))
			.SetPadding(FMargin(10.f, 8.f));
		Address->SetWidgetStyle(AddressStyle);
		Address->SetHintText(LOCTEXT("AddressHint", "127.0.0.1:7777"));
		UHorizontalBox* JoinRow = Tree.Add<UHorizontalBox>(TEXT("Row_Join"));
		AddColumn(JoinRow, Sized(Tree, TEXT("Box_Address"), Address, MenuWidth - 108.f, 40.f), 0.f);
		AddColumn(JoinRow, Sized(Tree, TEXT("Box_Join"),
			Tree.Button(TEXT("Btn_Join"), Style.Button, LOCTEXT("Join", "참가")), 100.f, 40.f), 8.f);
		AddRow(Column, JoinRow, 6.f)->SetHorizontalAlignment(HAlign_Left);

		AddRow(Column, Sized(Tree, TEXT("Box_Options"),
			Tree.Button(TEXT("Btn_Options"), Style.Button, LOCTEXT("Options", "설정")), MenuWidth, 46.f), 28.f)
			->SetHorizontalAlignment(HAlign_Left);
		AddRow(Column, Sized(Tree, TEXT("Box_Quit"),
			Tree.Button(TEXT("Btn_Quit"), Style.Button, LOCTEXT("Quit", "종료")), MenuWidth, 46.f), 8.f)
			->SetHorizontalAlignment(HAlign_Left);
		UCommonTextBlock* Status = Tree.Text(TEXT("Text_Status"), Style.Body, FText::GetEmpty());
		Status->SetColorAndOpacity(FSlateColor(Palette::Warning));
		Status->SetAutoWrapText(true);
		AddRow(Column, Sized(Tree, TEXT("Box_Status"), Status, MenuWidth, 0.f), 18.f)->SetHorizontalAlignment(HAlign_Left);

		PlaceOnCanvas(Canvas, Tree.Text(TEXT("Caption_Keys"), Style.Caption, LOCTEXT("MenuKeys", "Enter 확인 · Esc 종료")),
			FVector2D(0.f, 1.f), FVector2D(0.f, 1.f), FVector2D(96.f, -40.f));

		FViewBuilder View(Blueprint);
		const FGuid Menu = View.AddResolvedViewModel(UCombatMenuViewModel::StaticClass(), TEXT("Menu"));
		View.OnClicked(TEXT("DefaultFocusWidget"), Menu, TEXT("HostGame"));
		View.OnClicked(TEXT("Btn_Join"), Menu, TEXT("JoinGame"));
		View.OnClicked(TEXT("Btn_Options"), Menu, TEXT("OpenOptions"));
		View.OnClicked(TEXT("Btn_Quit"), Menu, TEXT("RequestQuit"));
		View.Bind(Menu, TEXT("bCanHost"), TEXT("DefaultFocusWidget"), TEXT("bIsEnabled"));
		View.Bind(Menu, TEXT("bCanJoin"), TEXT("Btn_Join"), TEXT("bIsEnabled"));
		View.Bind(Menu, TEXT("StatusText"), TEXT("Text_Status"), TEXT("Text"));
		View.Bind(Menu, TEXT("StatusText"), TEXT("Text_Status"), TEXT("Visibility"), Conversion(TEXT("VisibleIfNotEmpty")));
		if (CompileBlueprint(Blueprint))
		{
			SaveAsset(Blueprint);
		}
	}

	void CreateGameMenu(const FFoundation& Style)
	{
		bool bCreated = false;
		UWidgetBlueprint* Blueprint =
			CreateOrLoadWidgetBlueprint(UCombatGameMenuWidget::StaticClass(), MenusFolder, TEXT("WBP_GameMenu"), bCreated);
		if (!bCreated)
		{
			return;
		}
		FTreeBuilder Tree(Blueprint);
		UOverlay* Root = Tree.Add<UOverlay>(TEXT("Root"));
		Tree.SetRoot(Root);
		AddFilled(Root, Shade(Tree, TEXT("Shade"), 0.55f));
		UBorder* Panel = Tree.Panel(TEXT("Panel_Menu"), 20.f);
		AddCentered(Root, Sized(Tree, TEXT("Box_Menu"), Panel, 380.f, 0.f));
		UVerticalBox* Column = Tree.Add<UVerticalBox>(TEXT("Column_Menu"));
		Panel->SetContent(Column);
		AddRow(Column, Tree.Text(TEXT("Heading_Menu"), Style.Heading, LOCTEXT("GameMenuHeading", "메뉴")), 0.f);
		UCommonTextBlock* Note =
			Tree.Text(TEXT("Caption_Note"), Style.Caption, LOCTEXT("GameMenuNote", "멀티플레이 중에는 메뉴를 열어도 매치가 멈추지 않습니다."));
		Note->SetAutoWrapText(true);
		AddRow(Column, Note, 4.f);
		auto MenuButton = [&](const TCHAR* Name, const TCHAR* BoxName, const FText& Label, float Top)
		{ AddRow(Column, Sized(Tree, BoxName, Tree.Button(Name, Style.Button, Label), 0.f, 44.f), Top); };
		MenuButton(TEXT("DefaultFocusWidget"), TEXT("Box_Resume"), LOCTEXT("Resume", "계속하기"), 20.f);
		MenuButton(TEXT("Btn_Options"), TEXT("Box_Options"), LOCTEXT("Options", "설정"), 8.f);
		MenuButton(TEXT("Btn_MainMenu"), TEXT("Box_MainMenu"), LOCTEXT("ToMainMenu", "메인 메뉴로"), 8.f);
		MenuButton(TEXT("Btn_Quit"), TEXT("Box_Quit"), LOCTEXT("QuitGame", "게임 종료"), 8.f);

		FViewBuilder View(Blueprint);
		const FGuid Menu = View.AddResolvedViewModel(UCombatMenuViewModel::StaticClass(), TEXT("Menu"));
		View.OnClicked(TEXT("DefaultFocusWidget"), Menu, TEXT("ResumeGame"));
		View.OnClicked(TEXT("Btn_Options"), Menu, TEXT("OpenOptions"));
		View.OnClicked(TEXT("Btn_MainMenu"), Menu, TEXT("RequestReturnToMainMenu"));
		View.OnClicked(TEXT("Btn_Quit"), Menu, TEXT("RequestQuit"));
		if (CompileBlueprint(Blueprint))
		{
			SaveAsset(Blueprint);
		}
	}

	// 설정 화면. 메인 메뉴와 게임 메뉴 위에 같은 모양으로 뜬다.
	void CreateOptions(const FFoundation& Style)
	{
		bool bCreated = false;
		UWidgetBlueprint* Blueprint =
			CreateOrLoadWidgetBlueprint(UCombatOptionsWidget::StaticClass(), MenusFolder, TEXT("WBP_Options"), bCreated);
		if (!bCreated)
		{
			return;
		}
		FTreeBuilder Tree(Blueprint);
		UOverlay* Root = Tree.Add<UOverlay>(TEXT("Root"));
		Tree.SetRoot(Root);
		AddFilled(Root, Shade(Tree, TEXT("Shade"), 0.6f));
		// 게임 메뉴 위에 뜨므로 불투명하게, 게임 메뉴 패널(폭 380)보다 넓고 높게 만들어 완전히 덮는다.
		UBorder* Panel = Tree.Panel(TEXT("Panel_Options"), 20.f);
		FSlateBrush PanelBrush = MakeOutlinedPanelBrush();
		PanelBrush.TintColor = FSlateColor(FLinearColor(Palette::Panel.R, Palette::Panel.G, Palette::Panel.B, 1.f));
		Panel->SetBrush(PanelBrush);
		USizeBox* PanelBox = Sized(Tree, TEXT("Box_Options"), Panel, 460.f, 0.f);
		PanelBox->SetMinDesiredHeight(380.f);
		AddCentered(Root, PanelBox);
		UVerticalBox* Column = Tree.Add<UVerticalBox>(TEXT("Column_Options"));
		Panel->SetContent(Column);
		AddRow(Column, Tree.Text(TEXT("Heading_Options"), Style.Heading, LOCTEXT("OptionsHeading", "설정")), 0.f);
		AddRow(Column, Tree.Text(TEXT("Caption_Controls"), Style.Caption, LOCTEXT("OptionsControls", "조작")), 16.f);

		UHorizontalBox* SensitivityRow = Tree.Add<UHorizontalBox>(TEXT("Row_MouseSensitivity"));
		AddColumn(SensitivityRow,
			Tree.Text(TEXT("Text_MouseSensitivity"), Style.Body, LOCTEXT("MouseSensitivity", "마우스 감도")), 0.f, true);
		UCommonTextBlock* Value = Tree.Text(TEXT("Text_MouseSensitivityValue"), Style.Value, FText::FromString(TEXT("1.00")));
		Value->SetColorAndOpacity(FSlateColor(Palette::Accent));
		AddColumn(SensitivityRow, Value, 8.f);
		AddRow(Column, SensitivityRow, 6.f);

		USlider* Slider = Bound(Tree.Add<USlider>(TEXT("Slider_MouseSensitivity")));
		FSlateBrush Thumb = MakeRoundedBrush(Palette::Text, 8.f);
		Thumb.ImageSize = FVector2D(16.f, 16.f);
		FSlateBrush ThumbHovered = MakeRoundedBrush(Palette::Accent, 8.f);
		ThumbHovered.ImageSize = Thumb.ImageSize;
		FSlateBrush ThumbDisabled = MakeRoundedBrush(Palette::Muted, 8.f);
		ThumbDisabled.ImageSize = Thumb.ImageSize;
		FSliderStyle SliderStyle = Slider->GetWidgetStyle();
		SliderStyle.SetNormalBarImage(MakeRoundedBrush(Palette::Track, 2.f))
			.SetHoveredBarImage(MakeRoundedBrush(Palette::PanelLine, 2.f))
			.SetDisabledBarImage(MakeRoundedBrush(Palette::ButtonDisabled, 2.f))
			.SetNormalThumbImage(Thumb)
			.SetHoveredThumbImage(ThumbHovered)
			.SetDisabledThumbImage(ThumbDisabled)
			.SetBarThickness(4.f);
		Slider->SetWidgetStyle(SliderStyle);
		Slider->SetMinValue(UCombatUserSettings::MinMouseSensitivity);
		Slider->SetMaxValue(UCombatUserSettings::MaxMouseSensitivity);
		Slider->SetStepSize(UCombatUserSettings::MouseSensitivityStep);
		Slider->SetValue(UCombatUserSettings::DefaultMouseSensitivity);
		// 키보드는 포커스만 있으면 왼쪽·오른쪽 키로 바로 조절한다(게임패드식 잠금 단계 없음).
		Slider->RequiresControllerLock = false;
		AddRow(Column, Sized(Tree, TEXT("Box_MouseSensitivity"), Slider, 0.f, 32.f), 4.f);
		UCommonTextBlock* Hint = Tree.Text(TEXT("Caption_MouseSensitivity"), Style.Caption,
			LOCTEXT("MouseSensitivityHint", "기본값 1.00 · 끌거나 ←/→ 키로 0.05씩 조절합니다."));
		Hint->SetAutoWrapText(true);
		AddRow(Column, Hint, 2.f);
		AddRow(Column, Tree.Add<USpacer>(TEXT("Spacer_Options")), 0.f)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		AddRow(Column, Sized(Tree, TEXT("Box_Back"),
			Bound(Tree.Button(TEXT("Btn_Back"), Style.Button, LOCTEXT("OptionsBack", "뒤로"))), 0.f, 44.f), 24.f);

		FViewBuilder View(Blueprint);
		const FGuid Menu = View.AddResolvedViewModel(UCombatMenuViewModel::StaticClass(), TEXT("Menu"));
		View.Bind(Menu, TEXT("MouseSensitivityText"), TEXT("Text_MouseSensitivityValue"), TEXT("Text"));
		if (CompileBlueprint(Blueprint))
		{
			SaveAsset(Blueprint);
		}
	}
}

UCombatUIScaffoldCommandlet::UCombatUIScaffoldCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UCombatUIScaffoldCommandlet::Main(const FString& Params)
{
	using namespace CombatUIScaffold;
	const FFoundation Foundation = CreateFoundation();
	if (!Foundation.Button)
	{
		UE_LOG(LogCombatUIScaffold, Error, TEXT("공용 버튼을 만들지 못해 화면 WBP 생성을 중단합니다."));
		return 1;
	}
	CreateRootLayout();
	const TSubclassOf<UUserWidget> RosterEntry = CreateRosterEntry(Foundation);
	const TSubclassOf<UUserWidget> MetricRow = CreateMetricRow(Foundation);
	CreateGameHUD(Foundation, RosterEntry, MetricRow);
	CreateExperimentControls(Foundation);
	CreateConfirmationDialog(Foundation);
	CreateMainMenu(Foundation);
	CreateGameMenu(Foundation);
	CreateOptions(Foundation);
	UE_LOG(LogCombatUIScaffold, Display, TEXT("전투 UI 스캐폴드 완료"));
	return 0;
}

#undef LOCTEXT_NAMESPACE
