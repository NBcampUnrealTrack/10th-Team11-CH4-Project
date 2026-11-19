#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Templates/SubclassOf.h"
#include "EnemyStageData.generated.h"

class AEnemyCharacter;

// 한 종류의 적이 플레이어로부터 얼마나 떨어져 나오는지. 가까운 띠에 근접, 먼 띠에 원거리를 두면 진형이 된다.
USTRUCT(BlueprintType)
struct FEnemySpawnType
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	TSubclassOf<AEnemyCharacter> EnemyClass;

	// 플레이어로부터의 거리 범위(cm).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage", meta = (ClampMin = "0"))
	float MinDistance = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage", meta = (ClampMin = "0"))
	float MaxDistance = 1600.f;

	// 다른 종류와 비교한 뽑힐 비중.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage", meta = (ClampMin = "0"))
	float Weight = 1.f;

	// 동시에 살아 있을 수 있는 수. 0이면 제한이 없다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage", meta = (ClampMin = "0"))
	int32 MaxAlive = 0;
};

// 퀘스트 하나가 진행 중일 때 나오는 적 구성.
USTRUCT(BlueprintType)
struct FEnemyStagePhase
{
	GENERATED_BODY()

	// DT_HuntQuests의 행 이름. 이 퀘스트가 진행 중일 때만 이 구성으로 스폰한다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	FName QuestId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	TArray<FEnemySpawnType> Types;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage", meta = (ClampMin = "1"))
	int32 MinLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage", meta = (ClampMin = "1"))
	int32 MaxLevel = 1;

	// 이 퀘스트 동안 나오는 적의 체력과 공격력에 곱한다. 1이면 블루프린트 값 그대로다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage", meta = (ClampMin = "0.1"))
	float HealthScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage", meta = (ClampMin = "0.1"))
	float DamageScale = 1.f;
};

// 시작하자마자 플레이어 앞에 놓는 적 한 마리.
USTRUCT(BlueprintType)
struct FEnemyOpeningSpawn
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	TSubclassOf<AEnemyCharacter> EnemyClass;

	// 플레이어가 보는 방향 기준 위치(cm). X는 앞, Y는 오른쪽.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	FVector2D Offset = FVector2D(1000.0, 0.0);
};

// 필드 스폰 구성. 맵을 열지 않고 숫자를 바꿀 수 있게 에셋으로 둔다.
// AEnemyStageManager의 StageData에 넣어 쓴다.
UCLASS()
class TAEGEUK_API UEnemyStageData : public UDataAsset
{
	GENERATED_BODY()

public:
	// 퀘스트 순서대로 둔다. 전부 완료되면 스폰이 멈춘다.
	UPROPERTY(EditAnywhere, Category = "Stage")
	TArray<FEnemyStagePhase> Phases;

	// 첫 스폰. 플레이어가 바로 적을 보게 정해진 자리에 놓는다. 레벨은 진행 중인 퀘스트 구성을 따른다.
	UPROPERTY(EditAnywhere, Category = "Stage")
	TArray<FEnemyOpeningSpawn> Opening;

	// KillsPerWave마리가 처치될 때마다 SpawnPerWave마리를 낸다. 낸 수가 더 많으면 동시에 상대하는 수가 늘어난다.
	UPROPERTY(EditAnywhere, Category = "Stage", meta = (ClampMin = "1"))
	int32 KillsPerWave = 2;

	UPROPERTY(EditAnywhere, Category = "Stage", meta = (ClampMin = "1"))
	int32 SpawnPerWave = 3;

	// 동시에 살아 있을 수 있는 적의 상한.
	UPROPERTY(EditAnywhere, Category = "Stage", meta = (ClampMin = "1"))
	int32 MaxAlive = 10;

	// 한 번에 나오는 무리가 플레이어를 기준으로 퍼지는 각도(도). 근접 뒤에 원거리가 서게 한 방향으로 몰아 낸다.
	UPROPERTY(EditAnywhere, Category = "Stage", meta = (ClampMin = "0", ClampMax = "360"))
	float WaveArc = 90.f;

	// 어떤 적도 플레이어로부터 이보다 멀리 나오지 않는다(cm).
	UPROPERTY(EditAnywhere, Category = "Stage", meta = (ClampMin = "0"))
	float MaxSpawnDistance = 8000.f;

	// 모든 퀘스트가 끝나고 남은 적까지 다 처치되면 나오는 적. 이 퀘스트가 진행 중일 때만 나온다.
	UPROPERTY(EditAnywhere, Category = "Stage|Boss")
	TSubclassOf<AEnemyCharacter> FinalBossClass;

	UPROPERTY(EditAnywhere, Category = "Stage|Boss")
	FName FinalBossQuestId;

	UPROPERTY(EditAnywhere, Category = "Stage|Boss", meta = (ClampMin = "0"))
	float FinalBossDistance = 1800.f;

	UPROPERTY(EditAnywhere, Category = "Stage|Boss", meta = (ClampMin = "1"))
	int32 FinalBossLevel = 10;
};
