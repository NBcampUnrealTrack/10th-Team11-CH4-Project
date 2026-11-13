#include "UI/TGMenuWidget.h"
#include "UI/TGDisplaySettingsWidget.h"
#include "UI/TGSessionSubsystem.h"
#include "UI/TGSoundSubsystem.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CheckBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ConfigCacheIni.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"

#define LOCTEXT_NAMESPACE "TGMenu"

namespace TGMenu
{
	const TCHAR* TitleFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_SongMyung.F_SongMyung");
	const TCHAR* BodyFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_GowunBatang.F_GowunBatang");
	const TCHAR* PaperPath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_panel_paper.T_panel_paper");
	const TCHAR* BannerPath = TEXT("/Game/Taegeuk/UI/Textures/Trans/T_banner_vertical.T_banner_vertical");
	const TCHAR* GlowPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_glow_soft.T_glow_soft");
	const TCHAR* BandPath = TEXT("/Game/Taegeuk/UI/Textures/HUD/T_brush_band.T_brush_band");
	const TCHAR* ButtonInkPath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_button_ink.T_button_ink");
	const TCHAR* CheckPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_check.T_check");
	const TCHAR* CollectionPath = TEXT("/Game/Taegeuk/UI/Materials/MPC_UI.MPC_UI");

	const FLinearColor Paper(0.945f, 0.918f, 0.859f, 1.f);
	const FLinearColor PaperDim(0.72f, 0.69f, 0.63f, 1.f);
	const FLinearColor Ink(0.043f, 0.039f, 0.035f, 1.f);
	const FLinearColor InkSoft(0.32f, 0.29f, 0.26f, 1.f);
	const FLinearColor SealRed(0.42f, 0.045f, 0.035f, 1.f);

	UTextBlock* MakeText(UWidgetTree* Tree, const UObject* Font, int32 Size, const FLinearColor& Color, const FText& Text, ETextJustify::Type Justify = ETextJustify::Left)
	{
		UTextBlock* Block = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetFont(FSlateFontInfo(Font, Size));
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetJustification(Justify);
		Block->SetText(Text);
		return Block;
	}

	// 한지 판
	FSlateBrush PaperBrush()
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(LoadObject<UTexture2D>(nullptr, PaperPath));
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.Margin = FMargin(0.04f);
		return Brush;
	}

	UImage* MakeImage(UWidgetTree* Tree, const TCHAR* Path, const FLinearColor& Tint = FLinearColor::White)
	{
		UImage* Image = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, Path))
		{
			Image->SetBrushFromTexture(Texture);
		}
		Image->SetColorAndOpacity(Tint);
		return Image;
	}

	UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Widget, const FAnchors& Anchors, const FVector2D& Alignment, const FVector2D& Position, const FVector2D& Size)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetAnchors(Anchors);
		Slot->SetAlignment(Alignment);
		Slot->SetPosition(Position);
		Slot->SetSize(Size);
		return Slot;
	}

	// 화면 전체에 채우기
	void Fill(UCanvasPanel* Canvas, UWidget* Widget)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		Slot->SetOffsets(FMargin(0.f));
	}
}

void UTGMenuWidget::ShowPause(const TArray<FText>& StatusValues)
{
	if (Screen != ETGMenuScreen::None)
	{
		return;
	}
	for (int32 Index = 0; Index < StatusValueTexts.Num(); ++Index)
	{
		StatusValueTexts[Index]->SetText(StatusValues.IsValidIndex(Index) ? StatusValues[Index] : FText::FromString(TEXT("—")));
	}
	if (const UTGSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSessionSubsystem>() : nullptr)
	{
		VolumeSlider->SetValue(Session->GetMasterVolume());
		VolumeValueText->SetText(FText::AsPercent(Session->GetMasterVolume()));
		DamageNumbersCheck->SetIsChecked(Session->GetShowDamageNumbers());
	}
	SidePanel->SetActiveWidgetIndex(0);
	bTitleArmed = false;
	HoveredIndex = INDEX_NONE;
	MenuTexts[3]->SetText(LOCTEXT("ToTitle", "처음 화면으로"));
	SetScreen(ETGMenuScreen::Pause);
	UGameplayStatics::SetGamePaused(this, true);
	PlayCue(ETGSoundCue::WindowOpen);
}

