#include "UI/TGVictoryWidget.h"
#include "UI/TGUIStyle.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "TGVictory"

namespace TGVictory
{
	using namespace TGUI;

	inline const TCHAR* GlowPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_glow_soft.T_glow_soft");

	// 큰 글자는 바랜 금빛 한지색
	const FLinearColor TitleColor(0.93f, 0.84f, 0.62f, 1.f);

	constexpr float BandHeight = 320.f;
	constexpr float PopupWidth = 760.f;

	float EaseOut(float T)
	{
		const float U = 1.f - FMath::Clamp(T, 0.f, 1.f);
		return 1.f - U * U * U;
	}
}

void UTGVictoryWidget::ShowVictory(const FText& Title, const TArray<FTGVictoryLine>& Lines, const FText& PromptText)
{
	using namespace TGVictory;
	if (!TitleText || !RowBox)
	{
		return;
	}
	TitleText->SetText(Title);

	// 획득 창 줄을 새로 채움
	RowBox->ClearChildren();
	for (const FTGVictoryLine& Line : Lines)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (!Line.Icon.IsNull())
		{
			UImage* Icon = nullptr;
			UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(RingIcon(WidgetTree, 58.f, Icon));
			IconSlot->SetVerticalAlignment(VAlign_Center);
			IconSlot->SetPadding(FMargin(0.f, 0.f, 18.f, 0.f));
			SetIcon(Icon, Line.Icon);
		}
		UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(Text(WidgetTree, 23, Paper, Line.Label, true));
		LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* ValueSlot = Row->AddChildToHorizontalBox(Text(WidgetTree, 22, PaperDim, Line.Value, false, ETextJustify::Right));
		ValueSlot->SetVerticalAlignment(VAlign_Center);
		ValueSlot->SetPadding(FMargin(24.f, 0.f, 0.f, 0.f));
		RowBox->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 5.f));
	}
	PromptLabel->SetText(PromptText);

	bHasPopup = Lines.Num() > 0 || !PromptText.IsEmpty();
	bOpen = true;
	Elapsed = 0.f;
	BannerRoot->SetVisibility(ESlateVisibility::HitTestInvisible);
	BannerRoot->SetRenderOpacity(0.f);
	PopupRoot->SetVisibility(ESlateVisibility::Collapsed);
	// 줄은 판이 뜬 뒤 하나씩 번져 나오므로 처음엔 모두 투명
	RevealRows(0.f);
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UTGVictoryWidget::HideVictory()
{
	bOpen = false;
	bHasPopup = false;
	SetVisibility(ESlateVisibility::Collapsed);
}

bool UTGVictoryWidget::IsOpen() const
{
	return bOpen;
}

bool UTGVictoryWidget::IsPopupShown() const
{
	return bOpen && bHasPopup && Elapsed >= PopupDelay;
}

TSharedRef<SWidget> UTGVictoryWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGVictoryWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (!bOpen)
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UTGVictoryWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bOpen || !BannerRoot)
	{
		return;
	}
	Elapsed += InDeltaTime;

	// 띠: 천천히 떠올라 머물다 흐려짐
	const float OutStart = BannerInSeconds + BannerHoldSeconds;
	float BannerAlpha = 0.f;
	if (Elapsed < BannerInSeconds)
	{
		BannerAlpha = TGVictory::EaseOut(Elapsed / BannerInSeconds);
	}
	else if (Elapsed < OutStart)
	{
		BannerAlpha = 1.f;
	}
	else
	{
		BannerAlpha = 1.f - FMath::Clamp((Elapsed - OutStart) / BannerOutSeconds, 0.f, 1.f);
	}
	BannerRoot->SetRenderOpacity(BannerAlpha);
	const float Scale = FMath::Lerp(1.06f, 1.f, TGVictory::EaseOut(Elapsed / (BannerInSeconds + BannerHoldSeconds)));
	TitleText->SetRenderScale(FVector2D(Scale, Scale));
	if (Elapsed >= OutStart + BannerOutSeconds)
	{
		BannerRoot->SetVisibility(ESlateVisibility::Collapsed);
	}

	// 획득 창: 띠가 머무는 동안 아래에서 천천히 떠오르고, 안의 줄은 위에서부터 하나씩 번져 나옴. 키를 누를 때까지 남음
	if (bHasPopup && Elapsed >= PopupDelay)
	{
		const float Local = Elapsed - PopupDelay;
		const float T = TGVictory::EaseOut(Local / FMath::Max(PopupInSeconds, 0.01f));
		PopupRoot->SetVisibility(ESlateVisibility::HitTestInvisible);
		PopupRoot->SetRenderOpacity(T);
		PopupRoot->SetRenderTranslation(FVector2D(0.f, 24.f * (1.f - T)));
		RevealRows(Local);
	}
	else if (!bHasPopup && Elapsed >= OutStart + BannerOutSeconds)
	{
		HideVictory();
	}
}

