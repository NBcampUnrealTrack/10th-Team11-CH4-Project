#include "UI/TGWaypointWidget.h"
#include "UI/TGUIStyle.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// HUD 퀘스트 표시와 같은 머티리얼 (마름모 텍스처 + 평소 핏빛 · 각성 흰색)
	const TCHAR* const QuestMarkPath = TEXT("/Game/Taegeuk/UI/Materials/Instances/MI_UI_QuestMark.MI_UI_QuestMark");
}

void UTGWaypointWidget::SetTarget(AActor* Target, float InHideWithinMeters)
{
	TargetActor = Target;
	HideWithinMeters = InHideWithinMeters;
}

AActor* UTGWaypointWidget::GetTarget() const
{
	return TargetActor.Get();
}

void UTGWaypointWidget::SetSuppressed(bool bInSuppressed)
{
	bSuppressed = bInSuppressed;
	if (bSuppressed)
	{
		Collapse();
	}
}

void UTGWaypointWidget::Collapse()
{
	ShownMeters = -1;
	if (GetVisibility() != ESlateVisibility::Collapsed)
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
}

TSharedRef<SWidget> UTGWaypointWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGWaypointWidget::BuildTree()
{
	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Waypoint"));
	WidgetTree->RootWidget = Root;

	// 종이빛 테두리 위에 퀘스트 알림판과 같은 핏빛 마름모 (각성 때는 흑백 톤으로 같이 바뀜)
	MarkerBox = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("WaypointMarkerBox"));
	MarkerBack = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("WaypointMarkerBack"));
	// 마름모 그림은 먹색이라 색을 곱하면 어두워짐 → 같은 퀘스트 표시 머티리얼의 색만 바꿈 (평소 종이빛, 각성 땐 흰 마름모 둘레를 먹색으로)
	FSlateBrush BackBrush;
	UMaterialInterface* MarkMaterial = LoadObject<UMaterialInterface>(nullptr, QuestMarkPath);
	if (UMaterialInstanceDynamic* BackMaterial = MarkMaterial ? UMaterialInstanceDynamic::Create(MarkMaterial, this) : nullptr)
	{
		BackMaterial->SetVectorParameterValue(TEXT("FlatNormal"), TGUI::Paper);
		BackMaterial->SetVectorParameterValue(TEXT("FlatAwake"), TGUI::Ink);
		BackBrush.SetResourceObject(BackMaterial);
	}
	BackBrush.ImageSize = FVector2D(44.f, 44.f);
	MarkerBack->SetBrush(BackBrush);
	MarkerBack->SetRenderOpacity(0.9f);
	UOverlaySlot* BackSlot = MarkerBox->AddChildToOverlay(MarkerBack);
	BackSlot->SetHorizontalAlignment(HAlign_Center);
	BackSlot->SetVerticalAlignment(VAlign_Center);

	Marker = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("WaypointMarker"));
	FSlateBrush Brush;
	UObject* MarkResource = LoadObject<UMaterialInterface>(nullptr, QuestMarkPath);
	Brush.SetResourceObject(MarkResource ? MarkResource : static_cast<UObject*>(LoadObject<UTexture2D>(nullptr, TGUI::DiamondFillPath)));
	Brush.ImageSize = FVector2D(34.f, 34.f);
	Marker->SetBrush(Brush);
	UOverlaySlot* MarkSlot = MarkerBox->AddChildToOverlay(Marker);
	MarkSlot->SetHorizontalAlignment(HAlign_Center);
	MarkSlot->SetVerticalAlignment(VAlign_Center);
	MarkerBox->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	Root->AddChildToVerticalBox(MarkerBox)->SetHorizontalAlignment(HAlign_Center);

	// 거리 (먹 그림자를 둔 종이색)
	DistanceText = TGUI::Text(WidgetTree, 20, TGUI::Paper, FText::GetEmpty(), false, ETextJustify::Center);
	DistanceText->SetShadowOffset(FVector2D(1.f, 1.5f));
	DistanceText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
	UVerticalBoxSlot* TextSlot = Root->AddChildToVerticalBox(DistanceText);
	TextSlot->SetHorizontalAlignment(HAlign_Center);
	TextSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));

	SetVisibility(ESlateVisibility::Collapsed);
}