void UTGMenuWidget::ShowDeath()
{
	if (Screen == ETGMenuScreen::Clear)
	{
		return;
	}
	if (Screen == ETGMenuScreen::Pause)
	{
		UGameplayStatics::SetGamePaused(this, false);
	}
	SetScreen(ETGMenuScreen::Death);
	SetGrayScreen(true);
}

void UTGMenuWidget::ShowClear(const TArray<FText>& StatLabels, const TArray<FText>& StatValues)
{
	for (int32 Index = 0; Index < ClearValueTexts.Num(); ++Index)
	{
		const bool bUsed = StatValues.IsValidIndex(Index);
		ClearLabelTexts[Index]->SetText(bUsed && StatLabels.IsValidIndex(Index) ? StatLabels[Index] : FText::GetEmpty());
		ClearValueTexts[Index]->SetText(bUsed ? StatValues[Index] : FText::GetEmpty());
	}
	if (Screen == ETGMenuScreen::Pause)
	{
		UGameplayStatics::SetGamePaused(this, false);
	}
	SetGrayScreen(false);
	SetScreen(ETGMenuScreen::Clear);
	PlayCue(ETGSoundCue::Clear);
}

void UTGMenuWidget::CloseScreen()
{
	if (Screen == ETGMenuScreen::Pause)
	{
		UGameplayStatics::SetGamePaused(this, false);
		PlayCue(ETGSoundCue::WindowClose);
	}
	if (Screen == ETGMenuScreen::Death)
	{
		SetGrayScreen(false);
	}
	SetScreen(ETGMenuScreen::None);
}

ETGMenuScreen UTGMenuWidget::GetScreen() const
{
	return Screen;
}

void UTGMenuWidget::GoToTitle()
{
	FString Level = TitleLevel.ToString();
	if (TitleLevel.IsNone())
	{
		// 프로젝트 기본 맵
		FString DefaultMap;
		GConfig->GetString(TEXT("/Script/EngineSettings.GameMapsSettings"), TEXT("GameDefaultMap"), DefaultMap, GEngineIni);
		if (!DefaultMap.Split(TEXT("."), &Level, nullptr))
		{
			Level = DefaultMap;
		}
	}
	// 새 판이라 기록을 비움
	if (UTGSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSessionSubsystem>() : nullptr)
	{
		Session->ResetRecord();
	}
	UGameplayStatics::SetGamePaused(this, false);
	SetGrayScreen(false);
	UGameplayStatics::OpenLevel(this, FName(*Level));
}

void UTGMenuWidget::GoToVillage()
{
	// 판이 이어지므로 기록은 그대로 둠
	UGameplayStatics::SetGamePaused(this, false);
	SetGrayScreen(false);
	UGameplayStatics::OpenLevel(this, VillageLevel.IsNone() ? FName(TEXT("/Game/Taegeuk/Maps/L_VillageWorld")) : VillageLevel);
}

TSharedRef<SWidget> UTGMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetScreen(ETGMenuScreen::None);
}

void UTGMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 일시정지 메뉴: 마우스가 올라간 줄만 밝게 하고 오른쪽으로 조금 밀어냄
	if (Screen != ETGMenuScreen::Pause)
	{
		return;
	}
	int32 NewHovered = INDEX_NONE;
	for (int32 Index = 0; Index < MenuButtons.Num(); ++Index)
	{
		const bool bHover = MenuButtons[Index]->IsHovered();
		MenuTexts[Index]->SetColorAndOpacity(FSlateColor(bHover ? TGMenu::Paper : TGMenu::PaperDim));
		MenuButtons[Index]->SetRenderTranslation(FVector2D(bHover ? 10.f : 0.f, 0.f));
		NewHovered = bHover ? Index : NewHovered;
	}
	if (NewHovered != HoveredIndex)
	{
		HoveredIndex = NewHovered;
		if (HoveredIndex != INDEX_NONE)
		{
			PlayCue(ETGSoundCue::Hover);
		}
	}
}

void UTGMenuWidget::HandleContinue()
{
	CloseScreen();
}

void UTGMenuWidget::HandleControls()
{
	PlayCue(ETGSoundCue::Select);
	SidePanel->SetActiveWidgetIndex(1);
}

