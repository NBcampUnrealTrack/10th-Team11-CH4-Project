#include "UI/TGMainMenuWidget.h"
#include "UI/TGUIStyle.h"
#include "UI/TGDisplaySettingsWidget.h"
#include "UI/TGVolumeSettingsWidget.h"
#include "UI/TGPrologueWidget.h"
#include "UI/TGSessionSubsystem.h"
#include "UI/TGSoundSubsystem.h"
#include "UI/TGTravelSubsystem.h"
#include "UI/TGCreditsWidget.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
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
	const TCHAR* BackgroundMaterialPath = TEXT("/Game/Taegeuk/UI/Materials/M_UI_MenuBG.M_UI_MenuBG");
	const TCHAR* CrossPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_cross.T_cross");

	// 제목 C안 (11/17 QA 4단계): 그림은 먹 농도 알파(검은 RGB) — 머티리얼에서 칠함, 꽃잎 · 낙관은 그림 색 그대로
	const TCHAR* TitleMaterialPath = TEXT("/Game/Taegeuk/UI/Materials/M_UI_TitleInk.M_UI_TitleInk");
	const TCHAR* TitleEnsoPath = TEXT("/Game/Taegeuk/UI/Textures/Title/T_title_enso.T_title_enso");
	const TCHAR* TitleTaegeukPath = TEXT("/Game/Taegeuk/UI/Textures/Title/T_title_taegeuk.T_title_taegeuk");
	const TCHAR* TitleSumukhwaPath = TEXT("/Game/Taegeuk/UI/Textures/Title/T_title_sumukhwa.T_title_sumukhwa");
	const TCHAR* TitleSwashPath = TEXT("/Game/Taegeuk/UI/Textures/Title/T_title_swash.T_title_swash");
	const TCHAR* TitleSealPath = TEXT("/Game/Taegeuk/UI/Textures/Title/T_title_seal.T_title_seal");
	const TCHAR* TitleBranchInkPath = TEXT("/Game/Taegeuk/UI/Textures/Title/T_title_branch_ink.T_title_branch_ink");
	const TCHAR* TitlePetalsPath = TEXT("/Game/Taegeuk/UI/Textures/Title/T_title_branch_petals.T_title_branch_petals");

	// 제목 자리 · 크기 · 색 · 나타나는 때는 UTGMainMenuWidget 편집 칸 (WBP_TGMainMenu 기본값, 11/17)

	// 그림 원래 크기: 에디터에서 텍스처를 아직 만드는 중이면 GetSizeX가 임시 크기라 비율이 깨져서 원본 크기를 먼저 씀 (11/17)
	FVector2D TextureSize(const UTexture2D* Texture)
	{
		const FIntPoint Imported = Texture->GetImportedSize();
		if (Imported.X > 0 && Imported.Y > 0)
		{
			return FVector2D(Imported.X, Imported.Y);
		}
		return FVector2D(FMath::Max(1, Texture->GetSizeX()), FMath::Max(1, Texture->GetSizeY()));
	}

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
		Block->SetFont(FSlateFontInfo(Font, TGUI::UISize(Size)));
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
		Session->ResetForNewGame();
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (!bPlayPrologue)
	{
		// 이동 연출의 먹이 메뉴 위로 번지므로 메뉴는 따로 어두워지지 않음 (11/16)
		LeaveTime = -2.f;
		FinishStart();
		return;
	}
	LeaveTime = Elapsed;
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

	TickTitle();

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

void UTGMainMenuWidget::HandleSettingsClose()
{
	if (IsSettingsOpen())
	{
		ToggleSettings();
	}
}

void UTGMainMenuWidget::HandleCredits()
{
	PlayCue(ETGSoundCue::Select);
	if (IsSettingsOpen())
	{
		ToggleSettings();
	}
	if (CreditsWidget)
	{
		return;
	}
	CreditsWidget = CreateWidget<UTGCreditsWidget>(GetOwningPlayer(), UTGCreditsWidget::StaticClass());
	if (CreditsWidget)
	{
		CreditsWidget->OnClosed.BindUObject(this, &UTGMainMenuWidget::HandleCreditsClosed);
		CreditsWidget->AddToViewport(30);
		CreditsWidget->SetKeyboardFocus();
	}
}

