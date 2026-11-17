#include "UI/TGHurtWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace TGHurt
{
	const TCHAR* MaterialPath = TEXT("/Game/Taegeuk/UI/Materials/M_UI_ScreenInk.M_UI_ScreenInk");

	// 맞은 먹이 들어오는 시간, 낮은 체력 맥박 주기 (초)
	constexpr float InSeconds = 0.06f;
	constexpr float PulseSeconds = 1.1f;

	float Smooth(float T)
	{
		const float C = FMath::Clamp(T, 0.f, 1.f);
		return C * C * (3.f - 2.f * C);
	}
}

void UTGHurtWidget::PlayHit(float Strength)
{
	// 남은 먹보다 세게 맞았을 때만 세기를 올림 (연타로 깜빡이지 않게)
	const float Remain = HitElapsed < HitSeconds ? HitStrength * (1.f - TGHurt::Smooth(HitElapsed / HitSeconds)) : 0.f;
	HitStrength = FMath::Max(FMath::Clamp(Strength, 0.f, 1.f), Remain);
	HitElapsed = 0.f;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UTGHurtWidget::SetHealthFraction(float Fraction)
{
	HealthFraction = FMath::Clamp(Fraction, 0.f, 1.f);
	if (HealthFraction < LowHealthFraction)
	{
		SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UTGHurtWidget::Clear()
{
	HitElapsed = 100.f;
	HealthFraction = 1.f;
	Apply(0.f, 0.f);
	SetVisibility(ESlateVisibility::Collapsed);
}

TSharedRef<SWidget> UTGHurtWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGHurtWidget::BuildTree()
{
	// 화면 전체를 덮는 그림 하나 (뷰포트에 넣으면 꽉 참)
	InkImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("HurtInk"));
	WidgetTree->RootWidget = InkImage;

	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TGHurt::MaterialPath))
	{
		InkMaterial = UMaterialInstanceDynamic::Create(Material, this);
		InkMaterial->SetVectorParameterValue(TEXT("InkColor"), InkColor);
		InkMaterial->SetScalarParameterValue(TEXT("BurstAmount"), 0.f);
		InkMaterial->SetScalarParameterValue(TEXT("RedAmount"), 0.f);
		InkImage->SetBrushFromMaterial(InkMaterial);
	}
	else
	{
		InkImage->SetColorAndOpacity(FLinearColor::Transparent);
	}
}

void UTGHurtWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 조작을 막지 않고, 쉬는 동안은 그리지 않음
	SetVisibility(ESlateVisibility::Collapsed);
	Apply(0.f, 0.f);
}

void UTGHurtWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	using namespace TGHurt;

	// 맞은 먹: 빠르게 들어왔다가 천천히 걷힘
	float HitEnvelope = 0.f;
	if (HitElapsed < InSeconds + HitSeconds)
	{
		HitElapsed += InDeltaTime;
		HitEnvelope = HitElapsed < InSeconds ? HitElapsed / InSeconds : 1.f - Smooth((HitElapsed - InSeconds) / HitSeconds);
	}
	const float HitEdgeNow = FMath::Lerp(HitEdge.X, HitEdge.Y, HitStrength) * HitEnvelope;
	const float HitOpacity = 0.85f * HitEnvelope;

	// 낮은 체력: 체력이 적을수록 진하게 숨 쉼
	float LowEdge = 0.f;
	float LowOpacity = 0.f;
	if (HealthFraction > 0.f && HealthFraction < LowHealthFraction)
	{
		PulseTime += InDeltaTime;
		const float Danger = 1.f - HealthFraction / FMath::Max(LowHealthFraction, 0.01f);
		const float Pulse = 0.5f + 0.5f * FMath::Sin(PulseTime * UE_TWO_PI / PulseSeconds);
		LowEdge = 0.2f + 0.1f * Danger + 0.05f * Pulse;
		LowOpacity = (0.3f + 0.3f * Danger) * (0.6f + 0.4f * Pulse);
	}
	else
	{
		PulseTime = 0.f;
	}

	const float Edge = FMath::Max(HitEdgeNow, LowEdge);
	const float Opacity = FMath::Max(HitOpacity, LowOpacity);
	Apply(Edge, Opacity);
	if (Opacity <= 0.f && GetVisibility() != ESlateVisibility::Collapsed)
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UTGHurtWidget::Apply(float Edge, float Opacity)
{
	if (!InkMaterial)
	{
		return;
	}
	InkMaterial->SetScalarParameterValue(TEXT("EdgeAmount"), Edge);
	InkMaterial->SetScalarParameterValue(TEXT("Opacity"), Opacity);
}
