#include "UI/TGDialogueWidget.h"
#include "UI/TGUIStyle.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"

#define LOCTEXT_NAMESPACE "TGDialogue"

namespace TGDialogue
{
	using namespace TGUI;

	inline const TCHAR* PortraitRingPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_ring_portrait.T_ring_portrait");
	inline const TCHAR* ArrowPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_arrow.T_arrow");

	// 아래 한지 판 안쪽 좌표 (1440 x 250)
	const FVector2D BoxSize(1440.f, 250.f);
	constexpr float BoxBottom = 110.f;
	constexpr float PortraitSize = 290.f;
	const FVector2D PortraitCenter(40.f, 125.f);
	constexpr float TextX = 332.f;

	// 띠가 내려오고 판이 떠오르는 시간
	constexpr float OpenSeconds = 0.3f;

	float EaseOut(float T)
	{
		const float U = 1.f - FMath::Clamp(T, 0.f, 1.f);
		return 1.f - U * U * U;
	}
}

void UTGDialogueWidget::StartDialogue(const FText& Speaker, UTexture2D* Portrait, const TArray<FTGDialoguePage>& InPages)
{
	CollectLines();
	if (!NameText || LineTexts.Num() < 3 || InPages.Num() == 0)
	{
		return;
	}
	Pages = InPages;
	NameText->SetText(Speaker);
	PortraitImage->SetBrushFromTexture(Portrait);
	PortraitImage->SetVisibility(Portrait ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	bOpen = true;
	OpenTime = 0.f;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ShowPage(0);
}

bool UTGDialogueWidget::Advance()
{
	if (!bOpen)
	{
		return false;
	}
	// 쓰는 중이면 이 장을 바로 다 보임
	if (!IsPageWritten())
	{
		PageTime = GetLineCount() * LineSeconds + 1.f;
		return false;
	}
	if (PageIndex + 1 >= Pages.Num())
	{
		return true;
	}
	ShowPage(PageIndex + 1);
	return false;
}

void UTGDialogueWidget::Finish()
{
	bOpen = false;
	Pages.Reset();
	SetVisibility(ESlateVisibility::Collapsed);
}

bool UTGDialogueWidget::IsOpen() const
{
	return bOpen;
}

int32 UTGDialogueWidget::GetPageIndex() const
{
	return PageIndex;
}

bool UTGDialogueWidget::IsPageWritten() const
{
	return PageTime >= GetLineCount() * LineSeconds;
}

int32 UTGDialogueWidget::GetLineCount() const
{
	int32 Count = 0;
	for (const UTextBlock* Line : LineTexts)
	{
		Count += Line && !Line->GetText().IsEmpty() ? 1 : 0;
	}
	return FMath::Max(Count, 1);
}

void UTGDialogueWidget::ShowPage(int32 Index)
{
	PageIndex = Index;
	PageTime = 0.f;
	const FTGDialoguePage& Page = Pages[Index];

	// 큰 글은 두 줄까지 (셋째 줄부터는 둘째 줄에 이어 붙임)
	TArray<FString> Lines;
	Page.Text.ToString().ParseIntoArrayLines(Lines);
	FString First = Lines.IsValidIndex(0) ? Lines[0] : FString();
	FString Second;
	for (int32 Line = 1; Line < Lines.Num(); ++Line)
	{
		Second += (Line > 1 ? TEXT(" ") : TEXT("")) + Lines[Line];
	}
	LineTexts[0]->SetText(FText::FromString(First));
	LineTexts[1]->SetText(FText::FromString(Second));
	LineTexts[2]->SetText(Page.SubText);
	// 줄이 길면 오른쪽 다음 표시(먹 화살)에 닿지 않게 그 줄만 살짝 줄임
	const float MaxWidth = TGDialogue::BoxSize.X - 84.f - 48.f - TGDialogue::TextX;
	for (UTextBlock* Line : LineTexts)
	{
		Line->SetRenderOpacity(0.f);
		Line->SetRenderTransformPivot(FVector2D(0.f, 0.5f));
		Line->ForceLayoutPrepass();
		const float Width = Line->GetDesiredSize().X;
		const float Scale = Width > MaxWidth ? MaxWidth / Width : 1.f;
		Line->SetRenderScale(FVector2D(Scale, Scale));
	}
	NextMark->SetRenderOpacity(0.f);
}

TSharedRef<SWidget> UTGDialogueWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGDialogueWidget::CollectLines()
{
	if (LineTexts.Num() == 0 && Line0 && Line1 && Line2)
	{
		LineTexts = { Line0, Line1, Line2 };
	}
}

void UTGDialogueWidget::NativeConstruct()
{
	Super::NativeConstruct();
	CollectLines();
	if (!bOpen)
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UTGDialogueWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bOpen || !Box)
	{
		return;
	}

	// 위아래 먹 띠가 들어오고 판이 아래에서 떠오름
	OpenTime += InDeltaTime;
	const float Open = TGDialogue::EaseOut(OpenTime / TGDialogue::OpenSeconds);
	BandTop->SetRenderTranslation(FVector2D(0.f, -BandHeight * (1.f - Open)));
	BandBottom->SetRenderTranslation(FVector2D(0.f, BandHeight * (1.f - Open)));
	Box->SetRenderTranslation(FVector2D(0.f, 40.f * (1.f - Open)));
	Box->SetRenderOpacity(Open);

	// 한 줄씩 붓으로 쓰듯: 왼쪽에서 조금 밀려 들어오며 짙어짐
	PageTime += InDeltaTime;
	int32 Order = 0;
	for (UTextBlock* Line : LineTexts)
	{
		if (Line->GetText().IsEmpty())
		{
			continue;
		}
		const float T = FMath::Clamp((PageTime - Order * LineSeconds) / (LineSeconds * 0.85f), 0.f, 1.f);
		Line->SetRenderOpacity(TGDialogue::EaseOut(T));
		Line->SetRenderTranslation(FVector2D(-14.f * (1.f - TGDialogue::EaseOut(T)), 0.f));
		++Order;
	}

	// 다 쓰면 다음 표시가 천천히 깜박임
	if (IsPageWritten())
	{
		const float Blink = 0.75f + 0.25f * FMath::Cos(PageTime * 4.f);
		NextMark->SetRenderOpacity(Blink);
		NextMark->SetRenderTranslation(FVector2D(0.f, 3.f * FMath::Sin(PageTime * 4.f)));
	}
}

