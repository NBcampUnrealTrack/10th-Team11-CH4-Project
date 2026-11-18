#pragma once

#include "CoreMinimal.h"
#include "Enemy/EnemyCharacter.h"
#include "MidBossCharacter.generated.h"

class UAnimMontage;

// 패턴 안의 타격 한 번. 판정은 중간보스 위치에서 정면 부채꼴로 낸다.
USTRUCT(BlueprintType)
struct FMidBossHit
{
	GENERATED_BODY()

	// 패턴 시작부터 판정까지(초). 몽타주에서 칼이 지나가는 순간에 맞춘다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	float Time = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	float Radius = 300.f;

	// 정면 기준 반각(도). 180이면 전방위.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	float HalfAngle = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	float Damage = 15.f;
};

// 중간보스 공격 패턴 하나. 수치와 몽타주는 BP_MidBoss에서 바꾼다.
USTRUCT(BlueprintType)
struct FMidBossPattern
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	TObjectPtr<UAnimMontage> Montage;

	// 타깃이 이 거리 범위 안에 있어야 쓴다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	float MinRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	float MaxRange = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	float Cooldown = 0.f;

	// 쓸 수 있는 패턴이 여럿일 때 고르는 비중.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	float Weight = 1.f;

	// 시간순으로 적는다. 첫 타격 전까지가 예비동작이다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	TArray<FMidBossHit> Hits;

	// 마지막 판정 뒤 다음 행동까지(초).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	float RecoveryTime = 0.8f;

	// 첫 판정(돌진이 있으면 돌진 시작) 이 시간(초) 전부터 방향을 고정한다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss")
	float FocusLockTime = 0.2f;

	// 0보다 크면 DashStartTime에 바라보는 방향으로 돌진한다. 타깃 앞 DashStopDistance에서 멈춘다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss|Dash")
	float DashDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss|Dash")
	float DashStartTime = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss|Dash")
	float DashDuration = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MidBoss|Dash")
	float DashStopDistance = 150.f;
};

// 공격 패턴을 여러 개 가진 중간보스. 일반 적의 공격 흐름(예비동작, 신호, 판정, 경직)을 그대로 쓰고
// TryAttack에서 지금 쓸 수 있는 패턴 하나를 골라 그 수치로 공격한다.
// BT는 일반 적과 같은 Enemy Attack 태스크를 쓴다.
// 숨긴 묶음은 중간보스에서 쓰이지 않는다. 공격 수치는 패턴이 대신하고,
// 공격권, 거리 유지, 백스텝은 BT_MidBoss에 그 노드가 없다.
UCLASS(HideCategories = ("Enemy|Attack", "Enemy|Engage", "Enemy|Spacing", "Enemy|Disengage"))
class TAEGEUK_API AMidBossCharacter : public AEnemyCharacter
{
	GENERATED_BODY()

public:
	AMidBossCharacter();

	// 쓸 수 있는 패턴이 하나라도 있으면 true.
	virtual bool CanAttack(const AActor* Target) const override;
	virtual bool TryAttack(AActor* Target) override;

	// 사거리와 쿨타임만 본다. 공격 중인지는 CanAttack이 본다.
	UFUNCTION(BlueprintPure, Category = "MidBoss")
	bool IsPatternReady(int32 PatternIndex, const AActor* Target) const;

	// 지금 하고 있거나 마지막으로 한 패턴. 없으면 None.
	UFUNCTION(BlueprintPure, Category = "MidBoss")
	FName GetCurrentPatternName() const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void DoAttackHit() override;

	// 고른 패턴의 타격들 중 가장 넓은 반경과 각도를 그린다. 돌진 패턴은 발밑에서 돌진 끝의 베기가 닿는 곳까지 직사각형으로 그린다.
	virtual bool GetAttackIndicatorShape(float& OutRadius, float& OutHalfAngle, float& OutHalfWidth) const override;
	virtual void HideAttackIndicator() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MidBoss")
	TArray<FMidBossPattern> Patterns;

	// 패턴이 끝난 뒤 다음 패턴까지 쉬는 시간(초). 범위 안에서 랜덤.
	UPROPERTY(EditAnywhere, Category = "MidBoss")
	float PatternIntervalMin = 0.6f;

	UPROPERTY(EditAnywhere, Category = "MidBoss")
	float PatternIntervalMax = 1.2f;

private:
	int32 ChoosePattern(const AActor* Target) const;
	void StartLunge();

	// 타깃이 지금 자리에 있을 때 돌진할 거리. StartLunge와 범위 표시가 같이 쓴다.
	float GetLungeDistance(const FMidBossPattern& Pattern, const AActor* Target) const;
	bool GetDashIndicatorShape(int32 PatternIndex, const AActor* Target, float& OutLength, float& OutHalfWidth) const;

	// 돌진 거리는 출발할 때 타깃 위치로 정해지므로, 출발 전까지 각 머신이 타깃을 따라 표시 길이를 다시 잰다.
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_TrackDashIndicator(AActor* Target, uint8 PatternIndex, float DashDelay);

	// 돌진하는 몸을 따라 표시가 밀려가지 않게 출발 순간의 자리에 세워 둔다.
	void AnchorDashIndicator();

	UFUNCTION()
	void HandlePatternFinished(bool bInterrupted);

	TWeakObjectPtr<AActor> DashIndicatorTarget;
	int32 DashIndicatorPattern = INDEX_NONE;
	double DashIndicatorAnchorTime = 0.0;
	bool bDashIndicatorAnchored = false;

	TArray<double> PatternReadyTimes;
	double NextPatternTime = 0.0;

	int32 CurrentPattern = INDEX_NONE;
	int32 CurrentHit = 0;
	TWeakObjectPtr<AActor> CurrentTarget;

	FTimerHandle LungeTimer;
};
