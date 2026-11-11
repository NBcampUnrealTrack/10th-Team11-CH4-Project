
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MonsterDeathRewardComponent.generated.h"

// 아이템별 드롭 설정
USTRUCT(BlueprintType)
struct FMonsterDropItem
{
	GENERATED_BODY()

	// 생성할 아이템 BP 클래스
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drop")
	TSubclassOf<AActor> ItemClass;

	// 드롭 확률 (%)
	// 30 = 30%, 100 = 확정 드롭
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drop",
		meta = (ClampMin = "0.0", ClampMax = "100.0",
			UIMin = "0.0", UIMax = "100.0"))
	float DropChance = 100.0f;

	// 최소 드롭 수량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drop",
		meta = (ClampMin = "1"))
	int32 MinCount = 1;

	// 최대 드롭 수량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drop",
		meta = (ClampMin = "1"))
	int32 MaxCount = 1;
};

// 경험치 지급 요청 이벤트
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnMonsterExpReward,
	AActor*, Killer,
	int32, ExpAmount
);

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class TAEGEUK_API UMonsterDeathRewardComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMonsterDeathRewardComponent();

	// 몬스터 처치 시 지급할 경험치
	UPROPERTY(EditAnywhere, BlueprintReadWrite,
		Category = "Monster|Reward",
		meta = (ClampMin = "0"))
	int32 ExperienceReward = 50;

	// 드롭 가능한 아이템 목록
	UPROPERTY(EditAnywhere, BlueprintReadWrite,
		Category = "Monster|Reward")
	TArray<FMonsterDropItem> DropItems;

	// 드롭 아이템이 퍼지는 범위(cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite,
		Category = "Monster|Drop",
		meta = (ClampMin = "0.0"))
	float DropRadius = 100.0f;

	// 몬스터 위치 기준 아이템 생성 높이(cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite,
		Category = "Monster|Drop")
	float DropHeight = 30.0f;

	// 처치자가 플레이어일 때만 경험치 지급할지
	UPROPERTY(EditAnywhere, BlueprintReadWrite,
		Category = "Monster|Reward")
	bool bRequirePlayerKiller = true;

	// 경험치 시스템이 받아서 처리할 이벤트
	UPROPERTY(BlueprintAssignable,
		Category = "Monster|Events")
	FOnMonsterExpReward OnExperienceRewardRequested;

	// 기존 HP 시스템에서 사망 확정 시 호출
	UFUNCTION(BlueprintCallable,
		Category = "Monster|Reward")
	void HandleDeath(AActor* Killer);

	// 보상 지급 완료 여부
	UFUNCTION(BlueprintPure,
		Category = "Monster|Reward")
	bool HasGrantedReward() const
	{
		return bRewardGranted;
	}

	// 몬스터를 재사용하거나 리스폰할 때 초기화
	UFUNCTION(BlueprintCallable,
		Category = "Monster|Reward")
	void ResetReward();

private:
	// 경험치 및 드롭 중복 방지
	UPROPERTY(Transient)
	bool bRewardGranted = false;

	void SpawnDropItems();
};
