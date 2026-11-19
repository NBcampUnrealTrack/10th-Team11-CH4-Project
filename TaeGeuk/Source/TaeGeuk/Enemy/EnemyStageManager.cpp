#include "Enemy/EnemyStageManager.h"

#include "Components/CapsuleComponent.h"
#include "Enemy/EnemyCharacter.h"
#include "Enemy/EnemyCombatSubsystem.h"
#include "Enemy/EnemyStageData.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "MonsterSpawn/TGMonsterLevelComponent.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogEnemyStage, Log, All);

AEnemyStageManager::AEnemyStageManager()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	PoolSpawnTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Taegeuk/AI/MonsterSpawn/DT_MonsterSpawnOffsets.DT_MonsterSpawnOffsets")));

#if WITH_EDITORONLY_DATA
	// 스트리밍으로 내렸다 올리면 진행이 처음부터 다시 시작된다.
	bIsSpatiallyLoaded = false;
#endif
}

void AEnemyStageManager::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// 풀은 BeginPlay에서 바로 스폰하므로 그보다 먼저 도는 여기서 그 행들을 이미 스폰한 것으로 기록해 둔다.
	// 풀이 퀘스트를 등록하는 일은 그대로 남는다.
	const UWorld* World = GetWorld();
	UTGSpawnHistory* History = World && World->IsGameWorld() && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UTGSpawnHistory>() : nullptr;
	if (!History || !HasAuthority() || !StageData)
	{
		return;
	}

	if (const UDataTable* Table = PoolSpawnTable.LoadSynchronous())
	{
		for (const FName RowId : Table->GetRowNames())
		{
			History->Consume(*this, *Table, RowId);
		}
	}
}

void AEnemyStageManager::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority() && StageData)
	{
		GetWorldTimerManager().SetTimer(UpdateTimer, this, &AEnemyStageManager::Update, 0.5f, true);
	}
}

void AEnemyStageManager::Update()
{
	const UTGSpawnHistory* History = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSpawnHistory>() : nullptr;
	const APawn* Player = PickPlayer();
	if (!History || !Player)
	{
		return;
	}

	const FEnemyStagePhase* ActivePhase = nullptr;
	bool bAllCompleted = !StageData->Phases.IsEmpty();
	for (const FEnemyStagePhase& Phase : StageData->Phases)
	{
		FTGHuntQuestProgress Progress;
		History->GetQuestProgress(Phase.QuestId, Progress);
		if (Progress.State == ETGHuntQuestState::Active)
		{
			ActivePhase = &Phase;
		}
		bAllCompleted &= Progress.State == ETGHuntQuestState::Completed;
	}

	if (ActivePhase)
	{
		if (!bOpeningDone)
		{
			SpawnOpening(*ActivePhase, *Player);
		}
		// 자리를 못 찾아 아무도 안 남았을 때도 다시 채운다.
		else if (KillsSinceWave >= StageData->KillsPerWave || AliveEnemies.IsEmpty())
		{
			SpawnWave(*ActivePhase, *Player);
		}
	}
	else if (bAllCompleted && AliveEnemies.IsEmpty() && !bFinalBossSpawned)
	{
		FTGHuntQuestProgress Progress;
		History->GetQuestProgress(StageData->FinalBossQuestId, Progress);
		if (Progress.State == ETGHuntQuestState::Active)
		{
			SpawnFinalBoss(*Player);
		}
	}
}

void AEnemyStageManager::SpawnOpening(const FEnemyStagePhase& Phase, const APawn& Player)
{
	bOpeningDone = true;
	KillsSinceWave = 0;

	const FRotator Facing(0.f, Player.GetActorRotation().Yaw, 0.f);
	const FVector Forward = Facing.Vector();
	const FVector Right = FRotationMatrix(Facing).GetUnitAxis(EAxis::Y);
	for (const FEnemyOpeningSpawn& Spawn : StageData->Opening)
	{
		const FVector Point = Player.GetActorLocation() + Forward * Spawn.Offset.X + Right * Spawn.Offset.Y;
		if (!SpawnAt(Spawn.EnemyClass, Point, Player, Phase.MinLevel, Phase.MaxLevel, Phase.HealthScale, Phase.DamageScale))
		{
			// 정해 둔 자리가 막혀 있으면 같은 거리의 앞쪽 어딘가에 낸다.
			const float Distance = Spawn.Offset.Size();
			SpawnInBand(Spawn.EnemyClass, Distance, Distance + 300.f, Player, Facing.Yaw, Phase.MinLevel, Phase.MaxLevel, Phase.HealthScale, Phase.DamageScale);
		}
	}

	UE_LOG(LogEnemyStage, Log, TEXT("Opening: %d enemies."), AliveEnemies.Num());
}

