#include "UI/TGScreenInkWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace TGScreenInk
{
	const TCHAR* MaterialPath = TEXT("/Game/Taegeuk/UI/Materials/M_UI_ScreenInk.M_UI_ScreenInk");

	// 충격파가 사방에서 들어오는 시간, 물러나는 시간
	constexpr float HitSeconds = 0.12f;
	constexpr float RecedeSeconds = 1.3f;

	// 숨 쉬는 주기 (초)와 폭, 기를 모을 때 떨림
	constexpr float BreathSeconds = 1.8f;
	constexpr float BreathAmount = 0.03f;
	constexpr float TremorSeconds = 0.5f;
	constexpr float TremorAmount = 0.04f;

	float EaseOut(float T)
	{
		const float U = 1.f - FMath::Clamp(T, 0.f, 1.f);
		return 1.f - U * U * U;
	}

	float Smooth(float T)
	{
		const float C = FMath::Clamp(T, 0.f, 1.f);
		return C * C * (3.f - 2.f * C);
	}
}

void UTGScreenInkWidget::Play(float Into, float ChargeTime, float BurstTime)
{
	ChargeAt = FMath::Max(ChargeTime, 0.1f);
	BurstAt = FMath::Max(BurstTime, ChargeAt + 0.1f);
	StartTime = GetNow() - FMath::Max(Into, 0.f);
	ReleaseStart = -1.f;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UTGScreenInkWidget::Release()
{
	if (StartTime < 0.f || ReleaseStart >= 0.f)
	{
		return;
	}
	ReleaseStart = GetNow();
}

bool UTGScreenInkWidget::IsPlaying() const
{
	return StartTime >= 0.f && ReleaseStart < 0.f;
}

float UTGScreenInkWidget::GetStageTime() const
{
	return StartTime >= 0.f ? GetNow() - StartTime : -1.f;
}

TSharedRef<SWidget> UTGScreenInkWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGScreenInkWidget::BuildTree()
{
	// 화면 전체를 덮는 그림 하나 (뷰포트에 넣으면 꽉 참)
	InkImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ScreenInk"));
	WidgetTree->RootWidget = InkImage;

	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TGScreenInk::MaterialPath))
	{
		InkMaterial = UMaterialInstanceDynamic::Create(Material, this);
		InkImage->SetBrushFromMaterial(InkMaterial);
	}
	else
	{
		InkImage->SetColorAndOpacity(FLinearColor::Transparent);
	}
}

void UTGScreenInkWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 조작을 막지 않고, 쉬는 동안은 그리지 않음
	SetVisibility(StartTime >= 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Apply(0.f, 0.f, 0.f, 0.f);
}

void UTGScreenInkWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (StartTime < 0.f)
	{
		return;
	}

	using namespace TGScreenInk;
	const float Now = GetNow();
	const float S = Now - StartTime;
	float Edge = 0.f;
	float Burst = 0.f;
	float Red = 0.f;

	if (S < ChargeAt)
	{
		// 강기 몸짓: 가장자리 먹이 천천히 차오르며 숨 쉼
		Edge = WindupEdge * Smooth(S / ChargeAt);
		Edge += BreathAmount * FMath::Sin(S * UE_TWO_PI / BreathSeconds) * FMath::Min(S / 2.f, 1.f);
	}
	else if (S < BurstAt)
	{
		// 기를 모음: 붓 먹이 짙어지며 떨림 (방사 맵이 좌우 비대칭이라 가시 먹은 충격파 때만)
		const float A = (S - ChargeAt) / (BurstAt - ChargeAt);
		Edge = FMath::Lerp(WindupEdge, ChargeEdge, A * A);
		Edge += TremorAmount * FMath::Sin(S * UE_TWO_PI / TremorSeconds) * A;
	}
	else
	{
		// 충격파: 가시 먹이 순식간에 안쪽으로 들어왔다 물러남, 앞머리는 붉은 선
		const float D = S - BurstAt;
		if (D < HitSeconds)
		{
			Edge = ChargeEdge;
			Burst = BurstDepth * EaseOut(D / HitSeconds);
			Red = 1.f;
		}
		else
		{
			const float K = FMath::Clamp((D - HitSeconds) / RecedeSeconds, 0.f, 1.f);
			Edge = FMath::Lerp(ChargeEdge, WindupEdge, EaseOut(K));
			Burst = BurstDepth * (1.f - EaseOut(K));
			Red = 1.f - K;
		}
	}

	float Opacity = InkOpacity;
	if (ReleaseStart >= 0.f)
	{
		const float R = (Now - ReleaseStart) / FMath::Max(ReleaseSeconds, 0.01f);
		if (R >= 1.f)
		{
			StartTime = -1.f;
			ReleaseStart = -1.f;
			Apply(0.f, 0.f, 0.f, 0.f);
			SetVisibility(ESlateVisibility::Collapsed);
			return;
		}
		Opacity *= 1.f - Smooth(R);
	}

	Apply(FMath::Clamp(Edge, 0.f, 1.f), FMath::Clamp(Burst, 0.f, 1.f), FMath::Clamp(Red, 0.f, 1.f), Opacity);
}

void UTGScreenInkWidget::Apply(float Edge, float Burst, float Red, float Opacity)
{
	if (!InkMaterial)
	{
		return;
	}
	InkMaterial->SetScalarParameterValue(TEXT("EdgeAmount"), Edge);
	InkMaterial->SetScalarParameterValue(TEXT("BurstAmount"), Burst);
	InkMaterial->SetScalarParameterValue(TEXT("RedAmount"), Red);
	InkMaterial->SetScalarParameterValue(TEXT("Opacity"), Opacity);
}

float UTGScreenInkWidget::GetNow() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.f;
}
