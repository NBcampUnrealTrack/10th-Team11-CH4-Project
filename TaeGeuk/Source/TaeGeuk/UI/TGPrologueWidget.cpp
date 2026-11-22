#include "UI/TGPrologueWidget.h"
#include "UI/TGSessionSubsystem.h"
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
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#define LOCTEXT_NAMESPACE "TGPrologue"

namespace TGPrologue
{
	const TCHAR* TitleFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_SongMyung.F_SongMyung");
	const TCHAR* BodyFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_GowunBatang.F_GowunBatang");
	const TCHAR* GlowPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_glow_soft.T_glow_soft");
	const TCHAR* StrokePath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_divider_ink.T_divider_ink");
	// 장면 그림을 움직이는 재질과 장면 사이 먹 번짐 재질
	const TCHAR* ShotMaterialPath = TEXT("/Game/Taegeuk/UI/Materials/M_UI_Prologue.M_UI_Prologue");
	const TCHAR* InkMaterialPath = TEXT("/Game/Taegeuk/UI/Materials/M_UI_Travel.M_UI_Travel");

	const FLinearColor Paper(0.945f, 0.918f, 0.859f, 1.f);
	const FLinearColor PaperDim(0.72f, 0.69f, 0.63f, 1.f);

	// 먹이 걷히는 시간, 장면 끝에 먹이 덮는 시간, 넘기거나 건너뛸 때 덮는 시간
	constexpr float RevealSeconds = 1.2f;
	constexpr float CoverSeconds = 1.0f;
	constexpr float QuickCoverSeconds = 0.45f;
	// 글: 먹이 걷히기 시작한 뒤 나타나는 때와 걸리는 시간, 먹이 덮기 시작하면 사라지는 시간
	constexpr float TextDelay = 0.8f;
	constexpr float TextInSeconds = 1.0f;
	constexpr float TextOutSeconds = 0.4f;

	float Smooth(float X)
	{
		X = FMath::Clamp(X, 0.f, 1.f);
		return X * X * (3.f - 2.f * X);
	}

	float EaseOut(float X)
	{
		X = FMath::Clamp(X, 0.f, 1.f);
		return 1.f - FMath::Square(1.f - X);
	}

	FTGPrologueShot Shot(int32 Number, const FText& Text, float Seconds, FVector2D Zoom, FVector2D PanFrom, FVector2D PanTo,
		float Mist, float Snow = 0.f, float Rain = 0.f, float Petals = 0.f, float Embers = 0.f)
	{
		FTGPrologueShot Result;
		const FString Path = FString::Printf(TEXT("/Game/Taegeuk/UI/Textures/Prologue/T_prologue_%02d.T_prologue_%02d"), Number, Number);
		Result.Image = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(Path));
		Result.Text = Text;
		Result.Seconds = Seconds;
		Result.Zoom = Zoom;
		Result.PanFrom = PanFrom;
		Result.PanTo = PanTo;
		Result.Mist = Mist;
		Result.Snow = Snow;
		Result.Rain = Rain;
		Result.Petals = Petals;
		Result.Embers = Embers;
		return Result;
	}
}

UTGPrologueWidget::UTGPrologueWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	using namespace TGPrologue;
	// 기본 장면: 평화로운 현세 → 자연으로 돌아가는 천마신교 → 산으로 드는 검붉은 무복 → 닿지 않는 무림맹
	// → 집 안에서 기도하는 사람들 → 촌장에게 온 소식 → 마을로 오는 무림인
	Shots = {
		Shot(1, LOCTEXT("Shot1", "평화로운 현세.\n대부분의 무림은 일부 문파를 제외하곤 잊혀져 가고 있었다."), 7.f,
			FVector2D(1.03, 1.1), FVector2D(0.0, 0.012), FVector2D(0.0, -0.012), 0.4f, 0.f, 0.f, 0.35f),
		Shot(2, LOCTEXT("Shot2", "세상을 피로 뒤덮어 마로 물들이려고 했던 천마신교는\n하얀 눈과 시간으로 자연의 품으로 돌아가고 있었다."), 7.5f,
			FVector2D(1.1, 1.03), FVector2D(0.02, 0.0), FVector2D(-0.01, 0.0), 0.3f, 0.6f),
		Shot(3, LOCTEXT("Shot3", "그러나 검붉은 무복을 입고 산으로 들어가는 자들이\n보이기 시작했다는 소문이 들린다."), 7.f,
			FVector2D(1.04, 1.14), FVector2D(0.0, 0.015), FVector2D(0.0, -0.04), 0.2f, 0.5f, 0.f, 0.f, 0.35f),
		Shot(4, LOCTEXT("Shot4", "마을을 떠났던 사람들이 돌아오지 않기 시작하자\n촌장과 사람들은 무림맹에 글을 보내지만 소식은 닿지 않았다."), 8.f,
			FVector2D(1.1, 1.05), FVector2D(0.0, -0.03), FVector2D(0.0, -0.015), 0.2f, 0.f, 0.85f),
		Shot(5, LOCTEXT("Shot5", "사람들은 그저 눈과 귀를 막고 집 안에서 기도할 뿐이었다."), 6.5f,
			FVector2D(1.05, 1.1), FVector2D(-0.02, 0.0), FVector2D(0.02, 0.0), 0.35f, 0.f, 0.f, 0.f, 0.15f),
		Shot(6, LOCTEXT("Shot6", "그런 날. 촌장에게 한 소식이 오게 되는데"), 5.5f,
			FVector2D(1.05, 1.13), FVector2D(-0.01, -0.01), FVector2D(0.02, -0.02), 0.35f),
		Shot(7, LOCTEXT("Shot7", "무림인으로 보이는 자가 마을에 오고 있다는 것이었다."), 7.5f,
			FVector2D(1.04, 1.12), FVector2D(0.0, 0.01), FVector2D(0.0, -0.02), 0.4f, 0.f, 0.f, 0.2f)
	};
	SetIsFocusable(true);
}

