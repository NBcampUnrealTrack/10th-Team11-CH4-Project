#include "UI/TGPrologueWidget.h"
#include "UI/TGUIStyle.h"
#include "UI/TGTravelSubsystem.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "TGPrologue"

namespace TGPrologue
{
	const TCHAR* TitleFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_SongMyung.F_SongMyung");
	const TCHAR* BodyFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_GowunBatang.F_GowunBatang");
	const TCHAR* GlowPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_glow_soft.T_glow_soft");

	const FLinearColor Paper(0.945f, 0.918f, 0.859f, 1.f);
	const FLinearColor PaperDim(0.72f, 0.69f, 0.63f, 1.f);

	// 어둠에서 밝아지는 시간, 어두워지는 시간, 넘길 때 어두워지는 시간
	constexpr float FadeInSeconds = 0.9f;
	constexpr float FadeOutSeconds = 0.9f;
	constexpr float SkipFadeSeconds = 0.45f;

	FTGPrologueShot Shot(const TCHAR* Image, const FText& Text, float Seconds)
	{
		FTGPrologueShot Result;
		Result.Image = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(Image));
		Result.Text = Text;
		Result.Seconds = Seconds;
		return Result;
	}
}

UTGPrologueWidget::UTGPrologueWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	using namespace TGPrologue;
	// 기본 장면: 고요한 강호 → 소문 → 무림맹의 침묵 → 두려움에 잠긴 마을 → 이름 없는 무사
	Shots = {
		Shot(TEXT("/Game/Taegeuk/UI/Textures/Prologue/T_prologue_01.T_prologue_01"), LOCTEXT("Shot1", "음과 양이 맞물려, 강호는 오래 고요했다."), 6.f),
		Shot(TEXT("/Game/Taegeuk/UI/Textures/Prologue/T_prologue_02.T_prologue_02"), LOCTEXT("Shot2", "몰락한 마교가 다시 준동한다는 소문이 돈다."), 6.f),
		Shot(TEXT("/Game/Taegeuk/UI/Textures/Prologue/T_prologue_03.T_prologue_03"), LOCTEXT("Shot3", "그러나 무림맹은 움직이지 않았다."), 5.5f),
		Shot(TEXT("/Game/Taegeuk/UI/Textures/Prologue/T_prologue_04.T_prologue_04"), LOCTEXT("Shot4", "마을은 하루하루 두려움에 잠긴다."), 6.f),
		Shot(TEXT("/Game/Taegeuk/UI/Textures/Prologue/T_prologue_05.T_prologue_05"), LOCTEXT("Shot5", "의와 협을 아는 이름 없는 무사 하나가\n길을 나선다."), 7.f)
	};
	SetIsFocusable(true);
}

void UTGPrologueWidget::NextShot()
{
	if (bFinishing || LeaveTime >= 0.f)
	{
		return;
	}
	// 빨리 넘길 때는 짧게 어두워짐
	LeaveTime = ShotTime;
	LeaveSeconds = TGPrologue::SkipFadeSeconds;
}

void UTGPrologueWidget::Skip()
{
	if (bFinishing)
	{
		return;
	}
	bFinishing = true;
	if (LeaveTime < 0.f)
	{
		LeaveTime = ShotTime;
		LeaveSeconds = TGPrologue::SkipFadeSeconds;
	}
}

int32 UTGPrologueWidget::GetShotIndex() const
{
	return ShotIndex;
}

TSharedRef<SWidget> UTGPrologueWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGPrologueWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (APlayerController* PlayerController = GetOwningPlayer())
	{
		UWidgetBlueprintLibrary::SetInputMode_UIOnlyEx(PlayerController, this, EMouseLockMode::DoNotLock);
		PlayerController->SetShowMouseCursor(false);
	}
	ShowShot(0);
}

void UTGPrologueWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	using namespace TGPrologue;
	if (ShotIndex == INDEX_NONE || !Shots.IsValidIndex(ShotIndex))
	{
		return;
	}
	ShotTime += InDeltaTime;
	const FTGPrologueShot& Current = Shots[ShotIndex];

	// 끝나기 전에 어두워지기 시작
	if (LeaveTime < 0.f && ShotTime >= Current.Seconds - FadeOutSeconds)
	{
		LeaveTime = ShotTime;
		LeaveSeconds = FadeOutSeconds;
	}
	const float In = 1.f - FMath::Clamp(ShotTime / FadeInSeconds, 0.f, 1.f);
	const float Out = LeaveTime >= 0.f ? FMath::Clamp((ShotTime - LeaveTime) / FMath::Max(LeaveSeconds, 0.01f), 0.f, 1.f) : 0.f;
	if (Fade)
	{
		Fade->SetRenderOpacity(FMath::Max(In, Out));
	}

	// 그림은 천천히 다가오고, 글은 그림보다 조금 늦게 나타남
	if (ShotImage)
	{
		const float Zoom = 1.f + 0.07f * FMath::Clamp(ShotTime / FMath::Max(Current.Seconds, 1.f), 0.f, 1.f);
		ShotImage->SetRenderScale(FVector2D(Zoom, Zoom));
	}
	if (ShotText)
	{
		const float TextIn = FMath::Clamp((ShotTime - FadeInSeconds * 0.7f) / 0.9f, 0.f, 1.f);
		ShotText->SetRenderOpacity(TextIn * (1.f - Out));
		ShotText->SetRenderTranslation(FVector2D(0.f, 10.f * (1.f - TextIn)));
	}

	if (Out >= 1.f)
	{
		if (bFinishing || ShotIndex + 1 >= Shots.Num())
		{
			Finish();
		}
		else
		{
			ShowShot(ShotIndex + 1);
		}
	}
}

