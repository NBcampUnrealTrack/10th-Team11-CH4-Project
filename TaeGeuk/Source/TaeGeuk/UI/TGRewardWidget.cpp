#include "UI/TGRewardWidget.h"
#include "UI/TGItemUI.h"
#include "TGPlayerCharacter.h"
#include "UI/TGUIStyle.h"
#include "Component/TGEquipmentComponent.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "TGReward"

namespace TGReward
{
	using namespace TGUI;

	// 판 안쪽 좌표 (1300 x 900)
	const FVector2D PanelSize(1300.f, 900.f);
	const float NodeX[3] = { 300.f, 650.f, 1000.f };
	constexpr float NodeY = 245.f;
	constexpr float CardY = 380.f;
	constexpr float CardWidth = 330.f;
	constexpr float CardHeight = 300.f;
	constexpr float BandY = 708.f;
	constexpr float ButtonY = 806.f;
}

void UTGRewardWidget::ShowReward(ETGEquipSet Set, const FText& QuestName)
{
	using namespace TGReward;
	if (!HeaderText)
	{
		return;
	}
	RewardSet = Set;
	RewardItems.Reset();

	FTGSetInfo SetInfo;
	TGItemUI::FindSet(Set, SetInfo);
	HeaderText->SetText(QuestName.IsEmpty()
		? LOCTEXT("QuestDone", "퀘스트 완료")
		: FText::Format(LOCTEXT("QuestDoneName", "퀘스트 완료 · {0}"), QuestName));
	TitleText->SetText(FText::Format(LOCTEXT("SetGet", "{0} 세트 획득"), SetInfo.Name));

	// 차수 줄: 지난 차수는 체크, 지금은 먹 원, 다음은 옅은 원
	const TArray<FTGSetInfo> Sets = TGItemUI::GetSets();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const bool bValid = Sets.IsValidIndex(Index);
		const int32 Tier = bValid ? Sets[Index].Tier : Index + 1;
		const bool bPast = Tier < SetInfo.Tier;
		const bool bNow = Tier == SetInfo.Tier;
		NodeChecks[Index]->SetVisibility(bPast ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		NodeRings[Index]->SetVisibility(bPast ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
		SetImageSize(NodeRings[Index], bNow ? FVector2D(76.f, 76.f) : FVector2D(52.f, 52.f));
		NodeRings[Index]->SetColorAndOpacity(FLinearColor(Ink.R, Ink.G, Ink.B, bNow ? 1.f : 0.4f));
		NodeDots[Index]->SetVisibility(bNow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		if (bValid)
		{
			// 차수 줄은 세트 이름만
			NodeNames[Index]->SetText(Sets[Index].Name);
		}
		const float Alpha = bPast || bNow ? 1.f : 0.5f;
		NodeNames[Index]->SetRenderOpacity(Alpha);
		NodeSubs[Index]->SetRenderOpacity(Alpha);
		// 마디 사이 선: 오른쪽 마디까지 받았으면 진하게
		if (Index > 0)
		{
			NodeLines[Index - 1]->SetColorAndOpacity(FLinearColor(Ink.R, Ink.G, Ink.B, Tier <= SetInfo.Tier ? 1.f : 0.3f));
		}
	}

	// 세 부위 카드: 지금 입은 것과 비교
	const ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(GetOwningPlayerPawn());
	const UTGEquipmentComponent* Equipment = Player ? Player->FindComponentByClass<UTGEquipmentComponent>() : nullptr;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const ETGEquipSlot EquipSlot = TGItemUI::Slots[Index];
		FTGPartInfo Part;
		if (!TGItemUI::FindPart(Set, EquipSlot, Part))
		{
			continue;
		}
		RewardItems.Add(Part.ItemID);
		SetIcon(CardIcons[Index], Part.Icon);
		CardNames[Index]->SetText(Part.Name);
		CardStats[Index]->SetText(TGItemUI::StatText(EquipSlot, Part.Stat));
		FTGPartInfo Worn;
		if (Equipment && TGItemUI::FindItem(Equipment->GetEquipGear(EquipSlot), Worn))
		{
			CardCompares[Index]->SetText(Worn.ItemID == Part.ItemID
				? LOCTEXT("SameItem", "지금 입은 것과 같음")
				: FText::Format(LOCTEXT("Compare", "지금 {0} → {1}"), TGItemUI::Plus(Worn.Stat), TGItemUI::Plus(Part.Stat)));
		}
		else
		{
			CardCompares[Index]->SetText(FText::Format(LOCTEXT("CompareEmpty", "지금 0 → {0}"), TGItemUI::Plus(Part.Stat)));
		}
	}

	// 세트 효과와 바꾸면 사라지는 효과
	EffectText->SetText(SetInfo.Effect);
	FTGSetInfo OldSet;
	const bool bLoses = Equipment && Equipment->GetActiveSet() != ETGEquipSet::None && Equipment->GetActiveSet() != Set
		&& TGItemUI::FindSet(Equipment->GetActiveSet(), OldSet);
	LostText->SetText(bLoses ? FText::Format(LOCTEXT("Lost", "{0} 효과는 사라짐"), OldSet.Name) : FText::GetEmpty());

	bOpen = true;
	SetVisibility(ESlateVisibility::Visible);
}

void UTGRewardWidget::CloseWindow()
{
	bOpen = false;
	SetVisibility(ESlateVisibility::Collapsed);
}

bool UTGRewardWidget::IsOpen() const
{
	return bOpen;
}

ETGEquipSet UTGRewardWidget::GetRewardSet() const
{
	return RewardSet;
}

TArray<FName> UTGRewardWidget::GetRewardItems() const
{
	return RewardItems;
}

TSharedRef<SWidget> UTGRewardWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGRewardWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (!bOpen)
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UTGRewardWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 단추에 마우스가 오르면 살짝 띄움
	for (UButton* Button : { EquipButton.Get(), KeepButton.Get() })
	{
		if (Button)
		{
			Button->SetRenderTranslation(FVector2D(0.f, Button->IsHovered() ? -3.f : 0.f));
		}
	}
}

