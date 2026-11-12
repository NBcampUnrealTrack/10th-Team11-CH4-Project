#include "UI/TGEquipWidget.h"
#include "TGGameInstance.h"
#include "UI/TGItemUI.h"
#include "TGPlayerCharacter.h"
#include "UI/TGSessionSubsystem.h"
#include "UI/TGUIStyle.h"
#include "Component/TGEquipmentComponent.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "TGEquip"

namespace TGEquip
{
	using namespace TGUI;

	// 판 안쪽 좌표 (1680 x 960)
	const FVector2D PanelSize(1680.f, 960.f);
	const FVector2D HeroPos(660.f, 40.f);
	const FVector2D HeroSize(400.f, 754.f);

	// 부위별 고리 가운데와 몸에 이은 자리 (왼손 · 오른손 · 목)
	const FVector2D RingCenters[3] = { FVector2D(1085.f, 430.f), FVector2D(560.f, 600.f), FVector2D(560.f, 250.f) };
	const FVector2D BodyPoints[3] = { FVector2D(972.f, 357.f), FVector2D(720.f, 492.f), FVector2D(856.f, 228.f) };
	constexpr float RingSize = 116.f;

	constexpr float ColumnX = 1180.f;
	constexpr float ColumnWidth = 450.f;
	constexpr float TabGap = 9.f;
	constexpr float TabWidth = (ColumnWidth - TabGap * 2.f) / 3.f;
	constexpr float TabY = 142.f;
	constexpr float TabHeight = 60.f;
	constexpr float CardHeight = 150.f;
	const float CardY[3] = { 226.f, 391.f, 556.f };

	constexpr float SetY = 806.f;
	const float SetX[3] = { 70.f, 590.f, 1110.f };
	constexpr float SetWidth = 500.f;
	constexpr float SetHeight = 124.f;

	constexpr float NotOwnedOpacity = 0.45f;
}

void UTGEquipWidget::OpenWindow()
{
	bOpen = true;
	Refresh();
	SetVisibility(ESlateVisibility::Visible);
}

void UTGEquipWidget::CloseWindow()
{
	bOpen = false;
	SetVisibility(ESlateVisibility::Collapsed);
}

bool UTGEquipWidget::IsOpen() const
{
	return bOpen;
}

void UTGEquipWidget::SelectSlotTab(int32 Index)
{
	SelectedTab = FMath::Clamp(Index, 0, 2);
	Refresh();
}

bool UTGEquipWidget::EquipCard(int32 CardIndex)
{
	if (!CardItems.IsValidIndex(CardIndex) || !CardEquippable[CardIndex])
	{
		return false;
	}
	const ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(GetOwningPlayerPawn());
	UTGEquipmentComponent* Equipment = Player ? Player->FindComponentByClass<UTGEquipmentComponent>() : nullptr;
	const bool bEquipped = Equipment && Equipment->Equip(CardItems[CardIndex]);
	Refresh();
	return bEquipped;
}