FReply UTGPrologueWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape)
	{
		Skip();
		return FReply::Handled();
	}
	if (Key == EKeys::F || Key == EKeys::SpaceBar || Key == EKeys::Enter)
	{
		NextShot();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UTGPrologueWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	NextShot();
	return FReply::Handled();
}

void UTGPrologueWidget::ShowShot(int32 Index)
{
	if (!Shots.IsValidIndex(Index))
	{
		Finish();
		return;
	}
	ShotIndex = Index;
	ShotTime = 0.f;
	LeaveTime = -1.f;
	if (ShotImage)
	{
		if (UTexture2D* Texture = Shots[Index].Image.LoadSynchronous())
		{
			ShotImage->SetBrushFromTexture(Texture);
		}
		ShotImage->SetRenderScale(FVector2D(1.f, 1.f));
	}
	if (ShotText)
	{
		ShotText->SetText(Shots[Index].Text);
		ShotText->SetRenderOpacity(0.f);
	}
}

void UTGPrologueWidget::Finish()
{
	if (bLevelOpened)
	{
		return;
	}
	bLevelOpened = true;
	ShotIndex = INDEX_NONE;
	bFinishing = true;
	if (Fade)
	{
		Fade->SetRenderOpacity(1.f);
	}
	if (APlayerController* PlayerController = GetOwningPlayer())
	{
		UWidgetBlueprintLibrary::SetInputMode_GameOnly(PlayerController);
	}
	UTGTravelSubsystem::Travel(this, StartLevel);
}

void UTGPrologueWidget::BuildTree()
{
	using namespace TGPrologue;
	const UObject* TitleFont = LoadObject<UFont>(nullptr, TitleFontPath);
	const UObject* BodyFont = LoadObject<UFont>(nullptr, BodyFontPath);

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	auto Fill = [Root](UWidget* Widget)
	{
		UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Widget);
		Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		Slot->SetOffsets(FMargin(0.f));
	};

	// 검은 바탕 위 그림
	UBorder* Back = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Back"));
	Back->SetBrushColor(FLinearColor::Black);
	Fill(Back);
	ShotImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ShotImage"));
	ShotImage->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	ShotImage->SetColorAndOpacity(FLinearColor(0.86f, 0.84f, 0.8f, 1.f));
	Fill(ShotImage);

	// 글 뒤 아래쪽 먹 그늘
	UImage* Shade = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Shade"));
	if (UTexture2D* Glow = LoadObject<UTexture2D>(nullptr, GlowPath))
	{
		Shade->SetBrushFromTexture(Glow);
	}
	Shade->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	UCanvasPanelSlot* ShadeSlot = Root->AddChildToCanvas(Shade);
	ShadeSlot->SetAnchors(FAnchors(0.5f, 1.f));
	ShadeSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ShadeSlot->SetPosition(FVector2D(0.f, -120.f));
	ShadeSlot->SetSize(FVector2D(1900.f, 520.f));

	ShotText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ShotText"));
	ShotText->SetFont(FSlateFontInfo(TitleFont, TGUI::UISize(38)));
	ShotText->SetColorAndOpacity(FSlateColor(Paper));
	ShotText->SetJustification(ETextJustify::Center);
	ShotText->SetShadowOffset(FVector2D(0.f, 2.f));
	ShotText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	UCanvasPanelSlot* TextSlot = Root->AddChildToCanvas(ShotText);
	TextSlot->SetAnchors(FAnchors(0.5f, 1.f));
	TextSlot->SetAlignment(FVector2D(0.5f, 1.f));
	TextSlot->SetPosition(FVector2D(0.f, -110.f));
	TextSlot->SetAutoSize(true);

	SkipHint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SkipHint"));
	SkipHint->SetFont(FSlateFontInfo(BodyFont, 16));
	SkipHint->SetColorAndOpacity(FSlateColor(PaperDim));
	SkipHint->SetText(LOCTEXT("SkipHint", "F  다음     ESC  건너뛰기"));
	UCanvasPanelSlot* HintSlot = Root->AddChildToCanvas(SkipHint);
	HintSlot->SetAnchors(FAnchors(1.f, 1.f));
	HintSlot->SetAlignment(FVector2D(1.f, 1.f));
	HintSlot->SetPosition(FVector2D(-48.f, -36.f));
	HintSlot->SetAutoSize(true);

	Fade = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Fade"));
	Fade->SetBrushColor(FLinearColor::Black);
	Fade->SetVisibility(ESlateVisibility::HitTestInvisible);
	Fill(Fade);
}

#undef LOCTEXT_NAMESPACE