void UTGMenuWidget::HandleSettings()
{
	PlayCue(ETGSoundCue::Select);
	SidePanel->SetActiveWidgetIndex(2);
}

void UTGMenuWidget::HandleTitle()
{
	PlayCue(ETGSoundCue::Select);
	// 세이브가 없어서 한 번 더 물음
	if (!bTitleArmed)
	{
		bTitleArmed = true;
		MenuTexts[3]->SetText(LOCTEXT("ToTitleConfirm", "한 번 더 누르면 진행이 사라집니다"));
		return;
	}
	GoToTitle();
}

void UTGMenuWidget::HandleVolumeChanged(float Value)
{
	VolumeValueText->SetText(FText::AsPercent(Value));
	if (UTGSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSessionSubsystem>() : nullptr)
	{
		Session->SetMasterVolume(Value);
	}
}

void UTGMenuWidget::HandleDamageNumbersChanged(bool bIsChecked)
{
	if (UTGSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSessionSubsystem>() : nullptr)
	{
		Session->SetShowDamageNumbers(bIsChecked);
	}
}

void UTGMenuWidget::BuildTree()
{
	DeathTitle = DeathTitle.IsEmpty() ? LOCTEXT("DeathTitle", "사망") : DeathTitle;
	ClearTitle = ClearTitle.IsEmpty() ? LOCTEXT("ClearTitle", "교주 토벌") : ClearTitle;
	ClearSubtitle = ClearSubtitle.IsEmpty() ? LOCTEXT("ClearSub", "강호에 다시 꽃바람이 분다") : ClearSubtitle;

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas"));
	WidgetTree->RootWidget = Canvas;
	BuildPause(Canvas);
	BuildDeath(Canvas);
	BuildClear(Canvas);
}

