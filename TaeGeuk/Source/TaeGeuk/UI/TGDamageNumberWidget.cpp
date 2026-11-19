#include "UI/TGDamageNumberWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"

namespace TGDamageNumber
{
	const TCHAR* FontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_SongMyung.F_SongMyung");

	// 흰 숫자에 먹 테두리
	const FLinearColor White(0.97f, 0.96f, 0.93f, 1.f);
	const FLinearColor Outline(0.02f, 0.02f, 0.02f, 0.85f);

	// 빠르게 떠올라 천천히 멈춤
	float EaseOut(float T)
	{
		const float U = 1.f - FMath::Clamp(T, 0.f, 1.f);
		return 1.f - U * U;
	}
}

void UTGDamageNumberWidget::AddNumber(FVector WorldLocation, float Damage, bool bBig)
{
	if (Texts.Num() == 0 || Numbers.Num() != Texts.Num())
	{
		return;
	}

	// 빈 칸이 없으면 가장 오래된 숫자를 다시 씀
	int32 Index = Numbers.IndexOfByPredicate([](const FNumber& Number)
	{
		return Number.Age < 0.f;
	});
	if (Index == INDEX_NONE)
	{
		Index = NextIndex;
		NextIndex = (NextIndex + 1) % Numbers.Num();
	}

	FNumber& Number = Numbers[Index];
	Number.WorldLocation = WorldLocation;
	Number.Age = 0.f;
	Number.bBig = bBig;
	// 같은 적이 연달아 맞으면 숫자가 겹치지 않게 옆으로 조금씩 흩뜨림
	Number.JitterX = FMath::FRandRange(-22.f, 22.f);

	UTextBlock* Text = Texts[Index];
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = bBig ? BigFontSize : FontSize;
	Font.OutlineSettings.OutlineSize = bBig ? 4 : 3;
	Text->SetFont(Font);
	Text->SetText(FText::AsNumber(FMath::Max(1, FMath::RoundToInt(Damage))));
	Text->SetRenderOpacity(0.f);
	Text->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UTGDamageNumberWidget::ClearNumbers()
{
	for (int32 Index = 0; Index < Numbers.Num(); ++Index)
	{
		Numbers[Index].Age = -1.f;
		if (Texts.IsValidIndex(Index))
		{
			Texts[Index]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

int32 UTGDamageNumberWidget::GetActiveCount() const
{
	int32 Count = 0;
	for (const FNumber& Number : Numbers)
	{
		Count += Number.Age >= 0.f ? 1 : 0;
	}
	return Count;
}

TSharedRef<SWidget> UTGDamageNumberWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGDamageNumberWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 숫자는 조작을 막지 않음
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UTGDamageNumberWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	APlayerController* Controller = GetOwningPlayer();
	for (int32 Index = 0; Index < Numbers.Num(); ++Index)
	{
		FNumber& Number = Numbers[Index];
		if (Number.Age < 0.f)
		{
			continue;
		}
		UTextBlock* Text = Texts[Index];
		Number.Age += InDeltaTime;
		if (Number.Age >= LifeSeconds)
		{
			Number.Age = -1.f;
			Text->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}

		// 맞은 자리를 화면 좌표로 옮김 (카메라 뒤면 숨김)
		FVector2D ScreenPosition;
		if (!Controller || !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Controller, Number.WorldLocation, ScreenPosition, false))
		{
			Text->SetRenderOpacity(0.f);
			continue;
		}

		const float T = Number.Age / LifeSeconds;
		const float Rise = RisePixels * TGDamageNumber::EaseOut(T);
		Text->SetRenderTranslation(ScreenPosition + FVector2D(Number.JitterX, -Rise));

		// 처음 0.12초는 크게 찍혔다가 제 크기로, 뒤쪽 40%에서 흐려짐
		const float Pop = FMath::Lerp(Number.bBig ? 1.6f : 1.35f, 1.f, FMath::Clamp(Number.Age / 0.12f, 0.f, 1.f));
		Text->SetRenderScale(FVector2D(Pop, Pop));
		Text->SetRenderOpacity(FMath::Clamp((1.f - T) / 0.4f, 0.f, 1.f));
	}
}

void UTGDamageNumberWidget::BuildTree()
{
	Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas"));
	WidgetTree->RootWidget = Canvas;

	FSlateFontInfo Font(LoadObject<UFont>(nullptr, TGDamageNumber::FontPath), FontSize);
	Font.OutlineSettings.OutlineSize = 3;
	Font.OutlineSettings.OutlineColor = TGDamageNumber::Outline;

	const int32 Count = FMath::Max(1, MaxNumbers);
	Numbers.SetNum(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// 자리는 렌더 이동으로만 옮김
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(TGDamageNumber::White));
		Text->SetJustification(ETextJustify::Center);
		Text->SetRenderTransformPivot(FVector2D(0.5f, 1.f));
		Text->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* TextSlot = Canvas->AddChildToCanvas(Text))
		{
			TextSlot->SetAutoSize(true);
			TextSlot->SetAlignment(FVector2D(0.5f, 1.f));
			TextSlot->SetPosition(FVector2D::ZeroVector);
		}
		Texts.Add(Text);
	}
}
