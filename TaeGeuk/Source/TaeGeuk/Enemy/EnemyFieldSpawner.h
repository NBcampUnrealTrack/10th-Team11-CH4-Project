#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyFieldSpawner.generated.h"

class AEnemyCharacter;
class UBoxComponent;

// 박스 안의 랜덤한 위치에 적을 스폰한다. 액터를 회전·스케일해서 박스를 밭 모양에 맞춘다.
// 게임이 시작될 때 한 번, 서버에서만 스폰한다. 내비메시 위의 지점만 고른다.
UCLASS()
class TAEGEUK_API AEnemyFieldSpawner : public AActor
{
	GENERATED_BODY()

public:
	AEnemyFieldSpawner();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Spawn")
	TObjectPtr<UBoxComponent> SpawnArea;

	// 한 마리마다 이 중 하나를 고른다. 같은 클래스를 여러 번 넣으면 그만큼 자주 나온다.
	UPROPERTY(EditAnywhere, Category = "Spawn")
	TArray<TSubclassOf<AEnemyCharacter>> EnemyClasses;

	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "0"))
	int32 SpawnCount = 3;
};
