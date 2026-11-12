#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "TGMonsterSpawnPool.generated.h"

class AEnemyCharacter;
class UBoxComponent;
class UTGSpawnHistory;

USTRUCT(BlueprintType)
struct TAEGEUK_API FTGMonsterSpawnRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	FName PoolId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	TArray<TSoftClassPtr<AEnemyCharacter>> MonsterClasses;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0"))
	int32 SpawnCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster", meta = (ClampMin = "1"))
	int32 MinMonsterLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster", meta = (ClampMin = "1"))
	int32 MaxMonsterLevel = 1;

	// 0이면 처치 기록만 남긴다. 양수면 이 행 이름이 퀘스트 ID가 된다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest", meta = (ClampMin = "0"))
	int32 RequiredKills = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName PrerequisiteQuest;

	// 여러 구역의 처치를 하나의 퀘스트 목표로 합산할 때 같은 ID를 사용한다. 비워두면 행 이름을 사용한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName ObjectiveId;

	void PostSerialize(const FArchive& Ar);

private:
	UPROPERTY()
	TSoftClassPtr<AEnemyCharacter> MonsterClass_DEPRECATED;

	UPROPERTY()
	TArray<TSoftClassPtr<AEnemyCharacter>> AdditionalMonsterClasses_DEPRECATED;
};

template<>
struct TStructOpsTypeTraits<FTGMonsterSpawnRow> : public TStructOpsTypeTraitsBase2<FTGMonsterSpawnRow>
{
	enum { WithPostSerialize = true };
};

UCLASS(Blueprintable)
class TAEGEUK_API ATGMonsterSpawnPool : public AActor
{
	GENERATED_BODY()

public:
	ATGMonsterSpawnPool();

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Spawn Pool")
	FName PoolId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn Pool")
	TSoftObjectPtr<UDataTable> SpawnTable;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Quest")
	TSoftObjectPtr<UDataTable> QuestTable;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Spawn Pool")
	TObjectPtr<UBoxComponent> SpawnBox;

	UFUNCTION(BlueprintImplementableEvent, Category = "Spawn Pool")
	void OnPoolMonsterSpawned(FName RowId, AEnemyCharacter* Monster);

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnRoundQuestChanged(FName QuestId, FTGHuntQuestProgress Progress);
	void CheckRoundStarts();
	void StartRow(FName RowId);
	TSet<FName> WaitingRows;

	bool ContainsCapsule(const FVector& Center, float Radius, float HalfHeight) const;
	void SpawnGroup(FName RowId, const FTGMonsterSpawnRow& Row, UTGSpawnHistory& History);
};