void AEnemyStageManager::SpawnWave(const FEnemyStagePhase& Phase, const APawn& Player)
{
	// 한 번에 여러 마리가 처치됐으면 그만큼 여러 번 치를 낸다. 아무도 안 남아서 온 경우에도 한 번은 낸다.
	const int32 Waves = FMath::Max(1, KillsSinceWave / StageData->KillsPerWave);
	KillsSinceWave = FMath::Max(0, KillsSinceWave - Waves * StageData->KillsPerWave);
	const int32 Before = AliveEnemies.Num();
	const float Bearing = FMath::FRandRange(0.f, 360.f);
	for (int32 Needed = FMath::Min(Waves * StageData->SpawnPerWave, StageData->MaxAlive - Before); Needed > 0; --Needed)
	{
		const FEnemySpawnType* Type = PickType(Phase);
		if (!Type)
		{
			break;
		}
		SpawnInBand(Type->EnemyClass, Type->MinDistance, Type->MaxDistance, Player, Bearing, Phase.MinLevel, Phase.MaxLevel, Phase.HealthScale, Phase.DamageScale);
	}

	UE_LOG(LogEnemyStage, Log, TEXT("Wave for %s: %d -> %d alive (max %d)."), *Phase.QuestId.ToString(), Before, AliveEnemies.Num(), StageData->MaxAlive);
}

void AEnemyStageManager::SpawnFinalBoss(const APawn& Player)
{
	// 한 방향이 막혀 있을 수 있어 방향을 바꿔 가며 찾는다. 못 찾으면 다음 Update에서 다시 시도한다.
	if (SpawnInBand(StageData->FinalBossClass, StageData->FinalBossDistance, StageData->FinalBossDistance + 300.f, Player, Player.GetActorRotation().Yaw, StageData->FinalBossLevel, StageData->FinalBossLevel))
	{
		bFinalBossSpawned = true;
		UE_LOG(LogEnemyStage, Log, TEXT("Final boss spawned."));
	}
}

APawn* AEnemyStageManager::PickPlayer() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const UEnemyCombatSubsystem* Combat = GetWorld()->GetSubsystem<UEnemyCombatSubsystem>();
	TArray<APawn*> Players;
	if (GameState && Combat)
	{
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
			if (Pawn && Combat->IsEnemyTarget(Pawn))
			{
				Players.Add(Pawn);
			}
		}
	}
	return Players.IsEmpty() ? nullptr : Players[FMath::RandHelper(Players.Num())];
}

const FEnemySpawnType* AEnemyStageManager::PickType(const FEnemyStagePhase& Phase) const
{
	TArray<const FEnemySpawnType*> Open;
	float TotalWeight = 0.f;
	for (const FEnemySpawnType& Type : Phase.Types)
	{
		if (!Type.EnemyClass || Type.Weight <= 0.f)
		{
			continue;
		}

		if (Type.MaxAlive > 0)
		{
			int32 Alive = 0;
			for (const AEnemyCharacter* Enemy : AliveEnemies)
			{
				Alive += Enemy && Enemy->GetClass() == Type.EnemyClass ? 1 : 0;
			}
			if (Alive >= Type.MaxAlive)
			{
				continue;
			}
		}

		Open.Add(&Type);
		TotalWeight += Type.Weight;
	}

	float Roll = FMath::FRandRange(0.f, TotalWeight);
	for (const FEnemySpawnType* Type : Open)
	{
		Roll -= Type->Weight;
		if (Roll <= 0.f)
		{
			return Type;
		}
	}
	return Open.IsEmpty() ? nullptr : Open.Last();
}

