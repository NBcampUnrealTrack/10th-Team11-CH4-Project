#include "UI/TGCreditsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "UI/TGSoundSubsystem.h"
#include "UI/TGUIStyle.h"

#define LOCTEXT_NAMESPACE "TGCredits"

namespace TGCredits
{
	enum class EKind : uint8
	{
		// 게임 제목
		Title,
		// 제목 아래 작은 글
		Subtitle,
		// 묶음 이름 (제작 · 사용한 애셋 …)
		Heading,
		// 위에 역할(작게), 아래에 이름(크게)
		Person,
		// 보통 줄
		Line,
		// 작은 줄 (엔진 표기 같은 긴 영문)
		Small,
		// 빈칸 (Size = 높이)
		Gap,
		// 마지막 인사 (가운데 오면 멈춤)
		End
	};

	struct FEntry
	{
		EKind Kind;
		const TCHAR* Text;
		const TCHAR* Sub = nullptr;
		float Size = 0.f;
		// 이름 옆에 작게 붙는 직책 (팀장 · 부팀장 …)
		const TCHAR* Tag = nullptr;
	};

	// 크레딧 내용 (일반 게임 크레딧 순서): 제목 · 팀 → 파트별 제작진(팀 역할표의 파트 · 맡은 일) →쓴 애셋 · 글꼴 · 소리 → 엔진 → 특별 감사 → 마지막 인사
	const FEntry Entries[] = {
		{ EKind::Title, TEXT("태극 : 수묵화") },
		{ EKind::Subtitle, TEXT("내일배움캠프 Unreal 10기 · 11조") },
		{ EKind::Gap, nullptr, nullptr, 150.f },
		{ EKind::Heading, TEXT("캐릭터 · 스킬") },
		{ EKind::Person, TEXT("박준우"), TEXT("이동 · 카메라 · 회피 · 패링 · 스킬 · 각성기"), 0.f, TEXT("팀장") },
		{ EKind::Person, TEXT("정이수"), TEXT("캐릭터 이펙트 · 성장 · 장비 세트 · 몽타주 제작") },
		{ EKind::Gap, nullptr, nullptr, 70.f },
		{ EKind::Heading, TEXT("몬스터") },
		{ EKind::Person, TEXT("김상현"), TEXT("보스 통합 AI · 피격 & 넉백 판정 · 보스 패턴"), 0.f, TEXT("부팀장") },
		{ EKind::Person, TEXT("천우진"), TEXT("보스 및 중간 보스 패턴 & 스킬 구현 · 일반 몬스터 4종 구현 · 필드 사이즈 조정") },
		{ EKind::Gap, nullptr, nullptr, 70.f },
		{ EKind::Heading, TEXT("레벨 · 퀘스트 · NPC") },
		{ EKind::Person, TEXT("이원창"), TEXT("마을 · 몬스터 필드 · NPC & 퀘스트 · 튜토리얼") },
		{ EKind::Gap, nullptr, nullptr, 70.f },
		{ EKind::Heading, TEXT("UI · 사운드 · 아이템") },
		{ EKind::Person, TEXT("남윤민"), TEXT("HUD · 화면 연출 · 효과음 · 배경음 · 컷신 · 아이템"), 0.f, TEXT("기획자") },
		{ EKind::Gap, nullptr, nullptr, 150.f },
		{ EKind::Heading, TEXT("사용한 애셋") },
		{ EKind::Line, TEXT("캐릭터  —  Free Stylized Assassin · Guard") },
		{ EKind::Line, TEXT("배경  —  Docks VOL2 · Village · Quixel Megascans") },
		{ EKind::Line, TEXT("이펙트  —  Easy Impact Frames · Easy Shockwaves VFX · Easy Zoom Blur · Free Spells · Realistic Starter VFX Pack Vol2") },
		{ EKind::Line, TEXT("소품  —  Kunai (Fab)") },
		{ EKind::Gap, nullptr, nullptr, 90.f },
		{ EKind::Heading, TEXT("글꼴") },
		{ EKind::Line, TEXT("송명 · 고운바탕 · Noto Serif KR  —  SIL Open Font License") },
		{ EKind::Gap, nullptr, nullptr, 90.f },
		{ EKind::Heading, TEXT("소리") },
		{ EKind::Line, TEXT("VCSL · VSCO 2 Community Edition · Kenney  —  CC0") },
		{ EKind::Line, TEXT("직접 합성한 소리") },
		{ EKind::Gap, nullptr, nullptr, 90.f },
		{ EKind::Heading, TEXT("엔진") },
		{ EKind::Line, TEXT("Unreal® Engine 5.8") },
		{ EKind::Small, TEXT("태극 : 수묵화 uses the Unreal® Engine.") },
		{ EKind::Small, TEXT("Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere.") },
		{ EKind::Small, TEXT("Unreal® Engine, Copyright 1998 – 2026, Epic Games, Inc. All rights reserved.") },
		{ EKind::Gap, nullptr, nullptr, 90.f },
		{ EKind::Heading, TEXT("특별 감사") },
		{ EKind::Line, TEXT("내일배움캠프 Unreal 10기 튜터님 · 매니저님") },
		{ EKind::Line, TEXT("함께 달려온 10기 동료들") },
		{ EKind::Gap, nullptr, nullptr, 280.f },
		{ EKind::End, TEXT("플레이해 주셔서 감사합니다") },
	};

