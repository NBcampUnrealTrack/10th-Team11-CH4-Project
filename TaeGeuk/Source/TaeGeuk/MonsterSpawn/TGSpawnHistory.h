#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/DataTable.h"
#include "TGSpawnHistory.generated.h"

class AEnemyCharacter;
class UDataTable;

// 행 이름은 퀘스트 ID, ObjectiveId는 스폰 테이블에서 기록하는 처치 목표다.
USTRUCT(BlueprintType)
struct TAEGEUK_API FTGHuntQuestRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName ObjectiveId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest", meta = (ClampMin = "1"))
	int32 RequiredKills = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName PrerequisiteQuest;

	// 연습 목표는 허수아비의 성공 판정으로만 진행한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	bool bPracticeAction = false;
};

UENUM(BlueprintType)
enum class ETGHuntQuestState : uint8
{
	Locked,
	Active,
	Completed,
	Skipped
};

USTRUCT(BlueprintType)
struct TAEGEUK_API FTGHuntQuestProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText Title;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	ETGHuntQuestState State = ETGHuntQuestState::Locked;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int32 CurrentKills = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int32 RequiredKills = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTGHuntQuestChanged, FName, QuestId, FTGHuntQuestProgress, Progress);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTGObjectiveKillCountChanged, FName, ObjectiveId, int32, TotalKills);

// 퀘스트가 늦게 시작되거나 레벨이 바뀌어도 이번 플레이의 처치 수를 조회할 수 있다.
UCLASS()
class TAEGEUK_API UTGSpawnHistory : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Quest|Kills")
	int32 GetKillCount(FName ObjectiveId) const;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Kills")
	FTGObjectiveKillCountChanged OnKillCountChanged;

	UFUNCTION(BlueprintPure, Category = "Quest")
	bool GetQuestProgress(FName QuestId, FTGHuntQuestProgress& Progress) const;

	UPROPERTY(BlueprintAssignable, Category = "Quest")
	FTGHuntQuestChanged OnQuestChanged;

	void RegisterQuests(const UDataTable& Table);
	bool RecordPracticeAction(FName QuestId);
	void SkipPractice();
	bool WasPracticeSkipped() const { return bPracticeSkipped; }
	bool Consume(const AActor& Pool, FName RowId);
	void TrackEnemy(AEnemyCharacter& Enemy, FName ObjectiveId);

private:
	UFUNCTION()
	void HandleEnemyDied(AEnemyCharacter* Enemy);

	UFUNCTION()
	void HandleEnemyDestroyed(AActor* Actor);

	TMap<FSoftObjectPath, TSet<FName>> FiredRows;
	TMap<TWeakObjectPtr<AActor>, FName> TrackedEnemies;
	TMap<FName, int32> KillCounts;

	struct FQuestDefinition
	{
		FName Objective;
		FName Prerequisite;
		bool bPractice = false;
	};

	TMap<FName, FQuestDefinition> Quests;
	UPROPERTY(Transient)
	TMap<FName, FTGHuntQuestProgress> QuestProgress;

	bool bPracticeSkipped = false;
	TMap<FName, int32> PracticeCounts;
	void RefreshQuests();
};