AEnemyCharacter* AEnemyStageManager::SpawnInBand(TSubclassOf<AEnemyCharacter> EnemyClass, float MinDistance, float MaxDistance, const APawn& Player, float Bearing, int32 MinLevel, int32 MaxLevel, float HealthScale, float DamageScale)
{
	const float FarLimit = StageData->MaxSpawnDistance;
	for (int32 Attempt = 0; Attempt < 48; ++Attempt)
	{
		// 무리가 나오는 방향이 벽 쪽이면 자리가 없다. 몇 번 실패하면 아무 방향에서나 찾는다.
		// 필드 구석에서는 둘레 대부분이 벽 밖이라 넉넉히 시도한다.
		const float HalfArc = Attempt < 8 ? StageData->WaveArc * 0.5f : 180.f;
		const float Yaw = Bearing + FMath::FRandRange(-HalfArc, HalfArc);
		const float Distance = FMath::Min(FMath::FRandRange(MinDistance, FMath::Max(MinDistance, MaxDistance)), FarLimit);
		const FVector Point = Player.GetActorLocation() + FRotator(0.f, Yaw, 0.f).Vector() * Distance;
		if (AEnemyCharacter* Enemy = SpawnAt(EnemyClass, Point, Player, MinLevel, MaxLevel, HealthScale, DamageScale))
		{
			return Enemy;
		}
	}
	return nullptr;
}

AEnemyCharacter* AEnemyStageManager::SpawnAt(TSubclassOf<AEnemyCharacter> EnemyClass, const FVector& Point, const APawn& Player, int32 MinLevel, int32 MaxLevel, float HealthScale, float DamageScale)
{
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	const ANavigationData* NavData = Nav ? Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) : nullptr;
	if (!NavData || !EnemyClass)
	{
		return nullptr;
	}

	const FVector QueryExtent(100.f, 100.f, 500.f);
	FNavLocation Ground;
	FNavLocation PlayerGround;
	if (!Nav->ProjectPointToNavigation(Point, Ground, QueryExtent) || !Nav->ProjectPointToNavigation(Player.GetActorLocation(), PlayerGround, QueryExtent))
	{
		return nullptr;
	}

	// 내비메시는 필드 벽 너머에도 깔려 있다. 플레이어 자리에서 끝까지 걸어갈 수 있는 곳만 필드 안이다.
	FPathFindingQuery Query(this, *NavData, PlayerGround.Location, Ground.Location);
	Query.SetAllowPartialPaths(false);
	const FPathFindingResult Path = Nav->FindPathSync(Query);
	if (!Path.IsSuccessful() || Path.IsPartial())
	{
		return nullptr;
	}

	const float HalfHeight = EnemyClass.GetDefaultObject()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Location = Ground.Location + FVector::UpVector * (HalfHeight + 2.f);
	const FRotator Facing(0.f, (Player.GetActorLocation() - Location).Rotation().Yaw, 0.f);
	FActorSpawnParameters Params;
	Params.bDeferConstruction = true;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
	AEnemyCharacter* Enemy = GetWorld()->SpawnActor<AEnemyCharacter>(EnemyClass, Location, Facing, Params);
	if (!Enemy)
	{
		return nullptr;
	}

	// HUD가 읽는 몬스터 레벨. ATGMonsterSpawnPool이 붙이던 것과 같은 방식이다.
	UTGMonsterLevelComponent* Level = NewObject<UTGMonsterLevelComponent>(Enemy);
	Level->MonsterLevel = FMath::RandRange(MinLevel, FMath::Max(MinLevel, MaxLevel));
	Enemy->AddInstanceComponent(Level);
	Level->RegisterComponent();
	// BeginPlay가 체력을 채우기 전에 곱해 둔다.
	Enemy->ScaleStats(HealthScale, DamageScale);
	Enemy->FinishSpawning(FTransform(Facing, Location));
	if (!IsValid(Enemy))
	{
		return nullptr;
	}

	AliveEnemies.Add(Enemy);
	Enemy->OnDied.AddDynamic(this, &AEnemyStageManager::HandleEnemyDied);
	Enemy->OnDestroyed.AddDynamic(this, &AEnemyStageManager::HandleEnemyDestroyed);
	return Enemy;
}

void AEnemyStageManager::HandleEnemyDied(AEnemyCharacter* Enemy)
{
	if (AliveEnemies.Remove(Enemy) > 0)
	{
		++KillsSinceWave;
	}
}

void AEnemyStageManager::HandleEnemyDestroyed(AActor* Actor)
{
	// 처치된 적은 HandleEnemyDied에서 이미 빠졌으므로 여기서는 아무 일도 없다.
	AliveEnemies.Remove(Cast<AEnemyCharacter>(Actor));
}