void UTGMenuWidget::BuildPause(UCanvasPanel* Canvas)
{
	using namespace TGMenu;
	const UObject* TitleFont = LoadObject<UFont>(nullptr, TitleFontPath);
	const UObject* BodyFont = LoadObject<UFont>(nullptr, BodyFontPath);

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PauseRoot"));
	PauseRoot = Root;
	Fill(Canvas, Root);

	// 흐린 배경 + 어둡게
	UBackgroundBlur* Blur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass(), TEXT("PauseBlur"));
	Blur->SetBlurStrength(8.f);
	Fill(Root, Blur);
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PauseDim"));
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.45f));
	Fill(Root, Dim);

	// 왼쪽 세로 먹 띠와 '일시정지'
	UImage* Banner = MakeImage(WidgetTree, BannerPath);
	Place(Root, Banner, FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(110.f, 40.f), FVector2D(170.f, 870.f));
	UTextBlock* BannerText = MakeText(WidgetTree, TitleFont, 64, Paper, LOCTEXT("PauseTitle", "일\n시\n정\n지"), ETextJustify::Center);
	BannerText->SetLineHeightPercentage(0.95f);
	Place(Root, BannerText, FAnchors(0.f, 0.f), FVector2D(0.5f, 0.f), FVector2D(195.f, 140.f), FVector2D(120.f, 380.f));

	// 가운데 메뉴
	UVerticalBox* Menu = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PauseMenu"));
	Place(Root, Menu, FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(330.f, 250.f), FVector2D(560.f, 420.f));
	const TArray<FText> Labels = {
		LOCTEXT("Continue", "계속하기"),
		LOCTEXT("Controls", "조작 안내"),
		LOCTEXT("Settings", "설정"),
		LOCTEXT("ToTitle", "처음 화면으로")
	};
	for (int32 Index = 0; Index < Labels.Num(); ++Index)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle Style = Button->GetStyle();
		Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
		Style.Hovered.DrawAs = ESlateBrushDrawType::Image;
		Style.Hovered.SetResourceObject(LoadObject<UTexture2D>(nullptr, ButtonInkPath));
		Style.Hovered.TintColor = FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.85f));
		Style.Pressed = Style.Hovered;
		Button->SetStyle(Style);
		UTextBlock* Text = MakeText(WidgetTree, TitleFont, Index == 3 ? 34 : 40, PaperDim, Labels[Index]);
		Button->SetContent(Text);
		if (UVerticalBoxSlot* MenuSlot = Menu->AddChildToVerticalBox(Button))
		{
			MenuSlot->SetPadding(FMargin(0.f, 6.f));
			MenuSlot->SetHorizontalAlignment(HAlign_Left);
		}
		MenuButtons.Add(Button);
		MenuTexts.Add(Text);
	}
	MenuButtons[0]->OnClicked.AddDynamic(this, &UTGMenuWidget::HandleContinue);
	MenuButtons[1]->OnClicked.AddDynamic(this, &UTGMenuWidget::HandleControls);
	MenuButtons[2]->OnClicked.AddDynamic(this, &UTGMenuWidget::HandleSettings);
	MenuButtons[3]->OnClicked.AddDynamic(this, &UTGMenuWidget::HandleTitle);

	// 오른쪽 한지 판: 퀘스트 · 레벨 / 조작 안내 / 설정
	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PausePanelSize"));
	PanelSize->SetWidthOverride(560.f);
	PanelSize->SetMinDesiredHeight(0.f);
	Place(Root, PanelSize, FAnchors(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-120.f, 230.f), FVector2D(560.f, 440.f))->SetAutoSize(true);
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PausePanel"));
	Panel->SetBrush(PaperBrush());
	Panel->SetPadding(FMargin(40.f, 34.f, 40.f, 40.f));
	PanelSize->SetContent(Panel);
	SidePanel = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("SidePanel"));
	Panel->SetContent(SidePanel);

	// 0: 퀘스트 · 레벨
	UVerticalBox* Status = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Status"));
	SidePanel->AddChild(Status);
	const TArray<FText> StatusLabels = {
		LOCTEXT("StQuest", "퀘스트"),
		LOCTEXT("StLevel", "레벨")
	};
	for (const FText& Label : StatusLabels)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(MakeText(WidgetTree, BodyFont, 19, InkSoft, Label));
		LabelSlot->SetPadding(FMargin(0.f, 2.f, 24.f, 0.f));
		UTextBlock* Value = MakeText(WidgetTree, BodyFont, 21, Ink, FText::GetEmpty(), ETextJustify::Right);
		Value->SetAutoWrapText(true);
		UHorizontalBoxSlot* ValueSlot = Row->AddChildToHorizontalBox(Value);
		ValueSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ValueSlot->SetHorizontalAlignment(HAlign_Right);
		StatusValueTexts.Add(Value);
		Status->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 7.f));
	}

	// 1: 조작 안내
	UVerticalBox* Controls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Controls"));
	SidePanel->AddChild(Controls);
	Controls->AddChildToVerticalBox(MakeText(WidgetTree, TitleFont, 28, Ink, LOCTEXT("ControlsTitle", "조작 안내")))->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	const TArray<TPair<FText, FText>> Keys = {
		{ LOCTEXT("KMove", "WASD"), LOCTEXT("KMoveD", "이동") },
		{ LOCTEXT("KAttack", "좌클릭"), LOCTEXT("KAttackD", "기본 공격 (3단)") },
		{ LOCTEXT("KParry", "우클릭"), LOCTEXT("KParryD", "패링") },
		{ LOCTEXT("KDodge", "Shift"), LOCTEXT("KDodgeD", "회피") },
		{ LOCTEXT("KQ", "Q · E"), LOCTEXT("KQD", "발도 · 먹 쿠나이") },
		{ LOCTEXT("KR", "R"), LOCTEXT("KRD", "각성 (각성 중 다시 R은 파이널 어택)") },
		{ LOCTEXT("KV", "V · I"), LOCTEXT("KVD", "호리병 · 장비 창") }
	};
	for (const TPair<FText, FText>& Key : Keys)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UHorizontalBoxSlot* KeySlot = Row->AddChildToHorizontalBox(MakeText(WidgetTree, BodyFont, 19, Ink, Key.Key));
		KeySlot->SetPadding(FMargin(0.f, 0.f, 24.f, 0.f));
		// 조작 설명은 한 줄로 (자동 줄바꿈을 켜면 괄호 안에서 끊김)
		UTextBlock* Action = MakeText(WidgetTree, BodyFont, 19, InkSoft, Key.Value, ETextJustify::Right);
		UHorizontalBoxSlot* ActionSlot = Row->AddChildToHorizontalBox(Action);
		ActionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ActionSlot->SetHorizontalAlignment(HAlign_Right);
		Controls->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 4.f));
	}

	// 2: 설정
	UVerticalBox* Settings = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Settings"));
	SidePanel->AddChild(Settings);
	Settings->AddChildToVerticalBox(MakeText(WidgetTree, TitleFont, 28, Ink, LOCTEXT("SettingsTitle", "설정")))->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
	UHorizontalBox* VolumeRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	VolumeRow->AddChildToHorizontalBox(MakeText(WidgetTree, BodyFont, 20, Ink, LOCTEXT("Volume", "소리 크기")))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	VolumeValueText = MakeText(WidgetTree, BodyFont, 20, InkSoft, FText::AsPercent(1.f), ETextJustify::Right);
	VolumeRow->AddChildToHorizontalBox(VolumeValueText);
	Settings->AddChildToVerticalBox(VolumeRow);
	VolumeSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass(), TEXT("VolumeSlider"));
	VolumeSlider->SetSliderBarColor(InkSoft);
	VolumeSlider->SetSliderHandleColor(Ink);
	FSliderStyle SliderStyle = VolumeSlider->GetWidgetStyle();
	SliderStyle.BarThickness = 4.f;
	for (FSlateBrush* Thumb : { &SliderStyle.NormalThumbImage, &SliderStyle.HoveredThumbImage })
	{
		Thumb->ImageSize = FVector2D(12.f, 28.f);
	}
	VolumeSlider->SetWidgetStyle(SliderStyle);
	VolumeSlider->OnValueChanged.AddDynamic(this, &UTGMenuWidget::HandleVolumeChanged);
	Settings->AddChildToVerticalBox(VolumeSlider)->SetPadding(FMargin(0.f, 6.f, 0.f, 22.f));
	UHorizontalBox* DamageRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	DamageNumbersCheck = WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), TEXT("DamageNumbersCheck"));
	// 먹 테두리 네모 + 먹 체크
	FCheckBoxStyle CheckStyle = DamageNumbersCheck->GetWidgetStyle();
	FSlateBrush BoxBrush;
	BoxBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	BoxBrush.TintColor = FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.3f));
	BoxBrush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(3.f, 3.f, 3.f, 3.f), FSlateColor(Ink), 2.f);
	BoxBrush.ImageSize = FVector2D(28.f, 28.f);
	FSlateBrush BoxHoveredBrush = BoxBrush;
	BoxHoveredBrush.TintColor = FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.7f));
	FSlateBrush CheckBrush;
	CheckBrush.SetResourceObject(LoadObject<UTexture2D>(nullptr, CheckPath));
	CheckBrush.ImageSize = FVector2D(22.f, 22.f);
	CheckBrush.TintColor = FSlateColor(Ink);
	FSlateBrush EmptyBrush;
	EmptyBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
	EmptyBrush.ImageSize = FVector2D(22.f, 22.f);
	CheckStyle.BackgroundImage = BoxBrush;
	CheckStyle.BackgroundHoveredImage = BoxHoveredBrush;
	CheckStyle.BackgroundPressedImage = BoxHoveredBrush;
	CheckStyle.UncheckedImage = EmptyBrush;
	CheckStyle.UncheckedHoveredImage = EmptyBrush;
	CheckStyle.UncheckedPressedImage = EmptyBrush;
	CheckStyle.CheckedImage = CheckBrush;
	CheckStyle.CheckedHoveredImage = CheckBrush;
	CheckStyle.CheckedPressedImage = CheckBrush;
	DamageNumbersCheck->SetWidgetStyle(CheckStyle);
	DamageNumbersCheck->OnCheckStateChanged.AddDynamic(this, &UTGMenuWidget::HandleDamageNumbersChanged);
	DamageRow->AddChildToHorizontalBox(DamageNumbersCheck)->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* DamageTextSlot = DamageRow->AddChildToHorizontalBox(MakeText(WidgetTree, BodyFont, 20, Ink, LOCTEXT("DamageNumbers", "피해 숫자 표시")));
	DamageTextSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
	DamageTextSlot->SetVerticalAlignment(VAlign_Center);
	Settings->AddChildToVerticalBox(DamageRow);

	// 화면 (해상도 · 화면 모드 · 적용)
	Settings->AddChildToVerticalBox(WidgetTree->ConstructWidget<UTGDisplaySettingsWidget>(UTGDisplaySettingsWidget::StaticClass(), TEXT("DisplaySettings")))
		->SetPadding(FMargin(0.f, 24.f, 0.f, 0.f));
}