void UTGMainMenuWidget::HandleCreditsClosed()
{
	CreditsWidget = nullptr;
	SetKeyboardFocus();
}

void UTGMainMenuWidget::HandleQuit()
{
	PlayCue(ETGSoundCue::Select);
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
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
	UTGTravelSubsystem::Travel(this, StartLevel);
}

UImage* UTGMainMenuWidget::AddTitleInk(UCanvasPanel* Root, UMaterialInterface* Base, const TCHAR* TexturePath, const FLinearColor& Tint, bool bTextureColor,
	const FVector2D& Position, const FVector2D& Alignment, float Width, float Mode, const FVector2D& Dir, float Sway, float Start, float Seconds)
{
	UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, TexturePath);
	if (!Texture)
	{
		return nullptr;
	}
	UImage* Picture = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Picture->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (Base)
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, this);
		Material->SetTextureParameterValue(TEXT("Tex"), Texture);
		Material->SetVectorParameterValue(TEXT("Tint"), Tint);
		Material->SetScalarParameterValue(TEXT("ColorFromTex"), bTextureColor ? 1.f : 0.f);
		Material->SetScalarParameterValue(TEXT("Mode"), Mode);
		Material->SetVectorParameterValue(TEXT("Dir"), FLinearColor(Dir.X, Dir.Y, 0.f, 0.f));
		Material->SetScalarParameterValue(TEXT("Sway"), Sway);
		Material->SetScalarParameterValue(TEXT("Progress"), 0.f);
		Picture->SetBrushFromMaterial(Material);
		TitleMaterials.Add(Material);
		TitleTimes.Add(FVector2D(Start, Seconds));
	}
	else
	{
		// 머티리얼이 없으면 그림만 (연출 없이)
		Picture->SetBrushFromTexture(Texture);
		Picture->SetColorAndOpacity(bTextureColor ? FLinearColor(1.f, 1.f, 1.f, Tint.A) : Tint);
	}
	const FVector2D Source = TGMainMenu::TextureSize(Texture);
	const float Height = Width * Source.Y / Source.X;
	TGMainMenu::Place(Root, Picture, FAnchors(0.f, 0.f), Alignment, Position, FVector2D(Width, Height));
	return Picture;
}

