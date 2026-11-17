#include "UI/TGNoticeWidget.h"
#include "UI/TGUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"

#define LOCTEXT_NAMESPACE "TGNotice"

namespace TGNotice
{
	const TCHAR* BandMaterialPath = TEXT("/Game/Taegeuk/UI/Materials/Instances/MI_UI_NoticeBand.MI_UI_NoticeBand");
	const TCHAR* BandTexturePath = TEXT("/Game/Taegeuk/UI/Textures/HUD/T_brush_band.T_brush_band");
	const TCHAR* TitleFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_SongMyung.F_SongMyung");
	const TCHAR* DetailFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_GowunBatang.F_GowunBatang");

	// 평소 한지빛 글씨, 각성 중 먹 글씨
	const FLinearColor Paper(0.945f, 0.918f, 0.859f, 1.f);
	const FLinearColor Ink(0.043f, 0.039f, 0.035f, 1.f);
	const FLinearColor SealRed(0.42f, 0.045f, 0.035f, 1.f);

	// 빠르게 시작해 천천히 멈추는 곡선
	float EaseOut(float T)
	{
		const float U = 1.f - FMath::Clamp(T, 0.f, 1.f);
		return 1.f - U * U * U;
	}
}

void UTGNoticeWidget::PushNotice(const FText& Title, const FText& Detail, float Duration, bool bStamp)
{
	FNotice& Notice = Queue.AddDefaulted_GetRef();
	Notice.Title = Title;
	Notice.Detail = Detail;
	Notice.Duration = FMath::Max(Duration, DrawSeconds + WipeSeconds + 0.2f);
	Notice.bStamp = bStamp;
}

void UTGNoticeWidget::SetAwakening(bool bActive)
{
	bAwake = bActive;
	ApplyColors();
}

int32 UTGNoticeWidget::GetPendingCount() const
{
	return Queue.Num() + (Elapsed >= 0.f ? 1 : 0);
}

TSharedRef<SWidget> UTGNoticeWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGNoticeWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 알림은 조작을 막지 않음
	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (NoticeRoot)
	{
		NoticeRoot->SetVisibility(ESlateVisibility::Collapsed);
	}
	ApplyColors();
}

void UTGNoticeWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (Elapsed < 0.f)
	{
		if (Queue.Num() > 0)
		{
			StartNext();
		}
		return;
	}
	if (!NoticeRoot || !Band)
	{
		Elapsed = -1.f;
		return;
	}

	Elapsed += InDeltaTime;
	const float WipeStart = CurDuration - WipeSeconds;
	if (Elapsed < WipeStart)
	{
		// 왼쪽에서 오른쪽으로 띠를 긋고 글씨가 뒤따라 나타남
		const float Draw = TGNotice::EaseOut(Elapsed / DrawSeconds);
		Band->SetRenderTransformPivot(FVector2D(0.f, 0.5f));
		Band->SetRenderScale(FVector2D(Draw, 1.f));
		NoticeRoot->SetRenderOpacity(1.f);
		const float TextAlpha = FMath::Clamp((Elapsed - DrawSeconds * 0.5f) / DrawSeconds, 0.f, 1.f);
		TitleText->SetRenderOpacity(TextAlpha);
		DetailText->SetRenderOpacity(TextAlpha);

		// 낙관은 띠가 다 그어진 뒤 크게 찍혔다가 자리를 잡음
		if (Stamp && bCurStamp)
		{
			const float StampT = FMath::Clamp((Elapsed - DrawSeconds - 0.15f) / 0.18f, 0.f, 1.f);
			Stamp->SetRenderOpacity(StampT > 0.f ? 1.f : 0.f);
			const float StampScale = FMath::Lerp(1.6f, 1.f, TGNotice::EaseOut(StampT));
			Stamp->SetRenderScale(FVector2D(StampScale, StampScale));
		}
	}
	else if (Elapsed < CurDuration)
	{
		// 오른쪽 끝을 두고 왼쪽부터 걷으며 흐려짐
		const float Wipe = FMath::Clamp((Elapsed - WipeStart) / WipeSeconds, 0.f, 1.f);
		Band->SetRenderTransformPivot(FVector2D(1.f, 0.5f));
		Band->SetRenderScale(FVector2D(1.f - 0.6f * Wipe, 1.f));
		NoticeRoot->SetRenderOpacity(1.f - Wipe);
	}
	else
	{
		NoticeRoot->SetVisibility(ESlateVisibility::Collapsed);
		Elapsed = -1.f;
	}
}

