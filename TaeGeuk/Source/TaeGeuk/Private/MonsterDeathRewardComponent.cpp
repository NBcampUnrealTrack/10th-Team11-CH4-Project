
#include "MonsterDeathRewardComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"

UMonsterDeathRewardComponent::UMonsterDeathRewardComponent()
{
	// Tick 필요 없음
	PrimaryComponentTick.bCanEverTick = false;
}

void UMonsterDeathRewardComponent::HandleDeath(AActor* Killer)
{
	AActor* Owner = GetOwner();

	if (!Owner)
	{
		return;
	}

	// 이미 보상을 처리했다면 중단
	if (bRewardGranted)
	{
		return;
	}

	// 중복 호출 방지를 위해 먼저 완료 처리
	bRewardGranted = true;

	// 경험치 지급 대상 확인
	bool bCanGiveExperience = !bRequirePlayerKiller;

	if (bRequirePlayerKiller)
	{
		const APawn* KillerPawn = Cast<APawn>(Killer);

		bCanGiveExperience =
			KillerPawn && KillerPawn->IsPlayerControlled();
	}

	// 경험치 지급 이벤트 발생
	if (bCanGiveExperience && ExperienceReward > 0)
	{
		OnExperienceRewardRequested.Broadcast(
			Killer,
			ExperienceReward
		);

		UE_LOG(
			LogTemp,
			Log,
			TEXT("[MonsterReward] EXP: %d / Killer: %s"),
			ExperienceReward,
			*GetNameSafe(Killer)
		);
	}

	// 아이템 드롭 실행
	SpawnDropItems();
}

void UMonsterDeathRewardComponent::SpawnDropItems()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();

	if (!Owner || !World)
	{
		return;
	}

	// 몬스터의 사망 위치
	const FVector DropOrigin =
		Owner->GetActorLocation() +
		FVector(0.0f, 0.0f, DropHeight);

	// 등록된 아이템 목록 순회
	for (const FMonsterDropItem& Drop : DropItems)
	{
		// 아이템 클래스가 없으면 건너뜀
		if (!Drop.ItemClass)
		{
			continue;
		}

		// 0~100% 드롭 확률
		const float Chance = FMath::Clamp(
			Drop.DropChance,
			0.0f,
			100.0f
		);

		// 확률 0%면 드롭하지 않음
		if (Chance <= 0.0f)
		{
			continue;
		}

		// 랜덤 확률 판정
		if (Chance < 100.0f &&
			FMath::FRand() * 100.0f >= Chance)
		{
			continue;
		}

		// 최소·최대 드롭 수량 보정
		const int32 MinimumCount = FMath::Max(
			1,
			Drop.MinCount
		);

		const int32 MaximumCount = FMath::Max(
			MinimumCount,
			Drop.MaxCount
		);

		// 실제 드롭 수량 결정
		const int32 DropCount = FMath::RandRange(
			MinimumCount,
			MaximumCount
		);

		// 결정된 수량만큼 액터 생성
		for (int32 Index = 0; Index < DropCount; ++Index)
		{
			// 원형 범위 내 랜덤 위치
			const FVector2D RandomOffset =
				FMath::RandPointInCircle(
					FMath::Max(0.0f, DropRadius)
				);

			const FVector SpawnLocation =
				DropOrigin +
				FVector(
					RandomOffset.X,
					RandomOffset.Y,
					0.0f
				);

			// 아이템 생성 시 충돌 처리
			FActorSpawnParameters SpawnParams;

			SpawnParams.SpawnCollisionHandlingOverride =
				ESpawnActorCollisionHandlingMethod::
				AdjustIfPossibleButAlwaysSpawn;

			AActor* SpawnedItem =
				World->SpawnActor<AActor>(
					Drop.ItemClass,
					SpawnLocation,
					FRotator::ZeroRotator,
					SpawnParams
				);

			if (SpawnedItem)
			{
				UE_LOG(
					LogTemp,
					Log,
					TEXT("[MonsterReward] Item Dropped: %s"),
					*GetNameSafe(SpawnedItem)
				);
			}
		}
	}
}

void UMonsterDeathRewardComponent::ResetReward()
{
	bRewardGranted = false;
}
