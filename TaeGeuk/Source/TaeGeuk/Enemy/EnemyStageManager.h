#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyStageManager.generated.h"

class AEnemyCharacter;
class AEnemyFieldSpawner;
class UEnemyStageData;

// 스테이지를 순서대로 진행한다. 게임이 시작되면 첫 스테이지의 적을 스폰 구역에 풀고,
// 전부 처치되면 StageData의 NextStageDelay 뒤에 다음 스테이지를 시작한다. 서버에서만 돈다.
UCLASS()
class TAEGEUK_API AEnemyStageManager : public AActor
{
	GENERATED_BODY()

public:
	AEnemyStageManager();

protected:
	virtual void BeginPlay() override;

	// 스테이지별 적 구성과 스테이지 사이 대기 시간.
	UPROPERTY(EditAnywhere, Category = "Stage")
	TObjectPtr<UEnemyStageData> StageData;

	// 적은 한 마리마다 이 중 한 곳을 골라 나온다.
	UPROPERTY(EditInstanceOnly, Category = "Stage")
	TArray<TObjectPtr<AEnemyFieldSpawner>> SpawnAreas;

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
