#include "Enemy/EnemyFieldSpawner.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Enemy/EnemyCharacter.h"
#include "Engine/World.h"
#include "NavigationSystem.h"

AEnemyFieldSpawner::AEnemyFieldSpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	SpawnArea = CreateDefaultSubobject<UBoxComponent>(TEXT("SpawnArea"));
	SetRootComponent(SpawnArea);
	SpawnArea->InitBoxExtent(FVector(500.f, 500.f, 200.f));
	SpawnArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpawnArea->SetGenerateOverlapEvents(false);
	SpawnArea->SetCanEverAffectNavigation(false);

#if WITH_EDITORONLY_DATA
	// 스테이지 매니저가 참조하므로 월드 파티션 스트리밍으로 내려가면 안 된다.
	bIsSpatiallyLoaded = false;
#endif
}

AEnemyCharacter* AEnemyFieldSpawner::SpawnEnemy(TSubclassOf<AEnemyCharacter> EnemyClass)
{
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!HasAuthority() || !Nav || !EnemyClass)
	{
		return nullptr;
	}

	const FTransform Area = SpawnArea->GetComponentTransform();
	const FVector Extent = SpawnArea->GetUnscaledBoxExtent();
	// 박스 높이 안에서 바닥을 찾는다.
	const FVector QueryExtent(50.f, 50.f, SpawnArea->GetScaledBoxExtent().Z);
	const float HalfHeight = EnemyClass.GetDefaultObject()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;

	// 고른 자리가 내비메시 밖이거나 막혀 있으면 다른 자리를 고른다.
	for (int32 Attempt = 0; Attempt < 10; ++Attempt)
	{
		const FVector Point = Area.TransformPosition(FVector(FMath::FRandRange(-Extent.X, Extent.X), FMath::FRandRange(-Extent.Y, Extent.Y), 0.f));
		FNavLocation Ground;
		if (!Nav->ProjectPointToNavigation(Point, Ground, QueryExtent))
		{
			continue;
		}

		const FRotator Facing(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
		if (AEnemyCharacter* Enemy = GetWorld()->SpawnActor<AEnemyCharacter>(EnemyClass, Ground.Location + FVector::UpVector * HalfHeight, Facing, Params))
		{
			return Enemy;
		}
	}

	return nullptr;
}
