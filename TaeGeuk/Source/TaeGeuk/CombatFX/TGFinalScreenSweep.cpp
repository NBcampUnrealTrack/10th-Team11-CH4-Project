#include "CombatFX/TGFinalAttackFX.h"
#include "TGPlayerCharacter.h"
#include "Enemy/EnemyCharacter.h"
#include "CheonmaHealthComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr float LateralCost = 1.25f;
	constexpr float SweepDuration = .82f;

	float FrontDistance(float Time)
	{
		return 2750.f * Time + 122.f * (1.f - FMath::Exp(-18.f * Time));
	}
}

void UTGFinalAttackFX::LockScreenTargets()
{
	LockedTargets.Reset();
	if (!Controller)
	{
		return;
	}
	int32 Width, Height;
	Controller->GetViewportSize(Width, Height);
	if (Width <= 0 || Height <= 0)
	{
		return;
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (const auto* Enemy = Cast<AEnemyCharacter>(Actor))
		{
			if (Enemy->IsDead())
			{
				continue;
			}
		}
		else
		{
			const auto* Boss = Actor->FindComponentByClass<UCheonmaHealthComponent>();
			if (!Boss || Boss->IsDead() || Boss->IsTransitionPending())
			{
				continue;
			}
		}
		FVector Center, Extent;
		Actor->GetActorBounds(false, Center, Extent);
		FVector2D Pixel(-1, -1);
		const bool bProjected = Controller->ProjectWorldLocationToScreen(Center, Pixel);
		const bool bInside = bProjected && Pixel.X >= 0 && Pixel.X <= Width && Pixel.Y >= 0 && Pixel.Y <= Height;
		if (bInside)
		{
			LockedTargets.Add(Actor);
		}
		UE_LOG(LogTemp, Display, TEXT("FINAL_VIEW_LOCK target=%s included=%d uv=%.4f,%.4f"), *Actor->GetName(), bInside, Pixel.X / Width,
			Pixel.Y / Height);
	}
}

float UTGFinalAttackFX::FoldDistance(const FVector& Location) const
{
	const FVector Offset = Location - WaveTip;
	return FMath::Abs(FVector::DotProduct(Offset, Forward)) + LateralCost * FMath::Abs(FVector::DotProduct(Offset, Right));
}

void UTGFinalAttackFX::TickScreenSweep(float Flight)
{
	if (Flight == 0.f)
	{
		FoldScale = 1.f;
		for (const auto& Entry : LockedTargets)
		{
			if (const AActor* Target = Entry.Get())
			{
				FoldScale = FMath::Max(FoldScale, FoldDistance(Target->GetActorLocation()) / FrontDistance(SweepDuration));
			}
		}
		PostMID->SetVectorParameterValue(TEXT("FoldOrigin"), FLinearColor(WaveTip));
		PostMID->SetVectorParameterValue(TEXT("FoldForward"), FLinearColor(Forward));
		PostMID->SetVectorParameterValue(TEXT("FoldRight"), FLinearColor(Right));
	}
	const float Travel = FrontDistance(Flight) * FoldScale;
	PostMID->SetVectorParameterValue(TEXT("FoldState"), FLinearColor(Travel, Flight, LateralCost));
	for (int32 Index = LockedTargets.Num() - 1; Index >= 0; --Index)
	{
		AActor* Target = LockedTargets[Index].Get();
		if (!IsValid(Target))
		{
			LockedTargets.RemoveAtSwap(Index);
			continue;
		}
		const FVector Body = Target->GetActorLocation();
		if (FoldDistance(Body) > Travel && Flight < SweepDuration)
		{
			continue;
		}
		HitLockedTarget(Target, Body, Travel, false);
	}
}

void UTGFinalAttackFX::HitLockedTarget(AActor* Target, const FVector& Contact, float Travel, bool bBlade)
{
	// 칼날 판정과 화면 접힘 판정이 같은 잠금 항목을 먼저 지워 피해가 한 번만 들어가게 함
	if (!LockedTargets.RemoveSingleSwap(Target))
	{
		return;
	}
	if (!Player->DamageFinalTarget(Target))
	{
		return;
	}
	WaveContacts.Add({Contact, Age});
	UE_LOG(LogTemp, Display, TEXT("FINAL_FOLD_HIT target=%s age=%.6f travel=%.1f route=%s"), *Target->GetName(), Age, Travel,
		bBlade ? TEXT("blade") : TEXT("fold"));
}
