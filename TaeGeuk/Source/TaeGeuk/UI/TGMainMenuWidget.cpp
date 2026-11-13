#include "UI/TGMainMenuWidget.h"
#include "UI/TGDisplaySettingsWidget.h"
#include "UI/TGPrologueWidget.h"
#include "UI/TGSessionSubsystem.h"
#include "UI/TGSoundSubsystem.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CheckBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "TGMainMenu"

namespace TGMainMenu
{
	const TCHAR* TitleFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_SongMyung.F_SongMyung");
	const TCHAR* BodyFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_GowunBatang.F_GowunBatang");
	const TCHAR* PaperPath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_panel_paper.T_panel_paper");
	const TCHAR* GlowPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_glow_soft.T_glow_soft");
	const TCHAR* ButtonInkPath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_button_ink.T_button_ink");
	const TCHAR* CheckPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_check.T_check");
	const TCHAR* BackgroundPath = TEXT("/Game/Taegeuk/UI/Textures/Extra/T_menu_keyart.T_menu_keyart");

	const FLinearColor Paper(0.945f, 0.918f, 0.859f, 1.f);
	const FLinearColor PaperDim(0.72f, 0.69f, 0.63f, 1.f);
	const FLinearColor Ink(0.043f, 0.039f, 0.035f, 1.f);
	const FLinearColor InkSoft(0.32f, 0.29f, 0.26f, 1.f);

	// 처음에 어둠에서 밝아지는 시간과 시작할 때 어두워지는 시간
	constexpr float FadeInSeconds = 1.2f;
	constexpr float FadeOutSeconds = 0.8f;

	UTextBlock* MakeText(UWidgetTree* Tree, const UObject* Font, int32 Size, const FLinearColor& Color, const FText& Text, ETextJustify::Type Justify = ETextJustify::Left)
	{
		UTextBlock* Block = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetFont(FSlateFontInfo(Font, Size));
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetJustification(Justify);
		Block->SetText(Text);
		return Block;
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

	void Fill(UCanvasPanel* Canvas, UWidget* Widget)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		Slot->SetOffsets(FMargin(0.f));
	}
}

void UTGMainMenuWidget::StartGame()
{
	if (LeaveTime >= 0.f)
	{
		return;
	}
	// 새 판이라 기록을 비움
	if (UTGSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSessionSubsystem>() : nullptr)
	{
		Session->ResetRecord();
	}
	LeaveTime = Elapsed;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UTGMainMenuWidget::ToggleSettings()
{
	if (!SettingsPanel)
	{
		return;
	}
	const bool bOpen = !IsSettingsOpen();
	SettingsPanel->SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	PlayCue(bOpen ? ETGSoundCue::WindowOpen : ETGSoundCue::WindowClose);
}

bool UTGMainMenuWidget::IsSettingsOpen() const
{
	return SettingsPanel && SettingsPanel->GetVisibility() == ESlateVisibility::Visible;
}

TSharedRef<SWidget> UTGMainMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	if (const UTGSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSessionSubsystem>() : nullptr)
	{
		VolumeSlider->SetValue(Session->GetMasterVolume());
		VolumeValueText->SetText(FText::AsPercent(Session->GetMasterVolume()));
		DamageNumbersCheck->SetIsChecked(Session->GetShowDamageNumbers());
	}
	Elapsed = 0.f;
	LeaveTime = -1.f;
}

void UTGMainMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	using namespace TGMainMenu;
	Elapsed += InDeltaTime;

	// 배경은 아주 천천히 다가옴
	if (BackgroundImage)
	{
		const float Zoom = 1.f + 0.06f * FMath::Clamp(Elapsed / 60.f, 0.f, 1.f);
		BackgroundImage->SetRenderScale(FVector2D(Zoom, Zoom));
	}

	// 처음엔 어둠에서 밝아지고, 시작하면 다시 어두워짐
	if (Fade)
	{
		float Alpha = 1.f - FMath::Clamp(Elapsed / FadeInSeconds, 0.f, 1.f);
		if (LeaveTime >= 0.f)
		{
			Alpha = FMath::Max(Alpha, FMath::Clamp((Elapsed - LeaveTime) / FadeOutSeconds, 0.f, 1.f));
		}
		Fade->SetRenderOpacity(Alpha);
	}
	if (LeaveTime >= 0.f && Elapsed - LeaveTime >= FadeOutSeconds)
	{
		LeaveTime = -2.f;
		FinishStart();
		return;
	}

	// 마우스가 올라간 줄만 밝게 하고 오른쪽으로 조금 밀어냄
	int32 NewHovered = INDEX_NONE;
	for (int32 Index = 0; Index < MenuButtons.Num(); ++Index)
	{
		const bool bHover = MenuButtons[Index]->IsHovered();
		MenuTexts[Index]->SetColorAndOpacity(FSlateColor(bHover ? Paper : PaperDim));
		MenuButtons[Index]->SetRenderTranslation(FVector2D(bHover ? 12.f : 0.f, 0.f));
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

FReply UTGMainMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape && IsSettingsOpen())
	{
		ToggleSettings();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UTGMainMenuWidget::HandleStart()
{
	PlayCue(ETGSoundCue::Select);
	StartGame();
}

void UTGMainMenuWidget::HandleSettings()
{
	PlayCue(ETGSoundCue::Select);
	ToggleSettings();
}

void UTGMainMenuWidget::HandleQuit()
{
	PlayCue(ETGSoundCue::Select);
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UTGMainMenuWidget::HandleVolumeChanged(float Value)
{
	VolumeValueText->SetText(FText::AsPercent(Value));
	if (UTGSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSessionSubsystem>() : nullptr)
	{
		Session->SetMasterVolume(Value);
	}
}

void UTGMainMenuWidget::HandleDamageNumbersChanged(bool bIsChecked)
{
	if (UTGSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSessionSubsystem>() : nullptr)
	{
		Session->SetShowDamageNumbers(bIsChecked);
	}
}

void UTGMainMenuWidget::FinishStart()
{
	if (bPlayPrologue)
	{
		const TSubclassOf<UUserWidget> Class = PrologueWidgetClass ? PrologueWidgetClass : TSubclassOf<UUserWidget>(UTGPrologueWidget::StaticClass());
		if (UUserWidget* Prologue = CreateWidget<UUserWidget>(GetOwningPlayer(), Class))
		{
			Prologue->AddToViewport(20);
			Prologue->SetKeyboardFocus();
			RemoveFromParent();
			return;
		}
	}
	// 메뉴의 UI 전용 입력(마우스 잡지 않음)은 뷰포트에 남으므로 게임 입력으로 되돌린 뒤 넘어감
	if (APlayerController* PlayerController = GetOwningPlayer())
	{
		UWidgetBlueprintLibrary::SetInputMode_GameOnly(PlayerController);
		PlayerController->SetShowMouseCursor(false);
	}
	UGameplayStatics::OpenLevel(this, StartLevel);
}

void UTGMainMenuWidget::PlayCue(ETGSoundCue Cue) const
{
	if (const UWorld* World = GetWorld())
	{
		if (UTGSoundSubsystem* Sound = World->GetSubsystem<UTGSoundSubsystem>())
		{
			Sound->PlayCue(Cue);
		}
	}
}

void UTGMainMenuWidget::BuildTree()
{
	using namespace TGMainMenu;
	const UObject* TitleFont = LoadObject<UFont>(nullptr, TitleFontPath);
	const UObject* BodyFont = LoadObject<UFont>(nullptr, BodyFontPath);

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// 배경 그림 (조금 어둡게)
	BackgroundImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Background"));
	UTexture2D* BackgroundTexture = Background.IsNull() ? LoadObject<UTexture2D>(nullptr, BackgroundPath) : Background.LoadSynchronous();
	if (BackgroundTexture)
	{
		BackgroundImage->SetBrushFromTexture(BackgroundTexture);
	}
	BackgroundImage->SetColorAndOpacity(FLinearColor(0.78f, 0.76f, 0.72f, 1.f));
	BackgroundImage->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	Fill(Root, BackgroundImage);

	// 제목과 메뉴 뒤 먹 그늘
	UImage* Shade = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Shade"));
	if (UTexture2D* Glow = LoadObject<UTexture2D>(nullptr, GlowPath))
	{
		Shade->SetBrushFromTexture(Glow);
	}
	Shade->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 1.f));
	Place(Root, Shade, FAnchors(0.f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(330.f, 0.f), FVector2D(1300.f, 1500.f));

	// 제목 '태극:', 부제 '수묵화'
	// 먹빛 그림자: 제목 뒤 부드러운 먹 그늘 + 글자 모양을 따라 검은 글자를 둥글게 겹쳐 깖
	if (bTitleInkShadow)
	{
		UImage* TitleShade = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("TitleShade"));
		if (UTexture2D* Glow = LoadObject<UTexture2D>(nullptr, GlowPath))
		{
			TitleShade->SetBrushFromTexture(Glow);
		}
		TitleShade->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Place(Root, TitleShade, FAnchors(0.f, 0.f), FVector2D(0.5f, 0.5f), FVector2D(370.f, 255.f), FVector2D(820.f, 380.f));
	}
	auto PlaceTitle = [&](const FText& Text, const FVector2D& Position, const FVector2D& Size)
	{
		if (bTitleInkShadow)
		{
			constexpr int32 Copies = 12;
			for (int32 Index = 0; Index < Copies; ++Index)
			{
				const float Angle = UE_TWO_PI * Index / Copies;
				const FVector2D Offset = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 9.f + FVector2D(0.f, 3.f);
				Place(Root, MakeText(WidgetTree, TitleFont, 150, FLinearColor(0.f, 0.f, 0.f, 0.14f), Text), FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), Position + Offset, Size);
			}
		}
		Place(Root, MakeText(WidgetTree, TitleFont, 150, Paper, Text), FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), Position, Size);
	};
	PlaceTitle(LOCTEXT("Title", "태극"), FVector2D(150.f, 150.f), FVector2D(420.f, 200.f));
	PlaceTitle(LOCTEXT("TitleColon", ":"), FVector2D(522.f, 150.f), FVector2D(90.f, 200.f));
	Place(Root, MakeText(WidgetTree, TitleFont, 46, PaperDim, LOCTEXT("Subtitle", "수  묵  화")), FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(166.f, 400.f), FVector2D(360.f, 64.f));

	// 메뉴
	UVerticalBox* Menu = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Menu"));
	Place(Root, Menu, FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(150.f, 540.f), FVector2D(520.f, 330.f));
	const TArray<FText> Labels = {
		LOCTEXT("Start", "게임 시작"),
		LOCTEXT("Settings", "설정"),
		LOCTEXT("Quit", "게임 종료")
	};
	for (const FText& Label : Labels)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle Style = Button->GetStyle();
		Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
		Style.Hovered.DrawAs = ESlateBrushDrawType::Image;
		Style.Hovered.SetResourceObject(LoadObject<UTexture2D>(nullptr, ButtonInkPath));
		Style.Hovered.TintColor = FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.85f));
		Style.Pressed = Style.Hovered;
		Button->SetStyle(Style);
		UTextBlock* Text = MakeText(WidgetTree, TitleFont, 44, PaperDim, Label);
		Button->SetContent(Text);
		if (UVerticalBoxSlot* MenuSlot = Menu->AddChildToVerticalBox(Button))
		{
			MenuSlot->SetPadding(FMargin(0.f, 8.f));
			MenuSlot->SetHorizontalAlignment(HAlign_Left);
		}
		MenuButtons.Add(Button);
		MenuTexts.Add(Text);
	}
	MenuButtons[0]->OnClicked.AddDynamic(this, &UTGMainMenuWidget::HandleStart);
	MenuButtons[1]->OnClicked.AddDynamic(this, &UTGMainMenuWidget::HandleSettings);
	MenuButtons[2]->OnClicked.AddDynamic(this, &UTGMainMenuWidget::HandleQuit);

	// 설정 판 (오른쪽 한지, 일시정지 설정과 같은 값)
	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SettingsSize"));
	PanelSize->SetWidthOverride(520.f);
	Place(Root, PanelSize, FAnchors(1.f, 0.5f), FVector2D(1.f, 0.5f), FVector2D(-140.f, 40.f), FVector2D(520.f, 300.f))->SetAutoSize(true);
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SettingsPanel"));
	FSlateBrush PaperBrush;
	PaperBrush.SetResourceObject(LoadObject<UTexture2D>(nullptr, PaperPath));
	PaperBrush.DrawAs = ESlateBrushDrawType::Box;
	PaperBrush.Margin = FMargin(0.04f);
	Panel->SetBrush(PaperBrush);
	Panel->SetPadding(FMargin(40.f, 34.f, 40.f, 36.f));
	PanelSize->SetContent(Panel);
	SettingsPanel = PanelSize;
	SettingsPanel->SetVisibility(ESlateVisibility::Collapsed);

	UVerticalBox* Settings = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Settings"));
	Panel->SetContent(Settings);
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
	VolumeSlider->OnValueChanged.AddDynamic(this, &UTGMainMenuWidget::HandleVolumeChanged);
	Settings->AddChildToVerticalBox(VolumeSlider)->SetPadding(FMargin(0.f, 6.f, 0.f, 22.f));

	// 먹 테두리 네모 + 먹 체크
	UHorizontalBox* DamageRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	DamageNumbersCheck = WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), TEXT("DamageNumbersCheck"));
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
	DamageNumbersCheck->OnCheckStateChanged.AddDynamic(this, &UTGMainMenuWidget::HandleDamageNumbersChanged);
	DamageRow->AddChildToHorizontalBox(DamageNumbersCheck)->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* DamageTextSlot = DamageRow->AddChildToHorizontalBox(MakeText(WidgetTree, BodyFont, 20, Ink, LOCTEXT("DamageNumbers", "피해 숫자 표시")));
	DamageTextSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
	DamageTextSlot->SetVerticalAlignment(VAlign_Center);
	Settings->AddChildToVerticalBox(DamageRow);

	// 화면 (해상도 · 화면 모드 · 적용)
	Settings->AddChildToVerticalBox(WidgetTree->ConstructWidget<UTGDisplaySettingsWidget>(UTGDisplaySettingsWidget::StaticClass(), TEXT("DisplaySettings")))
		->SetPadding(FMargin(0.f, 24.f, 0.f, 0.f));
	Settings->AddChildToVerticalBox(MakeText(WidgetTree, BodyFont, 16, InkSoft, LOCTEXT("SettingsClose", "ESC  닫기"), ETextJustify::Right))->SetPadding(FMargin(0.f, 26.f, 0.f, 0.f));

	// 어둠 (처음과 시작할 때)
	Fade = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Fade"));
	Fade->SetBrushColor(FLinearColor::Black);
	Fade->SetVisibility(ESlateVisibility::HitTestInvisible);
	Fill(Root, Fade);
}

#undef LOCTEXT_NAMESPACE