void UTGMenuWidget::BuildDeath(UCanvasPanel* Canvas)
{
	using namespace TGMenu;
	const UObject* TitleFont = LoadObject<UFont>(nullptr, TitleFontPath);
	const UObject* BodyFont = LoadObject<UFont>(nullptr, BodyFontPath);

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("DeathRoot"));
	DeathRoot = Root;
	Fill(Canvas, Root);

	// 흑백 화면 가운데 먹 띠에 핏빛 '사망'
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DeathDim"));
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.35f));
	Fill(Root, Dim);

	UOverlay* Band = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("DeathBand"));
	if (UCanvasPanelSlot* BandSlot = Root->AddChildToCanvas(Band))
	{
		BandSlot->SetAnchors(FAnchors(0.f, 0.45f, 1.f, 0.45f));
		BandSlot->SetAlignment(FVector2D(0.f, 0.5f));
		BandSlot->SetOffsets(FMargin(-1100.f, 0.f, -1100.f, 360.f));
	}
	// 부드러운 번짐을 두 겹 겹쳐 띠 가운데를 진하게
	for (int32 Layer = 0; Layer < 2; ++Layer)
	{
		UOverlaySlot* BandImageSlot = Band->AddChildToOverlay(MakeImage(WidgetTree, GlowPath, FLinearColor(0.f, 0.f, 0.f, 1.f)));
		BandImageSlot->SetHorizontalAlignment(HAlign_Fill);
		BandImageSlot->SetVerticalAlignment(VAlign_Fill);
	}
	UTextBlock* Title = MakeText(WidgetTree, TitleFont, 120, FLinearColor(0.34f, 0.018f, 0.014f, 1.f), DeathTitle, ETextJustify::Center);
	Title->SetShadowOffset(FVector2D(0.f, 3.f));
	Title->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f));
	UOverlaySlot* TitleSlot = Band->AddChildToOverlay(Title);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
	TitleSlot->SetVerticalAlignment(VAlign_Center);
}