void UTGEquipWidget::Refresh()
{
	using namespace TGEquip;
	if (StatValues.Num() < 4 || CardButtons.Num() < 3 || SetFrames.Num() < 3)
	{
		return;
	}

	const ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(GetOwningPlayerPawn());
	const UTGEquipmentComponent* Equipment = Player ? Player->FindComponentByClass<UTGEquipmentComponent>() : nullptr;
	const UTGGameInstance* GameInstance = Cast<UTGGameInstance>(GetGameInstance());
	const UTGSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSessionSubsystem>() : nullptr;

	auto IsEquipped = [Equipment](const FTGPartInfo& Part)
	{
		return Equipment && !Part.ItemID.IsNone() && Equipment->GetEquipGear(Part.Slot) == Part.ItemID;
	};
	auto IsOwned = [&IsEquipped, Session](const FTGPartInfo& Part)
	{
		return IsEquipped(Part) || (Session && Session->IsItemOwned(Part.ItemID));
	};

	// 능력치: 레벨 옆은 경험치, 나머지 옆은 장비로 오른 값
	if (GameInstance)
	{
		StatValues[0]->SetText(FText::AsNumber(GameInstance->GetLevel()));
		// 최고 레벨이면 레벨 옆은 비움
		StatBonuses[0]->SetText(GameInstance->IsMaxLevel()
			? FText::GetEmpty()
			: FText::Format(LOCTEXT("ExpPercent", "경험치 {0}%"), FText::AsNumber(FMath::FloorToInt(GameInstance->GetLevelProgress() * 100.f))));
	}
	const float Values[3] = {
		Player ? Player->MaxHealth : 0.f,
		Player ? Player->GetCurrentAttackPower() : 0.f,
		Player ? Player->MaxStamina : 0.f
	};
	const float Bonuses[3] = {
		Equipment ? Equipment->GetBonusHealth() : 0.f,
		Equipment ? Equipment->GetBonusAttack() : 0.f,
		Equipment ? Equipment->GetBonusStamina() : 0.f
	};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		StatValues[Index + 1]->SetText(FText::AsNumber(FMath::RoundToInt(Values[Index])));
		StatBonuses[Index + 1]->SetText(Bonuses[Index] > 0.f ? TGItemUI::Plus(Bonuses[Index]) : FText::GetEmpty());
	}

	// 주인공 둘레의 세 고리: 입은 것
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FTGPartInfo Part;
		FTGSetInfo SetInfo;
		if (Equipment && TGItemUI::FindItem(Equipment->GetEquipGear(TGItemUI::Slots[Index]), Part))
		{
			SetIcon(SlotIcons[Index], Part.Icon);
			TGItemUI::FindSet(Part.Set, SetInfo);
			SlotDetails[Index]->SetText(FText::Format(LOCTEXT("SlotDetail", "{0} · {1}"), SetInfo.Name, TGItemUI::StatText(Part.Slot, Part.Stat)));
		}
		else
		{
			SetIcon(SlotIcons[Index], TSoftObjectPtr<UTexture2D>());
			SlotDetails[Index]->SetText(FText::GetEmpty());
		}
	}

	// 부위 탭
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const bool bSelected = Index == SelectedTab;
		TabFrames[Index]->SetBrush(bSelected ? TagInkBrush(0.6f) : OutlineBrush());
		TabTexts[Index]->SetColorAndOpacity(FSlateColor(bSelected ? Paper : Ink));
	}

	// 고른 부위의 1 · 2 · 3차
	const TArray<FTGSetInfo> Sets = TGItemUI::GetSets();
	CardItems.Init(NAME_None, 3);
	CardEquippable.Init(false, 3);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FTGPartInfo Part;
		const bool bShow = Sets.IsValidIndex(Index) && TGItemUI::FindPart(Sets[Index].Set, TGItemUI::Slots[SelectedTab], Part);
		CardButtons[Index]->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bShow)
		{
			continue;
		}
		const bool bEquipped = IsEquipped(Part);
		const bool bOwned = IsOwned(Part);
		SetIcon(CardIcons[Index], Part.Icon);
		CardTiers[Index]->SetVisibility(ESlateVisibility::Collapsed);
		CardNames[Index]->SetText(Part.Name);
		CardStats[Index]->SetText(TGItemUI::StatText(Part.Slot, Part.Stat));
		// 입은 장비는 '장착 중', 가졌지만 안 입은 장비는 '장착', 없는 장비는 표시 없음
		CardTags[Index]->SetVisibility(bOwned ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		CardTags[Index]->SetBrush(PillBrush(bEquipped));
		CardTagTexts[Index]->SetText(bEquipped ? LOCTEXT("TagWearing", "장착 중") : LOCTEXT("TagEquip", "장착"));
		CardTagTexts[Index]->SetColorAndOpacity(FSlateColor(bEquipped ? Paper : Ink));
		CardConditions[Index]->SetVisibility(ESlateVisibility::Collapsed);
		CardConditions[Index]->SetText(Sets[Index].Condition);
		CardButtons[Index]->SetRenderOpacity(bOwned ? 1.f : NotOwnedOpacity);
		CardItems[Index] = Part.ItemID;
		CardEquippable[Index] = bOwned && !bEquipped;
	}

	// 세트 줄: 지금 맞춘 세트만 먹으로 채움
	for (int32 Index = 0; Index < 3; ++Index)
	{
		if (!Sets.IsValidIndex(Index))
		{
			SetFrames[Index]->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		int32 Worn = 0;
		bool bAllOwned = true;
		for (const ETGEquipSlot EquipSlot : TGItemUI::Slots)
		{
			FTGPartInfo Part;
			if (TGItemUI::FindPart(Sets[Index].Set, EquipSlot, Part))
			{
				Worn += IsEquipped(Part) ? 1 : 0;
				bAllOwned &= IsOwned(Part);
			}
		}
		const bool bActive = Equipment && Equipment->GetActiveSet() == Sets[Index].Set;
		SetFrames[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
		SetFrames[Index]->SetBrush(bActive ? SolidBrush(FLinearColor(0.03f, 0.028f, 0.025f, 0.96f)) : LineBrush(0.8f));
		SetFrames[Index]->SetRenderOpacity(bAllOwned || Worn > 0 ? 1.f : NotOwnedOpacity);
		SetTiers[Index]->SetVisibility(ESlateVisibility::Collapsed);
		SetNames[Index]->SetText(FText::Format(LOCTEXT("SetName", "{0} 세트"), Sets[Index].Name));
		SetNames[Index]->SetColorAndOpacity(FSlateColor(bActive ? Paper : Ink));
		FText Status = FText::GetEmpty();
		if (bActive)
		{
			Status = LOCTEXT("SetActive", "3 / 3 장착");
		}
		else if (Worn > 0)
		{
			Status = FText::Format(LOCTEXT("SetWorn", "{0} / 3 장착"), FText::AsNumber(Worn));
		}
		SetStatuses[Index]->SetText(Status);
		SetStatuses[Index]->SetColorAndOpacity(FSlateColor(bActive ? PaperDim : InkSoft));
		SetEffects[Index]->SetText(Sets[Index].Effect);
		SetEffects[Index]->SetColorAndOpacity(FSlateColor(bActive ? Paper : Ink));
		for (int32 Gem = 0; Gem < 3; ++Gem)
		{
			UImage* Diamond = SetDiamonds[Index * 3 + Gem];
			Diamond->SetBrushFromTexture(Texture(Gem < Worn ? DiamondFillPath : DiamondPath));
			Diamond->SetColorAndOpacity(bActive ? Paper : Ink);
		}
	}
}

TSharedRef<SWidget> UTGEquipWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGEquipWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (!bOpen)
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UTGEquipWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 입을 수 있는 카드에 마우스가 오르면 살짝 밀어 누를 수 있음을 보임
	for (int32 Index = 0; Index < CardButtons.Num(); ++Index)
	{
		const bool bLift = CardEquippable.IsValidIndex(Index) && CardEquippable[Index] && CardButtons[Index]->IsHovered();
		CardButtons[Index]->SetRenderTranslation(FVector2D(bLift ? -6.f : 0.f, 0.f));
	}
	if (CloseButton)
	{
		CloseButton->SetRenderTranslation(FVector2D(0.f, CloseButton->IsHovered() ? -3.f : 0.f));
	}
	for (int32 Index = 0; Index < TabButtons.Num(); ++Index)
	{
		TabButtons[Index]->SetRenderTranslation(FVector2D(0.f, TabButtons[Index]->IsHovered() && Index != SelectedTab ? -3.f : 0.f));
	}
}

