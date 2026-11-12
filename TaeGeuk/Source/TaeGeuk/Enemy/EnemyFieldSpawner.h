#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyFieldSpawner.generated.h"

class AEnemyCharacter;
class UBoxComponent;

// 적이 나올 수 있는 구역. 액터를 회전·스케일해서 박스를 밭 모양에 맞춘다.
// 스스로는 아무것도 스폰하지 않고 AEnemyStageManager가 SpawnEnemy를 부른다.
UCLASS()
class TAEGEUK_API AEnemyFieldSpawner : public AActor
{
	GENERATED_BODY()

public:
	AEnemyFieldSpawner();

	// 박스 안의 랜덤한 내비메시 지점에 스폰한다. 자리를 못 찾으면 nullptr. 서버 전용.
	AEnemyCharacter* SpawnEnemy(TSubclassOf<AEnemyCharacter> EnemyClass);

protected:
	UPROPERTY(VisibleAnywhere, Category = "Spawn")
	TObjectPtr<UBoxComponent> SpawnArea;
};
