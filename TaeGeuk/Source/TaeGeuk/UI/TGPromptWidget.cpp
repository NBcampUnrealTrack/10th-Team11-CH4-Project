#include "UI/TGPromptWidget.h"
#include "UI/TGUIStyle.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SceneComponent.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "TGPrompt"

void UTGPromptWidget::ShowPrompt(AActor* InTarget, const FText& Name, const FText& Action, float HeightOffset)
{
	if (!NameText || !InTarget)
	{
		return;
	}
	if (Target.Get() != InTarget || TargetComponent.IsValid())
	{
		ShowTime = 0.f;
	}
	Target = InTarget;
	TargetComponent.Reset();
	ApplyText(Name, Action, HeightOffset);
}

void UTGPromptWidget::ShowPromptAt(USceneComponent* InTarget, const FText& Name, const FText& Action, float HeightOffset)
{
	if (!NameText || !InTarget || !InTarget->GetOwner())
	{
		return;
	}
	if (TargetComponent.Get() != InTarget)
	{
		ShowTime = 0.f;
	}
	Target = InTarget->GetOwner();
	TargetComponent = InTarget;
	ApplyText(Name, Action, HeightOffset);
}

void UTGPromptWidget::ApplyText(const FText& Name, const FText& Action, float HeightOffset)
{
	Height = HeightOffset;
	NameText->SetText(Name);
	NameText->SetVisibility(Name.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	ActionText->SetText(Action);
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UTGPromptWidget::HidePrompt()
{
	Target.Reset();
	TargetComponent.Reset();
	SetVisibility(ESlateVisibility::Collapsed);
}

AActor* UTGPromptWidget::GetTarget() const
{
	return Target.Get();
}

bool UTGPromptWidget::IsShowingFor(const UObject* InTarget) const
{
	if (!InTarget)
	{
		return false;
	}
	return TargetComponent.IsValid() ? TargetComponent.Get() == InTarget : Target.Get() == InTarget;
}

TSharedRef<SWidget> UTGPromptWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGPromptWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (!Target.IsValid())
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UTGPromptWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const AActor* Actor = Target.Get();
	if (!Actor || !PromptRoot)
	{
		if (!Actor && Target.IsStale())
		{
			HidePrompt();
		}
		return;
	}

	// 대상 머리 위 (카메라 뒤면 숨김). 부품이면 그 부품의 경계 상자 윗면
	FVector Head;
	if (TargetComponent.IsValid())
	{
		const FBoxSphereBounds& Bounds = TargetComponent->Bounds;
		Head = Bounds.Origin + FVector(0.f, 0.f, Bounds.BoxExtent.Z + Height);
	}
	else if (TargetComponent.IsStale())
	{
		HidePrompt();
		return;
	}
	else
	{
		float Radius = 0.f;
		float HalfHeight = 0.f;
		Actor->GetSimpleCollisionCylinder(Radius, HalfHeight);
		Head = Actor->GetActorLocation() + FVector(0.f, 0.f, HalfHeight + Height);
	}
	FVector2D ScreenPosition;
	APlayerController* Controller = GetOwningPlayer();
	if (!Controller || !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Controller, Head, ScreenPosition, false))
	{
		PromptRoot->SetRenderOpacity(0.f);
		return;
	}

	// 0.2초 동안 아래에서 떠오르며 나타남
	ShowTime += InDeltaTime;
	const float T = FMath::Clamp(ShowTime / 0.2f, 0.f, 1.f);
	PromptRoot->SetRenderOpacity(T);
	PromptRoot->SetRenderTranslation(ScreenPosition + FVector2D(0.f, 8.f * (1.f - T)));
}

void UTGPromptWidget::BuildTree()
{
	using namespace TGUI;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// 이름 위, 먹 바탕에 'F 대화' 아래
	UVerticalBox* Prompt = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Prompt"));
	PromptRoot = Prompt;
	PlaceAuto(Root, Prompt, FVector2D::ZeroVector, FVector2D(0.5f, 1.f));

	NameText = Text(WidgetTree, 17, Paper, FText::GetEmpty(), true, ETextJustify::Center);
	FSlateFontInfo NameFont = NameText->GetFont();
	NameFont.OutlineSettings.OutlineSize = 2;
	NameFont.OutlineSettings.OutlineColor = FLinearColor(0.02f, 0.02f, 0.02f, 0.85f);
	NameText->SetFont(NameFont);
	UVerticalBoxSlot* NameSlot = Prompt->AddChildToVerticalBox(NameText);
	NameSlot->SetHorizontalAlignment(HAlign_Center);
	NameSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

	UBorder* Tag = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Tag"));
	Tag->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.82f));
	Tag->SetPadding(FMargin(12.f, 5.f, 16.f, 5.f));
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Tag->SetContent(Row);
	UBorder* Keycap = Frame(WidgetTree, KeycapBrush(false), FMargin(8.f, 0.f));
	Keycap->SetContent(Text(WidgetTree, 14, Ink, LOCTEXT("KeyF", "F"), true, ETextJustify::Center));
	Row->AddChildToHorizontalBox(Keycap)->SetVerticalAlignment(VAlign_Center);
	ActionText = Text(WidgetTree, 19, Paper, FText::GetEmpty());
	UHorizontalBoxSlot* ActionSlot = Row->AddChildToHorizontalBox(ActionText);
	ActionSlot->SetVerticalAlignment(VAlign_Center);
	ActionSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	Prompt->AddChildToVerticalBox(Tag)->SetHorizontalAlignment(HAlign_Center);
}

#undef LOCTEXT_NAMESPACE