void UTGVictoryWidget::RevealRows(float Local)
{
	// 판이 반쯤 떠올랐을 때 첫 줄부터 시작
	const float Start = PopupInSeconds * 0.35f;
	const float In = FMath::Max(RowInSeconds, 0.01f);
	int32 Index = 0;
	auto Reveal = [&](UWidget* Row)
	{
		if (!Row)
		{
			return;
		}
		const float R = TGVictory::EaseOut((Local - Start - Index * RowStaggerSeconds) / In);
		Row->SetRenderOpacity(R);
		Row->SetRenderTranslation(FVector2D(-14.f * (1.f - R), 0.f));
		++Index;
	};
	if (RowBox)
	{
		for (UWidget* Row : RowBox->GetAllChildren())
		{
			Reveal(Row);
		}
	}
	Reveal(PromptRow);
}

void UTGVictoryWidget::BuildTree()
{
	using namespace TGVictory;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// 가운데 띠: 가장자리가 흐린 먹 번짐 위에 큰 글자
	UOverlay* Banner = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Banner"));
	BannerRoot = Banner;
	if (UCanvasPanelSlot* BannerSlot = Root->AddChildToCanvas(Banner))
	{
		BannerSlot->SetAnchors(FAnchors(0.f, 0.42f, 1.f, 0.42f));
		BannerSlot->SetAlignment(FVector2D(0.f, 0.5f));
		// 번짐 그림을 화면보다 넓게 늘려 위아래만 흐려지게 함
		BannerSlot->SetOffsets(FMargin(-1100.f, 0.f, -1100.f, BandHeight));
	}
	UImage* Band = Image(WidgetTree, GlowPath, FLinearColor(0.f, 0.f, 0.f, 0.92f));
	UOverlaySlot* BandSlot = Banner->AddChildToOverlay(Band);
	BandSlot->SetHorizontalAlignment(HAlign_Fill);
	BandSlot->SetVerticalAlignment(VAlign_Fill);
	TitleText = Text(WidgetTree, 104, TitleColor, FText::GetEmpty(), true, ETextJustify::Center);
	TitleText->SetShadowOffset(FVector2D(0.f, 3.f));
	TitleText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f));
	TitleText->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	UOverlaySlot* TitleSlot = Banner->AddChildToOverlay(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
	TitleSlot->SetVerticalAlignment(VAlign_Center);

	// 아래 작은 획득 창
	FSlateBrush PopupBrush;
	PopupBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	PopupBrush.TintColor = FSlateColor(FLinearColor(0.02f, 0.02f, 0.018f, 0.86f));
	PopupBrush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(2.f, 2.f, 2.f, 2.f), FSlateColor(FLinearColor(0.72f, 0.69f, 0.63f, 0.55f)), 1.f);
	UBorder* Popup = Frame(WidgetTree, PopupBrush, FMargin(34.f, 20.f, 34.f, 18.f));
	USizeBox* PopupSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PopupSize"));
	PopupSize->SetWidthOverride(PopupWidth);
	PopupSize->SetContent(Popup);
	PopupRoot = PopupSize;
	if (UCanvasPanelSlot* PopupSlot = Root->AddChildToCanvas(PopupSize))
	{
		PopupSlot->SetAnchors(FAnchors(0.5f, 1.f));
		PopupSlot->SetAlignment(FVector2D(0.5f, 1.f));
		PopupSlot->SetPosition(FVector2D(0.f, -90.f));
		PopupSlot->SetAutoSize(true);
	}
	UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Popup->SetContent(Lines);
	RowBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Rows"));
	Lines->AddChildToVerticalBox(RowBox);

	// 키 안내
	UHorizontalBox* Prompt = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UBorder* Keycap = Frame(WidgetTree, KeycapBrush(true, 0.36f), FMargin(13.f, 3.f));
	Keycap->SetContent(Text(WidgetTree, 18, Paper, LOCTEXT("KeyF", "F"), true, ETextJustify::Center));
	Prompt->AddChildToHorizontalBox(Keycap)->SetVerticalAlignment(VAlign_Center);
	PromptLabel = Text(WidgetTree, 22, Paper, FText::GetEmpty());
	UHorizontalBoxSlot* PromptSlot = Prompt->AddChildToHorizontalBox(PromptLabel);
	PromptSlot->SetVerticalAlignment(VAlign_Center);
	PromptSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	PromptRow = Prompt;
	UVerticalBoxSlot* PromptRowSlot = Lines->AddChildToVerticalBox(Prompt);
	PromptRowSlot->SetHorizontalAlignment(HAlign_Right);
	PromptRowSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
}

#undef LOCTEXT_NAMESPACE