void UTGEquipWidget::HandleTab0()
{
	SelectSlotTab(0);
}

void UTGEquipWidget::HandleTab1()
{
	SelectSlotTab(1);
}

void UTGEquipWidget::HandleTab2()
{
	SelectSlotTab(2);
}

void UTGEquipWidget::HandleCard0()
{
	EquipCard(0);
}

void UTGEquipWidget::HandleCard1()
{
	EquipCard(1);
}

void UTGEquipWidget::HandleCard2()
{
	EquipCard(2);
}

void UTGEquipWidget::HandleCloseClicked()
{
	OnCloseRequested.Broadcast();
}

void UTGEquipWidget::BuildTree()
{
	using namespace TGEquip;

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

	// 제목과 닫기
	PlaceAuto(Canvas, Text(WidgetTree, 60, Ink, LOCTEXT("Title", "장비"), true), FVector2D(70.f, 36.f));
	Place(Canvas, Image(WidgetTree, DividerPath, Ink), FVector2D(62.f, 118.f), FVector2D(240.f, 16.f));
	// 'I 닫기' 단추
	CloseButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("CloseButton"));
	CloseButton->SetStyle(ClearButtonStyle(CloseButton->GetStyle()));
	UHorizontalBox* CloseRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UBorder* CloseKey = Frame(WidgetTree, KeycapBrush(false, 0.42f), FMargin(18.f, 6.f));
	CloseKey->SetContent(Text(WidgetTree, 24, Ink, LOCTEXT("KeyI", "I"), true, ETextJustify::Center));
	CloseRow->AddChildToHorizontalBox(CloseKey)->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* CloseLabelSlot = CloseRow->AddChildToHorizontalBox(Text(WidgetTree, 28, Ink, LOCTEXT("Close", "닫기"), true));
	CloseLabelSlot->SetVerticalAlignment(VAlign_Center);
	CloseLabelSlot->SetPadding(FMargin(12.f, 0.f, 6.f, 0.f));
	ButtonContent(CloseButton, CloseRow);
	PlaceAuto(Canvas, CloseButton, FVector2D(PanelSize.X - 60.f, 46.f), FVector2D(1.f, 0.f));
	CloseButton->OnClicked.AddDynamic(this, &UTGEquipWidget::HandleCloseClicked);

	// 왼쪽 능력치
	PlaceAuto(Canvas, Text(WidgetTree, 30, Ink, LOCTEXT("Stats", "능력치"), true), FVector2D(70.f, 160.f));
	const TArray<FText> StatLabels = {
		LOCTEXT("Level", "레벨"),
		LOCTEXT("Health", "체력"),
		LOCTEXT("Attack", "공격력"),
		LOCTEXT("Stamina", "스태미나")
	};
	for (int32 Index = 0; Index < StatLabels.Num(); ++Index)
	{
		const float Y = 225.f + Index * 100.f;
		PlaceAuto(Canvas, Text(WidgetTree, 24, InkSoft, StatLabels[Index]), FVector2D(70.f, Y));
		UTextBlock* Value = Text(WidgetTree, 38, Ink, FText::GetEmpty(), true, ETextJustify::Right);
		PlaceAuto(Canvas, Value, FVector2D(380.f, Y - 10.f), FVector2D(1.f, 0.f));
		UTextBlock* Bonus = Text(WidgetTree, Index == 0 ? 17 : 22, Index == 0 ? InkSoft : RedText, FText::GetEmpty());
		PlaceAuto(Canvas, Bonus, FVector2D(392.f, Y + (Index == 0 ? 8.f : 4.f)));
		Place(Canvas, Image(WidgetTree, DividerPath, Ink), FVector2D(66.f, Y + 54.f), FVector2D(410.f, 12.f));
		StatValues.Add(Value);
		StatBonuses.Add(Bonus);
	}

	// 가운데 주인공과 세 부위
	Place(Canvas, Image(WidgetTree, HeroPath), HeroPos, HeroSize);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FVector2D Center = RingCenters[Index];
		const FVector2D Body = BodyPoints[Index];
		const FVector2D Direction = (Body - Center).GetSafeNormal();
		const FVector2D Start = Center + Direction * (RingSize * 0.5f + 8.f);
		constexpr int32 DotCount = 7;
		for (int32 Dot = 0; Dot < DotCount; ++Dot)
		{
			const FVector2D Point = FMath::Lerp(Start, Body, (Dot + 0.5f) / DotCount);
			Place(Canvas, Image(WidgetTree, DotPath, FLinearColor(0.32f, 0.29f, 0.26f, 0.8f)), Point, FVector2D(6.f, 6.f), FVector2D(0.5f, 0.5f));
		}
		Place(Canvas, Image(WidgetTree, DotPath, SealRed), Body, FVector2D(12.f, 12.f), FVector2D(0.5f, 0.5f));

		UImage* Icon = nullptr;
		Place(Canvas, RingIcon(WidgetTree, RingSize, Icon), Center, FVector2D(RingSize, RingSize), FVector2D(0.5f, 0.5f));
		SlotIcons.Add(Icon);
		// 부위 이름 · 설명은 주인공 그림 위에 걸려도 읽히게 한지색 테두리
		auto PaperOutline = [](UTextBlock* Label, int32 Size)
		{
			FSlateFontInfo Font = Label->GetFont();
			Font.OutlineSettings.OutlineSize = Size;
			Font.OutlineSettings.OutlineColor = FLinearColor(0.945f, 0.918f, 0.859f, 0.92f);
			Label->SetFont(Font);
		};
		UTextBlock* SlotLabel = Text(WidgetTree, 24, Ink, TGItemUI::SlotName(TGItemUI::Slots[Index]), true, ETextJustify::Center);
		PaperOutline(SlotLabel, 3);
		PlaceAuto(Canvas, SlotLabel, Center + FVector2D(0.f, 66.f), FVector2D(0.5f, 0.f));
		UTextBlock* Detail = Text(WidgetTree, 17, InkSoft, FText::GetEmpty(), false, ETextJustify::Center);
		PaperOutline(Detail, 3);
		PlaceAuto(Canvas, Detail, Center + FVector2D(0.f, 100.f), FVector2D(0.5f, 0.f));
		SlotDetails.Add(Detail);
	}

	// 오른쪽 부위 탭
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UButton* Tab = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Tab->SetStyle(ClearButtonStyle(Tab->GetStyle()));
		UBorder* TabFrame = Frame(WidgetTree, OutlineBrush(), FMargin(0.f));
		TabFrame->SetHorizontalAlignment(HAlign_Center);
		TabFrame->SetVerticalAlignment(VAlign_Center);
		UTextBlock* TabText = Text(WidgetTree, 21, Ink, TGItemUI::SlotName(TGItemUI::Slots[Index]), true, ETextJustify::Center);
		TabFrame->SetContent(TabText);
		ButtonContent(Tab, TabFrame);
		Place(Canvas, Tab, FVector2D(ColumnX + Index * (TabWidth + TabGap), TabY), FVector2D(TabWidth, TabHeight));
		TabButtons.Add(Tab);
		TabFrames.Add(TabFrame);
		TabTexts.Add(TabText);
	}
	TabButtons[0]->OnClicked.AddDynamic(this, &UTGEquipWidget::HandleTab0);
	TabButtons[1]->OnClicked.AddDynamic(this, &UTGEquipWidget::HandleTab1);
	TabButtons[2]->OnClicked.AddDynamic(this, &UTGEquipWidget::HandleTab2);

	// 고른 부위의 1 · 2 · 3차 카드
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UButton* Card = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Card->SetStyle(ClearButtonStyle(Card->GetStyle()));
		UBorder* CardFrame = Frame(WidgetTree, LineBrush(0.8f), FMargin(22.f, 14.f));
		ButtonContent(Card, CardFrame);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		CardFrame->SetContent(Row);

		UImage* Icon = nullptr;
		UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(RingIcon(WidgetTree, 88.f, Icon));
		IconSlot->SetVerticalAlignment(VAlign_Center);
		IconSlot->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));

		UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UHorizontalBoxSlot* LinesSlot = Row->AddChildToHorizontalBox(Lines);
		LinesSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LinesSlot->SetVerticalAlignment(VAlign_Center);
		UHorizontalBox* TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Lines->AddChildToVerticalBox(TitleRow);
		UTextBlock* Tier = Text(WidgetTree, 16, RedText, FText::GetEmpty());
		UHorizontalBoxSlot* TierSlot = TitleRow->AddChildToHorizontalBox(Tier);
		TierSlot->SetVerticalAlignment(VAlign_Center);
		TierSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		UTextBlock* Name = Text(WidgetTree, 21, Ink, FText::GetEmpty(), true);
		TitleRow->AddChildToHorizontalBox(Name)->SetVerticalAlignment(VAlign_Center);
		UTextBlock* Stat = Text(WidgetTree, 19, InkSoft, FText::GetEmpty());
		Lines->AddChildToVerticalBox(Stat)->SetPadding(FMargin(0.f, 2.f));
		UBorder* Tag = Frame(WidgetTree, PillBrush(false), FMargin(16.f, 2.f));
		UTextBlock* TagText = Text(WidgetTree, 16, Ink, FText::GetEmpty(), false, ETextJustify::Center);
		Tag->SetContent(TagText);
		Lines->AddChildToVerticalBox(Tag)->SetHorizontalAlignment(HAlign_Left);
		UTextBlock* Condition = Text(WidgetTree, 17, InkSoft, FText::GetEmpty());
		Lines->AddChildToVerticalBox(Condition);

		Place(Canvas, Card, FVector2D(ColumnX, CardY[Index]), FVector2D(ColumnWidth, CardHeight));
		CardButtons.Add(Card);
		CardFrames.Add(CardFrame);
		CardIcons.Add(Icon);
		CardTiers.Add(Tier);
		CardNames.Add(Name);
		CardStats.Add(Stat);
		CardTags.Add(Tag);
		CardTagTexts.Add(TagText);
		CardConditions.Add(Condition);
	}
	CardButtons[0]->OnClicked.AddDynamic(this, &UTGEquipWidget::HandleCard0);
	CardButtons[1]->OnClicked.AddDynamic(this, &UTGEquipWidget::HandleCard1);
	CardButtons[2]->OnClicked.AddDynamic(this, &UTGEquipWidget::HandleCard2);

	// 아래 세트 줄
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UBorder* SetFrame = Frame(WidgetTree, LineBrush(0.8f), FMargin(28.f, 18.f));
		UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		SetFrame->SetContent(Lines);

		UHorizontalBox* Top = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Lines->AddChildToVerticalBox(Top);
		UTextBlock* Tier = Text(WidgetTree, 18, RedText, FText::GetEmpty());
		UHorizontalBoxSlot* TierSlot = Top->AddChildToHorizontalBox(Tier);
		TierSlot->SetVerticalAlignment(VAlign_Center);
		TierSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		UTextBlock* Name = Text(WidgetTree, 27, Ink, FText::GetEmpty(), true);
		UHorizontalBoxSlot* NameSlot = Top->AddChildToHorizontalBox(Name);
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Center);
		UTextBlock* Status = Text(WidgetTree, 17, InkSoft, FText::GetEmpty(), false, ETextJustify::Right);
		Top->AddChildToHorizontalBox(Status)->SetVerticalAlignment(VAlign_Center);

		UHorizontalBox* Bottom = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Lines->AddChildToVerticalBox(Bottom)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		UTextBlock* Effect = Text(WidgetTree, 20, Ink, FText::GetEmpty());
		UHorizontalBoxSlot* EffectSlot = Bottom->AddChildToHorizontalBox(Effect);
		EffectSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		EffectSlot->SetVerticalAlignment(VAlign_Center);
		for (int32 Gem = 0; Gem < 3; ++Gem)
		{
			UImage* Diamond = Image(WidgetTree, DiamondPath, Ink, FVector2D(18.f, 18.f));
			UHorizontalBoxSlot* GemSlot = Bottom->AddChildToHorizontalBox(Diamond);
			GemSlot->SetVerticalAlignment(VAlign_Center);
			GemSlot->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));
			SetDiamonds.Add(Diamond);
		}

		Place(Canvas, SetFrame, FVector2D(SetX[Index], SetY), FVector2D(SetWidth, SetHeight));
		SetFrames.Add(SetFrame);
		SetTiers.Add(Tier);
		SetNames.Add(Name);
		SetStatuses.Add(Status);
		SetEffects.Add(Effect);
	}
}

#undef LOCTEXT_NAMESPACE