void UTGMenuWidget::BuildClear(UCanvasPanel* Canvas)
{
	using namespace TGMenu;
	const UObject* TitleFont = LoadObject<UFont>(nullptr, TitleFontPath);
	const UObject* BodyFont = LoadObject<UFont>(nullptr, BodyFontPath);

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ClearRoot"));
	ClearRoot = Root;
	Fill(Canvas, Root);

	// 위 먹 띠 + 제목 + 붉은 낙관
	UOverlay* Band = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("ClearBand"));
	Place(Root, Band, FAnchors(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.f, 90.f), FVector2D(1150.f, 260.f));
	UImage* BandImage = MakeImage(WidgetTree, BandPath, FLinearColor(1.f, 1.f, 1.f, 0.92f));
	UOverlaySlot* BandSlot = Band->AddChildToOverlay(BandImage);
	BandSlot->SetHorizontalAlignment(HAlign_Fill);
	BandSlot->SetVerticalAlignment(VAlign_Fill);
	UVerticalBox* Titles = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UOverlaySlot* TitlesSlot = Band->AddChildToOverlay(Titles);
	TitlesSlot->SetHorizontalAlignment(HAlign_Center);
	TitlesSlot->SetVerticalAlignment(VAlign_Center);
	Titles->AddChildToVerticalBox(MakeText(WidgetTree, TitleFont, 68, Paper, ClearTitle, ETextJustify::Center))->SetHorizontalAlignment(HAlign_Center);
	UVerticalBoxSlot* SubtitleSlot = Titles->AddChildToVerticalBox(MakeText(WidgetTree, BodyFont, 22, PaperDim, ClearSubtitle, ETextJustify::Center));
	SubtitleSlot->SetHorizontalAlignment(HAlign_Center);
	SubtitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	UBorder* Seal = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ClearSeal"));
	Seal->SetBrushColor(SealRed);
	Seal->SetPadding(FMargin(14.f, 8.f));
	Seal->SetContent(MakeText(WidgetTree, TitleFont, 34, Paper, LOCTEXT("ClearSeal", "완")));
	Seal->SetRenderTransformAngle(6.f);
	UOverlaySlot* SealSlot = Band->AddChildToOverlay(Seal);
	SealSlot->SetHorizontalAlignment(HAlign_Right);
	SealSlot->SetVerticalAlignment(VAlign_Center);
	SealSlot->SetPadding(FMargin(0.f, 0.f, 120.f, 0.f));

	// 아래 종이 판: 기록 3칸 x 2줄 + 마을로 돌아가기
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ClearPanel"));
	Panel->SetBrush(PaperBrush());
	Panel->SetPadding(FMargin(44.f, 30.f));
	Place(Root, Panel, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -60.f), FVector2D(780.f, 340.f));
	UVerticalBox* PanelBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(PanelBox);
	UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), TEXT("ClearStats"));
	Grid->SetSlotPadding(FMargin(6.f, 2.f, 6.f, 14.f));
	PanelBox->AddChildToVerticalBox(Grid)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	for (int32 Index = 0; Index < 6; ++Index)
	{
		UVerticalBox* Cell = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock* Label = MakeText(WidgetTree, BodyFont, 17, InkSoft, FText::GetEmpty());
		UTextBlock* Value = MakeText(WidgetTree, TitleFont, 30, Ink, FText::GetEmpty());
		Cell->AddChildToVerticalBox(Label);
		Cell->AddChildToVerticalBox(Value);
		Grid->AddChildToUniformGrid(Cell, Index / 3, Index % 3);
		ClearLabelTexts.Add(Label);
		ClearValueTexts.Add(Value);
	}
	UBorder* TitleButton = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ClearToTitle"));
	FSlateBrush InkBrush;
	InkBrush.SetResourceObject(LoadObject<UTexture2D>(nullptr, ButtonInkPath));
	TitleButton->SetBrush(InkBrush);
	TitleButton->SetPadding(FMargin(36.f, 10.f));
	TitleButton->SetContent(MakeText(WidgetTree, BodyFont, 22, Paper, LOCTEXT("ClearToVillage", "F  마을로 돌아가기")));
	UVerticalBoxSlot* TitleButtonSlot = PanelBox->AddChildToVerticalBox(TitleButton);
	TitleButtonSlot->SetHorizontalAlignment(HAlign_Center);
	TitleButtonSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
}

