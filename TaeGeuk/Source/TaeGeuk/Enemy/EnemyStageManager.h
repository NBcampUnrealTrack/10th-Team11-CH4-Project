#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyStageManager.generated.h"

class AEnemyCharacter;
class AEnemyFieldSpawner;

// 스테이지에 나오는 적 한 종류와 마릿수.
USTRUCT(BlueprintType)
struct FEnemyStageGroup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	TSubclassOf<AEnemyCharacter> EnemyClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage", meta = (ClampMin = "1"))
	int32 Count = 1;
};

USTRUCT(BlueprintType)
struct FEnemyStage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	TArray<FEnemyStageGroup> Groups;
};

// 스테이지를 순서대로 진행한다. 게임이 시작되면 첫 스테이지의 적을 스폰 구역에 풀고,
// 전부 처치되면 NextStageDelay 뒤에 다음 스테이지를 시작한다. 서버에서만 돈다.
UCLASS()
class TAEGEUK_API AEnemyStageManager : public AActor
{
	GENERATED_BODY()

public:
	AEnemyStageManager();

protected:
	virtual void BeginPlay() override;

	// 위에서부터 순서대로 진행한다.
	UPROPERTY(EditAnywhere, Category = "Stage")
	TArray<FEnemyStage> Stages;

	// 적은 한 마리마다 이 중 한 곳을 골라 나온다.
	UPROPERTY(EditInstanceOnly, Category = "Stage")
	TArray<TObjectPtr<AEnemyFieldSpawner>> SpawnAreas;

	// 스테이지의 적이 전부 처치된 뒤 다음 스테이지까지(초).
	UPROPERTY(EditAnywhere, Category = "Stage", meta = (ClampMin = "0.1"))
	float NextStageDelay = 10.f;

private:
	void StartStage(int32 StageIndex);
	void CheckStageCleared();

	UFUNCTION()
	void HandleEnemyDied(AEnemyCharacter* Enemy);

	// 죽지 않고 사라진 적이 있어도 스테이지가 멈추지 않게 한다.
	UFUNCTION()
	void HandleEnemyDestroyed(AActor* Actor);

	UPROPERTY()
	TSet<TObjectPtr<AEnemyCharacter>> AliveEnemies;

	FTimerHandle NextStageTimer;
	int32 CurrentStageIndex = INDEX_NONE;
};