void UTGRewardWidget::HandleEquipClicked()
{
	OnEquipRequested.Broadcast();
}

void UTGRewardWidget::HandleKeepClicked()
{
	OnKeepRequested.Broadcast();
}

void UTGRewardWidget::BuildTree()
{
	using namespace TGReward;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// 뒤를 어둡게 + 가운데 한지 판
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.6f));
	Fill(Root, Dim);
	UBorder* Panel = Frame(WidgetTree, PaperBrush(), FMargin(0.f));
	if (UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetPosition(FVector2D::ZeroVector);
		PanelSlot->SetSize(PanelSize);
	}
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PanelCanvas"));
	Panel->SetContent(Canvas);

	// 머리글 · 제목
	HeaderText = Text(WidgetTree, 22, InkSoft, FText::GetEmpty(), false, ETextJustify::Center);
	PlaceAuto(Canvas, HeaderText, FVector2D(PanelSize.X * 0.5f, 50.f), FVector2D(0.5f, 0.f));
	TitleText = Text(WidgetTree, 64, Ink, FText::GetEmpty(), true, ETextJustify::Center);
	PlaceAuto(Canvas, TitleText, FVector2D(PanelSize.X * 0.5f, 86.f), FVector2D(0.5f, 0.f));

	// 차수 줄 (선 먼저, 마디를 위에)
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UImage* Line = Image(WidgetTree, DividerPath, Ink);
		Place(Canvas, Line, FVector2D(NodeX[Index] + 34.f, NodeY), FVector2D(NodeX[Index + 1] - NodeX[Index] - 68.f, 14.f), FVector2D(0.f, 0.5f));
		NodeLines.Add(Line);
	}
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FVector2D Center(NodeX[Index], NodeY);
		UImage* Check = Image(WidgetTree, CheckPath, Ink);
		Place(Canvas, Check, Center, FVector2D(56.f, 52.f), FVector2D(0.5f, 0.5f));
		UImage* Ring = Image(WidgetTree, EnsoPath, Ink, FVector2D(52.f, 52.f));
		PlaceAuto(Canvas, Ring, Center, FVector2D(0.5f, 0.5f));
		UImage* Dot = Image(WidgetTree, DotPath, Ink);
		Place(Canvas, Dot, Center, FVector2D(34.f, 34.f), FVector2D(0.5f, 0.5f));
		UTextBlock* Name = Text(WidgetTree, 24, Ink, FText::GetEmpty(), true, ETextJustify::Center);
		PlaceAuto(Canvas, Name, Center + FVector2D(0.f, 46.f), FVector2D(0.5f, 0.f));
		UTextBlock* Sub = Text(WidgetTree, 17, InkSoft, FText::GetEmpty(), false, ETextJustify::Center);
		PlaceAuto(Canvas, Sub, Center + FVector2D(0.f, 82.f), FVector2D(0.5f, 0.f));
		NodeChecks.Add(Check);
		NodeRings.Add(Ring);
		NodeDots.Add(Dot);
		NodeNames.Add(Name);
		NodeSubs.Add(Sub);
	}

	// 세 부위 카드
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UBorder* Card = Frame(WidgetTree, LineBrush(0.8f), FMargin(20.f, 18.f));
		Card->SetHorizontalAlignment(HAlign_Center);
		UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Card->SetContent(Lines);
		UImage* Icon = nullptr;
		Lines->AddChildToVerticalBox(RingIcon(WidgetTree, 112.f, Icon))->SetHorizontalAlignment(HAlign_Center);
		UTextBlock* Name = Text(WidgetTree, 24, Ink, FText::GetEmpty(), true, ETextJustify::Center);
		UVerticalBoxSlot* NameSlot = Lines->AddChildToVerticalBox(Name);
		NameSlot->SetHorizontalAlignment(HAlign_Center);
		NameSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
		UTextBlock* Stat = Text(WidgetTree, 28, Ink, FText::GetEmpty(), true, ETextJustify::Center);
		Lines->AddChildToVerticalBox(Stat)->SetHorizontalAlignment(HAlign_Center);
		UTextBlock* Compare = Text(WidgetTree, 18, RedText, FText::GetEmpty(), false, ETextJustify::Center);
		Lines->AddChildToVerticalBox(Compare)->SetHorizontalAlignment(HAlign_Center);
		Place(Canvas, Card, FVector2D(NodeX[Index], CardY), FVector2D(CardWidth, CardHeight), FVector2D(0.5f, 0.f));
		CardIcons.Add(Icon);
		CardNames.Add(Name);
		CardStats.Add(Stat);
		CardCompares.Add(Compare);
	}

	// 세트 효과 띠 (먹색 단색 판)
	UBorder* Band = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SetBand"));
	Band->SetBrushColor(FLinearColor(0.03f, 0.028f, 0.025f, 0.96f));
	Band->SetPadding(FMargin(34.f, 0.f));
	Band->SetVerticalAlignment(VAlign_Center);
	UHorizontalBox* BandRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Band->SetContent(BandRow);
	BandRow->AddChildToHorizontalBox(Text(WidgetTree, 19, PaperDim, LOCTEXT("SetEffect", "세트 효과")))->SetVerticalAlignment(VAlign_Center);
	EffectText = Text(WidgetTree, 28, Paper, FText::GetEmpty(), true, ETextJustify::Center);
	UHorizontalBoxSlot* EffectSlot = BandRow->AddChildToHorizontalBox(EffectText);
	EffectSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	EffectSlot->SetVerticalAlignment(VAlign_Center);
	LostText = Text(WidgetTree, 17, RedLight, FText::GetEmpty(), false, ETextJustify::Right);
	BandRow->AddChildToHorizontalBox(LostText)->SetVerticalAlignment(VAlign_Center);
	Place(Canvas, Band, FVector2D(NodeX[0] - CardWidth * 0.5f, BandY), FVector2D(NodeX[2] - NodeX[0] + CardWidth, 74.f));

	// 단추: F 바로 장착 / ESC 보관하기
	auto MakeButton = [this, Canvas](const FText& Key, const FText& Label, bool bInk, float X, float Width) -> UButton*
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Button->SetStyle(ClearButtonStyle(Button->GetStyle()));
		UBorder* Face = Frame(WidgetTree, bInk ? InkButtonBrush(0.8f) : LineBrush(0.8f), FMargin(40.f, 0.f));
		Face->SetHorizontalAlignment(HAlign_Center);
		Face->SetVerticalAlignment(VAlign_Center);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Face->SetContent(Row);
		UBorder* Keycap = Frame(WidgetTree, KeycapBrush(!bInk), FMargin(11.f, 3.f));
		Keycap->SetContent(Text(WidgetTree, 17, bInk ? Ink : Paper, Key, true, ETextJustify::Center));
		UHorizontalBoxSlot* KeySlot = Row->AddChildToHorizontalBox(Keycap);
		KeySlot->SetVerticalAlignment(VAlign_Center);
		KeySlot->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
		Row->AddChildToHorizontalBox(Text(WidgetTree, 24, bInk ? Paper : Ink, Label))->SetVerticalAlignment(VAlign_Center);
		ButtonContent(Button, Face);
		Place(Canvas, Button, FVector2D(X, ButtonY), FVector2D(Width, 72.f));
		return Button;
	};
	EquipButton = MakeButton(LOCTEXT("KeyF", "F"), LOCTEXT("EquipNow", "바로 장착"), true, 290.f, 330.f);
	KeepButton = MakeButton(LOCTEXT("KeyEsc", "ESC"), LOCTEXT("Keep", "보관하기"), false, 660.f, 330.f);
	EquipButton->OnClicked.AddDynamic(this, &UTGRewardWidget::HandleEquipClicked);
	KeepButton->OnClicked.AddDynamic(this, &UTGRewardWidget::HandleKeepClicked);
}

#undef LOCTEXT_NAMESPACE