	// 메인 메뉴 아래 작은 글 (버전 · 저작권)
	const TCHAR* Version = TEXT("v1.0.0");
	const TCHAR* Copyright = TEXT("© 2026 Team 11 · 내일배움캠프 Unreal 10기");

	const FLinearColor Background(0.008f, 0.007f, 0.006f, 1.f);
	const FLinearColor HeadingColor(0.80f, 0.36f, 0.28f, 1.f);

	// 처음 밝아지는 시간, 닫을 때 어두워지는 시간
	constexpr float FadeInSeconds = 0.8f;
	constexpr float FadeOutSeconds = 0.6f;
	// 줄 사이 · 묶음 아래 간격
	constexpr float PersonGap = 34.f;
	constexpr float LineGap = 14.f;
	constexpr float HeadingGap = 40.f;
	constexpr float WrapWidth = 1300.f;
}

FText UTGCreditsWidget::GetVersionText()
{
	return FText::FromString(TGCredits::Version);
}

FText UTGCreditsWidget::GetCopyrightText()
{
	return FText::FromString(TGCredits::Copyright);
}

void UTGCreditsWidget::Close()
{
	if (CloseTime >= 0.f)
	{
		return;
	}
	CloseTime = Elapsed;
	if (const UWorld* World = GetWorld())
	{
		if (UTGSoundSubsystem* Sound = World->GetSubsystem<UTGSoundSubsystem>())
		{
			Sound->PlayCue(ETGSoundCue::WindowClose);
		}
	}
}

TSharedRef<SWidget> UTGCreditsWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGCreditsWidget::BuildTree()
{
	using namespace TGCredits;
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	auto Fill = [Root](UWidget* Widget)
	{
		UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Widget);
		Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		Slot->SetOffsets(FMargin(0.f));
	};

	// 먹 바탕
	UBorder* Back = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Back"));
	Back->SetBrushColor(Background);
	Fill(Back);

	// 가운데 위에서 아래로 쌓인 글 (틱에서 위로 밀어 올림)
	Roll = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Roll"));
	if (UCanvasPanelSlot* RollSlot = Root->AddChildToCanvas(Roll))
	{
		RollSlot->SetAnchors(FAnchors(0.5f, 0.f));
		RollSlot->SetAlignment(FVector2D(0.5f, 0.f));
		RollSlot->SetAutoSize(true);
	}

	auto Add = [this](UWidget* Widget, float Bottom)
	{
		UVerticalBoxSlot* Slot = Roll->AddChildToVerticalBox(Widget);
		Slot->SetHorizontalAlignment(HAlign_Center);
		Slot->SetPadding(FMargin(0.f, 0.f, 0.f, Bottom));
		LastEntry = Widget;
	};
	auto Spaced = [](UTextBlock* Block, int32 Spacing)
	{
		FSlateFontInfo Font = Block->GetFont();
		Font.LetterSpacing = Spacing;
		Block->SetFont(Font);
		return Block;
	};

	for (const FEntry& Entry : Entries)
	{
		const FText Text = Entry.Text ? FText::FromString(Entry.Text) : FText::GetEmpty();
		switch (Entry.Kind)
		{
		case EKind::Title:
			Add(Spaced(TGUI::Text(WidgetTree, 76, TGUI::Paper, Text, true, ETextJustify::Center), 120), 18.f);
			break;
		case EKind::Subtitle:
			Add(TGUI::Text(WidgetTree, 24, TGUI::PaperDim, Text, false, ETextJustify::Center), 0.f);
			break;
		case EKind::Heading:
			Add(Spaced(TGUI::Text(WidgetTree, 30, HeadingColor, Text, true, ETextJustify::Center), 300), HeadingGap);
			break;
		case EKind::Person:
		{
			Add(TGUI::Text(WidgetTree, 19, TGUI::PaperDim, FText::FromString(Entry.Sub), false, ETextJustify::Center), 6.f);
			UTextBlock* Name = Spaced(TGUI::Text(WidgetTree, 36, TGUI::Paper, Text, true, ETextJustify::Center), 160);
			if (!Entry.Tag)
			{
				Add(Name, PersonGap);
				break;
			}
			// 직책은 이름 오른쪽 아래에 작게
			UHorizontalBox* NameRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			NameRow->AddChildToHorizontalBox(Name);
			if (UHorizontalBoxSlot* TagSlot = NameRow->AddChildToHorizontalBox(TGUI::Text(WidgetTree, 19, TGUI::PaperDim, FText::FromString(Entry.Tag), false, ETextJustify::Left)))
			{
				TagSlot->SetVerticalAlignment(VAlign_Bottom);
				TagSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 7.f));
			}
			Add(NameRow, PersonGap);
			break;
		}
		case EKind::Line:
		{
			UTextBlock* Block = TGUI::Text(WidgetTree, 22, TGUI::PaperDim, Text, false, ETextJustify::Center);
			Block->SetWrapTextAt(WrapWidth);
			Add(Block, LineGap);
			break;
		}
		case EKind::Small:
		{
			UTextBlock* Block = TGUI::Text(WidgetTree, 16, TGUI::PaperDim, Text, false, ETextJustify::Center);
			Block->SetRenderOpacity(0.7f);
			Block->SetWrapTextAt(WrapWidth);
			Add(Block, 6.f);
			break;
		}
		case EKind::Gap:
		{
			USpacer* Spacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
			Spacer->SetSize(FVector2D(1.f, Entry.Size));
			Add(Spacer, 0.f);
			break;
		}
		case EKind::End:
			Add(Spaced(TGUI::Text(WidgetTree, 46, TGUI::Paper, Text, true, ETextJustify::Center), 140), 0.f);
			break;
		}
	}

	// 오른쪽 아래 키 안내
	Hint = TGUI::Text(WidgetTree, 17, TGUI::PaperDim, LOCTEXT("Hint", "Space  빠르게      ESC  닫기"), false, ETextJustify::Right);
	Hint->SetRenderOpacity(0.6f);
	if (UCanvasPanelSlot* HintSlot = Root->AddChildToCanvas(Hint))
	{
		HintSlot->SetAnchors(FAnchors(1.f, 1.f));
		HintSlot->SetAlignment(FVector2D(1.f, 1.f));
		HintSlot->SetPosition(FVector2D(-56.f, -40.f));
		HintSlot->SetAutoSize(true);
	}

	// 처음과 닫을 때 어둠
	Fade = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Fade"));
	Fade->SetBrushColor(FLinearColor::Black);
	Fade->SetVisibility(ESlateVisibility::HitTestInvisible);
	Fill(Fade);
}

void UTGCreditsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	Elapsed = 0.f;
	Offset = 0.f;
	EndTime = -1.f;
	CloseTime = -1.f;
	bFastKey = false;
	bFastMouse = false;
	// 첫 프레임에 글이 보이지 않게 틱 전에 화면 아래로 내려 둠
	if (Roll)
	{
		Roll->SetRenderTranslation(FVector2D(0.f, 4000.f));
	}
}

void UTGCreditsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	using namespace TGCredits;
	Elapsed += InDeltaTime;

	const float ViewHeight = MyGeometry.GetLocalSize().Y;
	if (Roll && LastEntry && EndTime < 0.f)
	{
		Offset += ScrollSpeed * ((bFastKey || bFastMouse) ? FastMultiplier : 1.f) * InDeltaTime;
		// 마지막 인사의 가운데가 화면 가운데에 오면 멈춤
		const float RollHeight = Roll->GetDesiredSize().Y;
		const float EndHeight = LastEntry->GetDesiredSize().Y;
		const float StopOffset = ViewHeight * 0.5f + RollHeight - EndHeight * 0.5f;
		if (RollHeight > 0.f && Offset >= StopOffset)
		{
			Offset = StopOffset;
			EndTime = Elapsed;
		}
	}
	if (Roll)
	{
		Roll->SetRenderTranslation(FVector2D(0.f, ViewHeight - Offset));
	}
	if (EndTime >= 0.f && CloseTime < 0.f && Elapsed - EndTime >= EndHoldSeconds)
	{
		Close();
	}

	float FadeAlpha = 1.f - FMath::Clamp(Elapsed / FadeInSeconds, 0.f, 1.f);
	if (CloseTime >= 0.f)
	{
		const float Out = FMath::Clamp((Elapsed - CloseTime) / FadeOutSeconds, 0.f, 1.f);
		FadeAlpha = FMath::Max(FadeAlpha, Out);
		if (Out >= 1.f)
		{
			RemoveFromParent();
			OnClosed.ExecuteIfBound();
			return;
		}
	}
	if (Fade)
	{
		Fade->SetRenderOpacity(FadeAlpha);
	}
}

FReply UTGCreditsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape)
	{
		Close();
		return FReply::Handled();
	}
	if (Key == EKeys::SpaceBar || Key == EKeys::Enter)
	{
		bFastKey = true;
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UTGCreditsWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::SpaceBar || Key == EKeys::Enter)
	{
		bFastKey = false;
		return FReply::Handled();
	}
	return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
}

FReply UTGCreditsWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	bFastMouse = true;
	return FReply::Handled();
}

FReply UTGCreditsWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	bFastMouse = false;
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
