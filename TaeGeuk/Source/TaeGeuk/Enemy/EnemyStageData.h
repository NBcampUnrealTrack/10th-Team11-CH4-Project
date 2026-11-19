#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Templates/SubclassOf.h"
#include "EnemyStageData.generated.h"

class AEnemyCharacter;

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

// 스테이지 구성. 맵을 열지 않고 마릿수를 바꿀 수 있게 에셋으로 둔다.
// AEnemyStageManager의 StageData에 넣어 쓴다.
UCLASS()
class TAEGEUK_API UEnemyStageData : public UDataAsset
{
	GENERATED_BODY()

public:
	// 위에서부터 순서대로 진행한다.
	UPROPERTY(EditAnywhere, Category = "Stage")
	TArray<FEnemyStage> Stages;

	// 스테이지의 적이 전부 처치된 뒤 다음 스테이지까지(초).
	UPROPERTY(EditAnywhere, Category = "Stage", meta = (ClampMin = "0.1"))
	float NextStageDelay = 10.f;
};