void UTGWaypointWidget::UpdatePlacement()
{
	APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const AActor* Target = TargetActor.Get();
	if (bSuppressed || !PC || !Pawn || !Target || !DistanceText)
	{
		Collapse();
		return;
	}

	const FVector World = Target->GetActorLocation() + FVector(0.f, 0.f, HeightOffset);
	const float Meters = FVector::Dist(Pawn->GetActorLocation(), Target->GetActorLocation()) / 100.f;
	if (Meters < HideWithinMeters)
	{
		Collapse();
		return;
	}

	int32 ViewWidth = 0;
	int32 ViewHeight = 0;
	PC->GetViewportSize(ViewWidth, ViewHeight);
	if (ViewWidth <= 0 || ViewHeight <= 0)
	{
		return;
	}
	const float Scale = UWidgetLayoutLibrary::GetViewportScale(this);
	const float Margin = EdgeMargin * Scale;
	const FVector2D Center(ViewWidth * 0.5f, ViewHeight * 0.5f);
	const FVector2D Half(FMath::Max(1.f, Center.X - Margin), FMath::Max(1.f, Center.Y - Margin));

	FVector CameraLocation;
	FRotator CameraRotation;
	PC->GetPlayerViewPoint(CameraLocation, CameraRotation);
	const FVector Local = CameraRotation.UnrotateVector(World - CameraLocation);

	FVector2D Position = Center;
	const bool bInFront = Local.X > 10.f && PC->ProjectWorldLocationToScreen(World, Position, true);
	const bool bInside = bInFront && FMath::Abs(Position.X - Center.X) <= Half.X && FMath::Abs(Position.Y - Center.Y) <= Half.Y;
	if (!bInside)
	{
		// 화면 밖이나 뒤: 가운데에서 목표 쪽으로 화면 가장자리에 붙임
		FVector2D Direction = bInFront ? Position - Center : FVector2D(Local.Y, -Local.Z);
		// 바로 뒤처럼 방향이 안 나오면 아래쪽
		Direction = Direction.IsNearlyZero(1.f) ? FVector2D(0.f, 1.f) : Direction.GetSafeNormal();
		const float ToEdge = FMath::Min(Half.X / FMath::Max(KINDA_SMALL_NUMBER, FMath::Abs(Direction.X)), Half.Y / FMath::Max(KINDA_SMALL_NUMBER, FMath::Abs(Direction.Y)));
		Position = Center + Direction * ToEdge;
	}

	if (!bAligned)
	{
		// 마름모 가운데가 목표 자리에 오게 맞춤 (마름모 44 + 거리 글자 = 약 72px 중 22px)
		SetAlignmentInViewport(FVector2D(0.5f, 0.3f));
		bAligned = true;
	}
	SetPositionInViewport(Position, true);
	ShownMeters = FMath::RoundToInt(Meters);
	DistanceText->SetText(FText::Format(NSLOCTEXT("TGWaypoint", "Meters", "{0}m"), FText::AsNumber(ShownMeters)));
	// 1.4초마다 천천히 숨 쉬듯 커졌다 작아짐 (멈춘 화면에서도 눈에 걸리게)
	if (MarkerBox)
	{
		const float Pulse = 0.5f + 0.5f * FMath::Sin(PC->GetWorld()->GetRealTimeSeconds() * 2.f * PI / 1.4f);
		MarkerBox->SetRenderScale(FVector2D(1.f + 0.1f * Pulse));
	}
	SetRenderOpacity(bInside ? 1.f : 0.8f);
	if (GetVisibility() != ESlateVisibility::HitTestInvisible)
	{
		SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}
