#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyStageManager.generated.h"

class AEnemyCharacter;
class UDataTable;
class UEnemyStageData;
struct FEnemySpawnType;
struct FEnemyStagePhase;

// 필드의 적 스폰을 맡는다. 진행 중인 퀘스트의 구성으로 플레이어 주변에 적을 내고,
// 몇 마리 처치될 때마다 그보다 많이 내서 동시에 상대하는 수를 상한까지 늘린다. 퀘스트가 모두 끝나면 스폰을 멈추고,
// 남은 적까지 처치되면 마지막 적(중간보스)을 낸다. 서버에서만 돈다.
UCLASS()
class TAEGEUK_API AEnemyStageManager : public AActor
{
	GENERATED_BODY()

public:
	AEnemyStageManager();

	virtual void PostInitializeComponents() override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category = "Stage")
	TObjectPtr<UEnemyStageData> StageData;

	// ATGMonsterSpawnPool이 쓰는 스폰 표. 이 맵에서는 그 풀이 같은 퀘스트의 적을 한꺼번에 내지 않게 막는다.
	UPROPERTY(EditAnywhere, Category = "Stage")
	TSoftObjectPtr<UDataTable> PoolSpawnTable;

private:
	void Update();
	void SpawnOpening(const FEnemyStagePhase& Phase, const APawn& Player);
	void SpawnWave(const FEnemyStagePhase& Phase, const APawn& Player);
	void SpawnFinalBoss(const APawn& Player);

	// 살아 있는 플레이어 중 하나.
	APawn* PickPlayer() const;

	// 상한에 걸리지 않은 종류 중 비중대로 하나.
	const FEnemySpawnType* PickType(const FEnemyStagePhase& Phase) const;

	// Bearing(도) 방향의 거리 띠 안에서 자리를 찾아 스폰한다.
	AEnemyCharacter* SpawnInBand(TSubclassOf<AEnemyCharacter> EnemyClass, float MinDistance, float MaxDistance, const APawn& Player, float Bearing, int32 MinLevel, int32 MaxLevel, float HealthScale = 1.f, float DamageScale = 1.f);

	// Point 근처의, 플레이어가 걸어서 갈 수 있는 바닥에 스폰한다. 자리가 안 되면 nullptr.
	AEnemyCharacter* SpawnAt(TSubclassOf<AEnemyCharacter> EnemyClass, const FVector& Point, const APawn& Player, int32 MinLevel, int32 MaxLevel, float HealthScale = 1.f, float DamageScale = 1.f);

	UFUNCTION()
	void HandleEnemyDied(AEnemyCharacter* Enemy);

	// 죽지 않고 사라진 적이 있어도 진행이 멈추지 않게 한다.
	UFUNCTION()
	void HandleEnemyDestroyed(AActor* Actor);

	UPROPERTY()
	TSet<TObjectPtr<AEnemyCharacter>> AliveEnemies;

	FTimerHandle UpdateTimer;
	int32 KillsSinceWave = 0;
	bool bOpeningDone = false;
	bool bFinalBossSpawned = false;
};