void UTGPrologueWidget::BeginLeave(float Seconds)
{
	if (LeaveTime >= 0.f)
	{
		// 이미 덮는 중이면 남은 시간만 줄임
		const float Covered = FMath::Clamp((ShotTime - LeaveTime) / FMath::Max(LeaveSeconds, 0.01f), 0.f, 1.f);
		if (Seconds < LeaveSeconds * (1.f - Covered))
		{
			LeaveSeconds = Seconds / FMath::Max(1.f - Covered, 0.01f);
			LeaveTime = ShotTime - Covered * LeaveSeconds;
		}
		return;
	}
	LeaveTime = ShotTime;
	LeaveSeconds = Seconds;
}

void UTGPrologueWidget::NextShot()
{
	if (bFinishing)
	{
		return;
	}
	BeginLeave(TGPrologue::QuickCoverSeconds);
}

void UTGPrologueWidget::Skip()
{
	if (bFinishing)
	{
		return;
	}
	bFinishing = true;
	BeginLeave(TGPrologue::QuickCoverSeconds);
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

	// 장면 끝: 먹이 덮기 시작
	if (LeaveTime < 0.f && ShotTime >= Current.Seconds - CoverSeconds)
	{
		BeginLeave(CoverSeconds);
	}
	const float Reveal = EaseOut(ShotTime / RevealSeconds);
	const float Cover = LeaveTime >= 0.f ? Smooth((ShotTime - LeaveTime) / FMath::Max(LeaveSeconds, 0.01f)) : 0.f;

	// 먹은 덮는 중이면 번져 오고 아니면 걷힘, 다 덮이면 검게 고정
	if (InkMaterial)
	{
		const bool bCovering = LeaveTime >= 0.f;
		InkMaterial->SetScalarParameterValue(TEXT("Progress"), bCovering ? Cover : Reveal);
		InkMaterial->SetScalarParameterValue(TEXT("Reveal"), bCovering ? 0.f : 1.f);
		if (InkImage)
		{
			InkImage->SetVisibility(bCovering || Reveal < 1.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
		if (Fade)
		{
			Fade->SetRenderOpacity(Cover >= 1.f || ShotTime < 0.02f ? 1.f : 0.f);
		}
	}
	else if (Fade)
	{
		// 먹 재질이 없으면 어둠으로만 넘어감
		Fade->SetRenderOpacity(FMath::Max(1.f - Reveal, Cover));
	}

	// 그림: 장면 시간 동안 확대 · 이동
	const float U = FMath::Clamp(ShotTime / FMath::Max(Current.Seconds, 1.f), 0.f, 1.f);
	const float Move = U * U * (3.f - 2.f * U) * 0.35f + U * 0.65f;
	const float Zoom = FMath::Lerp(Current.Zoom.X, Current.Zoom.Y, Move);
	const FVector2D Pan = FMath::Lerp(Current.PanFrom, Current.PanTo, Move);
	if (ShotMaterial)
	{
		ShotMaterial->SetVectorParameterValue(TEXT("View"), FLinearColor(Zoom, Pan.X, Pan.Y, 0.f));
	}
	else if (ShotImage)
	{
		ShotImage->SetRenderScale(FVector2D(Zoom, Zoom));
		ShotImage->SetRenderTranslation(-Pan * MyGeometry.GetLocalSize() * Zoom);
	}

	// 글: 먹이 걷힌 뒤 조금 늦게 떠오르고, 먹이 덮기 시작하면 사라짐
	const float TextIn = EaseOut((ShotTime - TextDelay) / TextInSeconds);
	const float TextOut = LeaveTime >= 0.f ? FMath::Clamp((ShotTime - LeaveTime) / TextOutSeconds, 0.f, 1.f) : 0.f;
	const float TextAlpha = TextIn * (1.f - TextOut);
	if (ShotText)
	{
		ShotText->SetRenderOpacity(TextAlpha);
		ShotText->SetRenderTranslation(FVector2D(0.f, 12.f * (1.f - TextIn)));
	}
	if (TextStroke)
	{
		TextStroke->SetRenderOpacity(TextAlpha * 0.85f);
		TextStroke->SetRenderScale(FVector2D(0.4f + 0.6f * TextIn, 1.f));
	}

	if (Cover >= 1.f)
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
	const FTGPrologueShot& Current = Shots[Index];
	UTexture2D* Texture = Current.Image.LoadSynchronous();
	if (ShotMaterial)
	{
		if (Texture)
		{
			ShotMaterial->SetTextureParameterValue(TEXT("Tex"), Texture);
		}
		ShotMaterial->SetVectorParameterValue(TEXT("View"), FLinearColor(Current.Zoom.X, Current.PanFrom.X, Current.PanFrom.Y, 0.f));
		ShotMaterial->SetScalarParameterValue(TEXT("Mist"), Current.Mist);
		ShotMaterial->SetScalarParameterValue(TEXT("Snow"), Current.Snow);
		ShotMaterial->SetScalarParameterValue(TEXT("Rain"), Current.Rain);
		ShotMaterial->SetScalarParameterValue(TEXT("Petals"), Current.Petals);
		ShotMaterial->SetScalarParameterValue(TEXT("Embers"), Current.Embers);
	}
	else if (ShotImage)
	{
		if (Texture)
		{
			ShotImage->SetBrushFromTexture(Texture);
		}
		ShotImage->SetRenderScale(FVector2D(Current.Zoom.X, Current.Zoom.X));
	}
	if (InkMaterial)
	{
		InkMaterial->SetScalarParameterValue(TEXT("Progress"), 0.f);
		InkMaterial->SetScalarParameterValue(TEXT("Reveal"), 1.f);
	}
	if (ShotText)
	{
		ShotText->SetText(Current.Text);
		ShotText->SetRenderOpacity(0.f);
	}
	if (TextStroke)
	{
		TextStroke->SetRenderOpacity(0.f);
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
	// 클리어 시간은 프롤로그가 끝난 뒤부터 셈
	if (UTGSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSessionSubsystem>() : nullptr)
	{
		Session->RestartPlayClock();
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

	// 검은 바탕 위 장면 그림
	UBorder* Back = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Back"));
	Back->SetBrushColor(FLinearColor::Black);
	Fill(Back);
	ShotImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ShotImage"));
	ShotImage->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, ShotMaterialPath))
	{
		ShotMaterial = UMaterialInstanceDynamic::Create(Base, this);
		ShotImage->SetBrushFromMaterial(ShotMaterial);
	}
	else
	{
		ShotImage->SetColorAndOpacity(FLinearColor(0.86f, 0.84f, 0.8f, 1.f));
	}
	Fill(ShotImage);

	// 글 뒤 아래쪽 먹 그늘
	UImage* Shade = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Shade"));
	if (UTexture2D* Glow = LoadObject<UTexture2D>(nullptr, GlowPath))
	{
		Shade->SetBrushFromTexture(Glow);
	}
	Shade->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
	UCanvasPanelSlot* ShadeSlot = Root->AddChildToCanvas(Shade);
	ShadeSlot->SetAnchors(FAnchors(0.5f, 1.f));
	ShadeSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ShadeSlot->SetPosition(FVector2D(0.f, -120.f));
	ShadeSlot->SetSize(FVector2D(1900.f, 520.f));

	// 글 아래 가는 붓 획
	TextStroke = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("TextStroke"));
	if (UTexture2D* Stroke = LoadObject<UTexture2D>(nullptr, StrokePath))
	{
		TextStroke->SetBrushFromTexture(Stroke);
	}
	TextStroke->SetColorAndOpacity(FLinearColor(0.62f, 0.07f, 0.06f, 1.f));
	TextStroke->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	UCanvasPanelSlot* StrokeSlot = Root->AddChildToCanvas(TextStroke);
	StrokeSlot->SetAnchors(FAnchors(0.5f, 1.f));
	StrokeSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	StrokeSlot->SetPosition(FVector2D(0.f, -82.f));
	StrokeSlot->SetSize(FVector2D(520.f, 14.f));

	ShotText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ShotText"));
	ShotText->SetFont(FSlateFontInfo(TitleFont, TGUI::UISize(38)));
	ShotText->SetColorAndOpacity(FSlateColor(Paper));
	ShotText->SetJustification(ETextJustify::Center);
	ShotText->SetShadowOffset(FVector2D(0.f, 2.f));
	ShotText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	UCanvasPanelSlot* TextSlot = Root->AddChildToCanvas(ShotText);
	TextSlot->SetAnchors(FAnchors(0.5f, 1.f));
	TextSlot->SetAlignment(FVector2D(0.5f, 1.f));
	TextSlot->SetPosition(FVector2D(0.f, -100.f));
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

	// 장면 사이 먹 번짐과 다 덮였을 때의 검은 막
	InkImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Ink"));
	InkImage->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, InkMaterialPath))
	{
		InkMaterial = UMaterialInstanceDynamic::Create(Base, this);
		InkImage->SetBrushFromMaterial(InkMaterial);
	}
	else
	{
		InkImage->SetVisibility(ESlateVisibility::Collapsed);
	}
	Fill(InkImage);

	Fade = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Fade"));
	Fade->SetBrushColor(FLinearColor::Black);
	Fade->SetVisibility(ESlateVisibility::HitTestInvisible);
	Fill(Fade);
}

#undef LOCTEXT_NAMESPACE