void UTGDialogueWidget::BuildTree()
{
	using namespace TGDialogue;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// 위아래 먹 띠
	BandTop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BandTop"));
	BandTop->SetBrushColor(FLinearColor(0.004f, 0.004f, 0.004f, 0.97f));
	if (UCanvasPanelSlot* TopSlot = Root->AddChildToCanvas(BandTop))
	{
		TopSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 0.f));
		TopSlot->SetOffsets(FMargin(0.f, 0.f, 0.f, BandHeight));
	}
	BandBottom = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BandBottom"));
	BandBottom->SetBrushColor(FLinearColor(0.004f, 0.004f, 0.004f, 0.97f));
	if (UCanvasPanelSlot* BottomSlot = Root->AddChildToCanvas(BandBottom))
	{
		BottomSlot->SetAnchors(FAnchors(0.f, 1.f, 1.f, 1.f));
		BottomSlot->SetAlignment(FVector2D(0.f, 1.f));
		BottomSlot->SetOffsets(FMargin(0.f, 0.f, 0.f, BandHeight));
	}

	// 아래 한지 판
	UBorder* Panel = Frame(WidgetTree, PaperBrush(), FMargin(0.f));
	Box = Panel;
	if (UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 1.f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 1.f));
		PanelSlot->SetPosition(FVector2D(60.f, -BoxBottom));
		PanelSlot->SetSize(BoxSize);
	}
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("BoxCanvas"));
	Panel->SetContent(Canvas);

	// 청동 원 초상 (판 왼쪽 끝에 걸침)
	// 초상 뒤 한지빛 원
	FSlateBrush CircleBrush;
	CircleBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	CircleBrush.TintColor = FSlateColor(FLinearColor(0.80f, 0.76f, 0.68f, 1.f));
	CircleBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	CircleBrush.OutlineSettings.Width = 0.f;
	UImage* Back = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("PortraitBack"));
	Back->SetBrush(CircleBrush);
	Place(Canvas, Back, PortraitCenter, FVector2D(PortraitSize * 0.8f, PortraitSize * 0.8f), FVector2D(0.5f, 0.5f));
	PortraitImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("PortraitImage"));
	Place(Canvas, PortraitImage, PortraitCenter, FVector2D(PortraitSize * 0.78f, PortraitSize * 0.78f), FVector2D(0.5f, 0.5f));
	Place(Canvas, Image(WidgetTree, PortraitRingPath), PortraitCenter, FVector2D(PortraitSize, PortraitSize), FVector2D(0.5f, 0.5f));

	// 붉은 낙관 이름
	UBorder* Seal = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Seal"));
	Seal->SetBrushColor(SealRed);
	Seal->SetPadding(FMargin(12.f, 10.f));
	NameText = Text(WidgetTree, 28, Paper, FText::GetEmpty(), true, ETextJustify::Center);
	Seal->SetContent(NameText);
	PlaceAuto(Canvas, Seal, FVector2D(200.f, 34.f));

	// 큰 글 두 줄 + 작은 글
	const float LineY[3] = { 30.f, 86.f, 152.f };
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UTextBlock* Line = Text(WidgetTree, Index < 2 ? 33 : 24, Index < 2 ? Ink : InkSoft, FText::GetEmpty());
		UseFont(Line, DialogueFontPath);
		PlaceAuto(Canvas, Line, FVector2D(TextX, LineY[Index]));
		(Index == 0 ? Line0 : Index == 1 ? Line1 : Line2) = Line;
	}

	// 다음 표시 (먹 화살)
	NextMark = Image(WidgetTree, ArrowPath, Ink, FVector2D(72.f, 46.f));
	NextMark->SetRenderTransformAngle(90.f);
	Place(Canvas, NextMark, FVector2D(BoxSize.X - 84.f, 92.f), FVector2D(72.f, 46.f), FVector2D(0.5f, 0.5f));

	// 아래 오른쪽 키 안내: F 계속 · ESC 넘김
	UHorizontalBox* Keys = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	auto AddKey = [this, Keys](const FText& Key, const FText& Label, bool bLast)
	{
		UBorder* Keycap = Frame(WidgetTree, KeycapBrush(false), FMargin(11.f, 3.f));
		Keycap->SetContent(Text(WidgetTree, 14, Ink, Key, true, ETextJustify::Center));
		Keys->AddChildToHorizontalBox(Keycap)->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* LabelSlot = Keys->AddChildToHorizontalBox(Text(WidgetTree, 20, Ink, Label));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		LabelSlot->SetPadding(FMargin(8.f, 0.f, bLast ? 0.f : 22.f, 0.f));
	};
	AddKey(LOCTEXT("KeyF", "F"), LOCTEXT("Continue", "계속"), false);
	AddKey(LOCTEXT("KeyEsc", "ESC"), LOCTEXT("Skip", "넘김"), true);
	PlaceAuto(Canvas, Keys, FVector2D(BoxSize.X - 50.f, BoxSize.Y - 34.f), FVector2D(1.f, 1.f));
}

#undef LOCTEXT_NAMESPACE