void UTGMainMenuWidget::TickTitle()
{
	using namespace TGMainMenu;
	for (int32 Index = 0; Index < TitleMaterials.Num(); ++Index)
	{
		const float T = FMath::Clamp((Elapsed - TitleTimes[Index].X) / FMath::Max(TitleTimes[Index].Y, 0.01f), 0.f, 1.f);
		// 붓이 빠르게 들어가 천천히 멎음
		TitleMaterials[Index]->SetScalarParameterValue(TEXT("Progress"), 1.f - FMath::Pow(1.f - T, 2.2f));
	}
	if (TitleSeal)
	{
		// 낙관: 크게 떠 있다가 눌러 찍힘
		const float T = FMath::Clamp((Elapsed - SealTime.X) / FMath::Max(SealTime.Y, 0.01f), 0.f, 1.f);
		const float Ease = 1.f - FMath::Pow(1.f - T, 3.f);
		TitleSeal->SetRenderOpacity(FMath::Clamp(T * 2.5f, 0.f, 1.f) * 0.95f);
		const float Scale = FMath::Lerp(1.45f, 1.f, Ease);
		TitleSeal->SetRenderScale(FVector2D(Scale, Scale));
	}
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
	// 배경 움직임 (11/16 QA): 안개 흐름 · 화로 불빛 흔들림 · 가장자리 먹 숨쉬기. 어둡게 하는 색은 머티리얼 안에서
	if (UMaterialInterface* BackgroundBase = LoadObject<UMaterialInterface>(nullptr, BackgroundMaterialPath))
	{
		BackgroundMaterial = UMaterialInstanceDynamic::Create(BackgroundBase, this);
		if (BackgroundTexture)
		{
			BackgroundMaterial->SetTextureParameterValue(TEXT("Keyart"), BackgroundTexture);
		}
		BackgroundImage->SetBrushFromMaterial(BackgroundMaterial);
		BackgroundImage->SetColorAndOpacity(FLinearColor::White);
	}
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

	// 제목 (11/17 QA 4단계 C안): 먹 원 안 붓글씨 「태극」, 아래 「수묵화」와 먹 붓 띠, 원 오른쪽 아래 낙관, 왼쪽 위에서 들어오는 수묵 꽃가지
	// 처음 열릴 때 꽃가지가 번지고 → 원을 긋고 → 글씨가 번지고 → 낙관이 찍힘. 꽃가지는 그 뒤로 천천히 흔들림
	if (bTitleInkShadow)
	{
		UImage* TitleShade = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("TitleShade"));
		if (UTexture2D* Glow = LoadObject<UTexture2D>(nullptr, GlowPath))
		{
			TitleShade->SetBrushFromTexture(Glow);
		}
		TitleShade->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		Place(Root, TitleShade, FAnchors(0.f, 0.f), FVector2D(0.5f, 0.5f), TitleCenter + FVector2D(0.f, 70.f), FVector2D(1000.f, 860.f));
	}
	UMaterialInterface* TitleBase = LoadObject<UMaterialInterface>(nullptr, TitleMaterialPath);
	const FVector2D Right(1.f, 0.f);
	AddTitleInk(Root, TitleBase, TitleBranchInkPath, BranchInkTint, false, BranchPosition, FVector2D(0.f, 0.f), BranchWidth, 0.f, Right, BranchSway, BranchTime.X, BranchTime.Y);
	AddTitleInk(Root, TitleBase, TitlePetalsPath, FLinearColor::White, true, BranchPosition, FVector2D(0.f, 0.f), BranchWidth, 0.f, FVector2D::ZeroVector, BranchSway, PetalTime.X, PetalTime.Y);
	AddTitleInk(Root, TitleBase, TitleEnsoPath, EnsoTint, false, TitleCenter, FVector2D(0.5f, 0.5f), EnsoWidth, 1.f, FVector2D::ZeroVector, 0.f, EnsoTime.X, EnsoTime.Y);
	AddTitleInk(Root, TitleBase, TitleTaegeukPath, Paper, false, TitleCenter, FVector2D(0.5f, 0.5f), TaegeukWidth, 0.f, Right * 0.6f, 0.f, TaegeukTime.X, TaegeukTime.Y);
	AddTitleInk(Root, TitleBase, TitleSwashPath, FLinearColor(0.f, 0.f, 0.f, 0.7f), false, SumukhwaCenter, FVector2D(0.5f, 0.5f), SwashWidth, 0.f, Right, 0.f, SwashTime.X, SwashTime.Y);
	AddTitleInk(Root, TitleBase, TitleSumukhwaPath, PaperDim, false, SumukhwaCenter, FVector2D(0.5f, 0.5f), SumukhwaWidth, 0.f, Right, 0.f, SumukhwaTime.X, SumukhwaTime.Y);
	if (UTexture2D* SealTexture = LoadObject<UTexture2D>(nullptr, TitleSealPath))
	{
		TitleSeal = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("TitleSeal"));
		TitleSeal->SetBrushFromTexture(SealTexture);
		TitleSeal->SetVisibility(ESlateVisibility::HitTestInvisible);
		TitleSeal->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		TitleSeal->SetRenderOpacity(0.f);
		const FVector2D SealSource = TextureSize(SealTexture);
		const float SealHeight = SealWidth * SealSource.Y / SealSource.X;
		Place(Root, TitleSeal, FAnchors(0.f, 0.f), FVector2D(0.5f, 0.5f), SealCenter, FVector2D(SealWidth, SealHeight));
	}

	// 메뉴
	UVerticalBox* Menu = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Menu"));
	Place(Root, Menu, FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(150.f, MenuTop), FVector2D(520.f, 430.f));
	const TArray<FText> Labels = {
		LOCTEXT("Start", "게임 시작"),
		LOCTEXT("Settings", "설정"),
		LOCTEXT("Credits", "제작진"),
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
	MenuButtons[2]->OnClicked.AddDynamic(this, &UTGMainMenuWidget::HandleCredits);
	MenuButtons[3]->OnClicked.AddDynamic(this, &UTGMainMenuWidget::HandleQuit);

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
	// 제목 줄: 설정 + 오른쪽 위 먹 X 닫기 (11/16 QA: ESC로만 닫혀서)
	UHorizontalBox* TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UHorizontalBoxSlot* SettingsTitleSlot = TitleRow->AddChildToHorizontalBox(MakeText(WidgetTree, TitleFont, 28, Ink, LOCTEXT("SettingsTitle", "설정")));
	SettingsTitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	SettingsTitleSlot->SetVerticalAlignment(VAlign_Center);
	UButton* CloseButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("SettingsClose"));
	FButtonStyle CloseStyle = CloseButton->GetStyle();
	FSlateBrush CrossBrush;
	CrossBrush.SetResourceObject(LoadObject<UTexture2D>(nullptr, CrossPath));
	CrossBrush.DrawAs = ESlateBrushDrawType::Image;
	CrossBrush.ImageSize = FVector2D(30.f, 30.f);
	CrossBrush.TintColor = FSlateColor(InkSoft);
	FSlateBrush CrossHoverBrush = CrossBrush;
	CrossHoverBrush.TintColor = FSlateColor(Ink);
	CloseStyle.Normal = CrossBrush;
	CloseStyle.Hovered = CrossHoverBrush;
	CloseStyle.Pressed = CrossHoverBrush;
	CloseStyle.NormalPadding = FMargin(0.f);
	CloseStyle.PressedPadding = FMargin(0.f);
	CloseButton->SetStyle(CloseStyle);
	CloseButton->OnClicked.AddDynamic(this, &UTGMainMenuWidget::HandleSettingsClose);
	USizeBox* CloseSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	CloseSize->SetWidthOverride(32.f);
	CloseSize->SetHeightOverride(32.f);
	CloseSize->SetContent(CloseButton);
	TitleRow->AddChildToHorizontalBox(CloseSize)->SetVerticalAlignment(VAlign_Center);
	Settings->AddChildToVerticalBox(TitleRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
	// 소리 크기 (전체 · 효과음 · 배경음 · 환경음)
	VolumeSettings = WidgetTree->ConstructWidget<UTGVolumeSettingsWidget>(UTGVolumeSettingsWidget::StaticClass(), TEXT("VolumeSettings"));
	Settings->AddChildToVerticalBox(VolumeSettings)->SetPadding(FMargin(0.f, 0.f, 0.f, 22.f));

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

	// 오른쪽 아래 버전 · 저작권 (내용은 UTGCreditsWidget)
	UTextBlock* Footer = MakeText(WidgetTree, BodyFont, 16, PaperDim,
		FText::Format(LOCTEXT("Footer", "{0}      {1}"), UTGCreditsWidget::GetVersionText(), UTGCreditsWidget::GetCopyrightText()), ETextJustify::Right);
	Footer->SetRenderOpacity(0.55f);
	Place(Root, Footer, FAnchors(1.f, 1.f), FVector2D(1.f, 1.f), FVector2D(-48.f, -30.f), FVector2D(0.f, 0.f))->SetAutoSize(true);

	// 어둠 (처음과 시작할 때)
	Fade = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Fade"));
	Fade->SetBrushColor(FLinearColor::Black);
	Fade->SetVisibility(ESlateVisibility::HitTestInvisible);
	Fill(Root, Fade);
}

#undef LOCTEXT_NAMESPACE
