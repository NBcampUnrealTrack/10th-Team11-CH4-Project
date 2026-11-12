#include "Enemy/EnemyStageManager.h"

#include "Enemy/EnemyCharacter.h"
#include "Enemy/EnemyFieldSpawner.h"
#include "Enemy/EnemyStageData.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogEnemyStage, Log, All);

AEnemyStageManager::AEnemyStageManager()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

#if WITH_EDITORONLY_DATA
	// 스트리밍으로 내렸다 올리면 스테이지가 처음부터 다시 시작된다.
	bIsSpatiallyLoaded = false;
#endif
}

void AEnemyStageManager::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		StartStage(0);
	}
}

void AEnemyStageManager::StartStage(int32 StageIndex)
{
	if (!StageData || !StageData->Stages.IsValidIndex(StageIndex) || SpawnAreas.IsEmpty())
	{
		return;
	}

	CurrentStageIndex = StageIndex;
	for (const FEnemyStageGroup& Group : StageData->Stages[StageIndex].Groups)
	{
		for (int32 Index = 0; Index < Group.Count; ++Index)
		{
			// 고른 구역에 자리가 없으면 다음 구역에서 다시 시도한다.
			const int32 FirstArea = FMath::RandHelper(SpawnAreas.Num());
			for (int32 Offset = 0; Offset < SpawnAreas.Num(); ++Offset)
			{
				AEnemyFieldSpawner* Area = SpawnAreas[(FirstArea + Offset) % SpawnAreas.Num()];
				if (AEnemyCharacter* Enemy = Area ? Area->SpawnEnemy(Group.EnemyClass) : nullptr)
				{
					AliveEnemies.Add(Enemy);
					Enemy->OnDied.AddDynamic(this, &AEnemyStageManager::HandleEnemyDied);
					Enemy->OnDestroyed.AddDynamic(this, &AEnemyStageManager::HandleEnemyDestroyed);
					break;
				}
			}
		}
	}

	UE_LOG(LogEnemyStage, Log, TEXT("Stage %d started with %d enemies."), StageIndex + 1, AliveEnemies.Num());

	// 한 마리도 못 나왔으면 처치할 적이 없어 멈추므로 바로 다음으로 넘긴다.
	CheckStageCleared();
}

void AEnemyStageManager::CheckStageCleared()
{
	if (AliveEnemies.IsEmpty() && StageData && StageData->Stages.IsValidIndex(CurrentStageIndex + 1))
	{
		GetWorldTimerManager().SetTimer(NextStageTimer, FTimerDelegate::CreateUObject(this, &AEnemyStageManager::StartStage, CurrentStageIndex + 1), StageData->NextStageDelay, false);
	}
}

void AEnemyStageManager::HandleEnemyDied(AEnemyCharacter* Enemy)
{
	if (AliveEnemies.Remove(Enemy) > 0)
	{
		CheckStageCleared();
	}
}

void AEnemyStageManager::HandleEnemyDestroyed(AActor* Actor)
{
	// 처치된 적은 HandleEnemyDied에서 이미 빠졌으므로 여기서는 아무 일도 없다.
	if (AliveEnemies.Remove(Cast<AEnemyCharacter>(Actor)) > 0)
	{
		CheckStageCleared();
	}
}