void UTGNoticeWidget::BuildTree()
{
	StampLabel = StampLabel.IsEmpty() ? LOCTEXT("Stamp", "완료") : StampLabel;

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas"));
	WidgetTree->RootWidget = Canvas;

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("NoticeRoot"));
	NoticeRoot = Root;
	if (UCanvasPanelSlot* RootSlot = Canvas->AddChildToCanvas(Root))
	{
		RootSlot->SetAnchors(FAnchors(0.5f, 0.f));
		RootSlot->SetAlignment(FVector2D(0.5f, 0.f));
		RootSlot->SetPosition(FVector2D(0.f, TopOffset));
		RootSlot->SetSize(BandSize);
	}

	// 먹 띠
	Band = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Band"));
	if (UMaterialInterface* BandMaterial = LoadObject<UMaterialInterface>(nullptr, TGNotice::BandMaterialPath))
	{
		Band->SetBrushFromMaterial(BandMaterial);
	}
	else if (UTexture2D* BandTexture = LoadObject<UTexture2D>(nullptr, TGNotice::BandTexturePath))
	{
		Band->SetBrushFromTexture(BandTexture);
	}
	if (UOverlaySlot* BandSlot = Root->AddChildToOverlay(Band))
	{
		BandSlot->SetHorizontalAlignment(HAlign_Fill);
		BandSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// 글씨 두 줄
	UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Lines"));
	if (UOverlaySlot* LinesSlot = Root->AddChildToOverlay(Lines))
	{
		LinesSlot->SetHorizontalAlignment(HAlign_Center);
		LinesSlot->SetVerticalAlignment(VAlign_Center);
		LinesSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	}
	const UObject* TitleFont = LoadObject<UFont>(nullptr, TGNotice::TitleFontPath);
	const UObject* DetailFont = LoadObject<UFont>(nullptr, TGNotice::DetailFontPath);

	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
	TitleText->SetFont(FSlateFontInfo(TitleFont, TGUI::UISize(30)));
	TitleText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* TitleSlot = Lines->AddChildToVerticalBox(TitleText))
	{
		TitleSlot->SetHorizontalAlignment(HAlign_Center);
	}

	DetailText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DetailText"));
	DetailText->SetFont(FSlateFontInfo(DetailFont, 15));
	DetailText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* DetailSlot = Lines->AddChildToVerticalBox(DetailText))
	{
		DetailSlot->SetHorizontalAlignment(HAlign_Center);
		DetailSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
	}

	// 붉은 낙관
	UBorder* Seal = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Stamp"));
	Seal->SetBrushColor(TGNotice::SealRed);
	Seal->SetPadding(FMargin(10.f, 6.f));
	UTextBlock* SealText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StampText"));
	SealText->SetFont(FSlateFontInfo(TitleFont, TGUI::UISize(22)));
	SealText->SetColorAndOpacity(FSlateColor(TGNotice::Paper));
	SealText->SetText(StampLabel);
	Seal->SetContent(SealText);
	Seal->SetRenderTransformAngle(8.f);
	Stamp = Seal;
	if (UOverlaySlot* SealSlot = Root->AddChildToOverlay(Seal))
	{
		SealSlot->SetHorizontalAlignment(HAlign_Right);
		SealSlot->SetVerticalAlignment(VAlign_Center);
		SealSlot->SetPadding(FMargin(0.f, 0.f, 70.f, 0.f));
	}
}

void UTGNoticeWidget::StartNext()
{
	if (Queue.Num() == 0 || !NoticeRoot || !TitleText || !DetailText)
	{
		return;
	}
	const FNotice Notice = Queue[0];
	Queue.RemoveAt(0);

	TitleText->SetText(Notice.Title);
	DetailText->SetText(Notice.Detail);
	DetailText->SetVisibility(Notice.Detail.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	bCurStamp = Notice.bStamp;
	if (Stamp)
	{
		Stamp->SetVisibility(bCurStamp ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Stamp->SetRenderOpacity(0.f);
	}
	CurDuration = Notice.Duration;
	Elapsed = 0.f;
	Band->SetRenderScale(FVector2D(0.f, 1.f));
	TitleText->SetRenderOpacity(0.f);
	DetailText->SetRenderOpacity(0.f);
	NoticeRoot->SetRenderOpacity(1.f);
	NoticeRoot->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UTGNoticeWidget::ApplyColors()
{
	const FLinearColor TextColor = bAwake ? TGNotice::Ink : TGNotice::Paper;
	if (TitleText)
	{
		TitleText->SetColorAndOpacity(FSlateColor(TextColor));
	}
	if (DetailText)
	{
		FLinearColor DetailColor = TextColor;
		DetailColor.A = 0.85f;
		DetailText->SetColorAndOpacity(FSlateColor(DetailColor));
	}
}

#undef LOCTEXT_NAMESPACE