void UTGMenuWidget::SetScreen(ETGMenuScreen NewScreen)
{
	Screen = NewScreen;
	if (PauseRoot)
	{
		PauseRoot->SetVisibility(Screen == ETGMenuScreen::Pause ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (DeathRoot)
	{
		DeathRoot->SetVisibility(Screen == ETGMenuScreen::Death ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (ClearRoot)
	{
		ClearRoot->SetVisibility(Screen == ETGMenuScreen::Clear ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	SetVisibility(Screen == ETGMenuScreen::None ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);

	// 일시정지에서만 마우스로 메뉴를 고름
	if (APlayerController* Controller = GetOwningPlayer())
	{
		if (Screen == ETGMenuScreen::Pause)
		{
			UWidgetBlueprintLibrary::SetInputMode_GameAndUIEx(Controller, nullptr, EMouseLockMode::DoNotLock, false);
			Controller->SetShowMouseCursor(true);
		}
		else
		{
			UWidgetBlueprintLibrary::SetInputMode_GameOnly(Controller);
			Controller->SetShowMouseCursor(false);
		}
	}
}

void UTGMenuWidget::SetGrayScreen(bool bGray)
{
	if (UMaterialParameterCollection* Collection = LoadObject<UMaterialParameterCollection>(nullptr, TGMenu::CollectionPath))
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, TEXT("Awaken"), bGray ? 1.f : 0.f);
	}
}

void UTGMenuWidget::PlayCue(ETGSoundCue Cue) const
{
	if (const UWorld* World = GetWorld())
	{
		if (UTGSoundSubsystem* Sound = World->GetSubsystem<UTGSoundSubsystem>())
		{
			Sound->PlayCue(Cue);
		}
	}
}

#undef LOCTEXT_NAMESPACE
