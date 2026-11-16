#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Boss/Cheonma/CheonmaTypes.h"
#include "CheonmaSkillComponent.generated.h"

class UAnimMontage;
class UCheonmaSkill;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCheonmaSkillFinished, ECheonmaSkill, Skill, bool, bInterrupted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCheonmaParried, AActor*, Parrier);

// 천마 스킬 실행기. BP_Cheonma에 붙인다.
// BT 태스크는 TryUseSkill로 시작을 요청하고, OnSkillFinished로 끝을 받는다.
// 한 번에 스킬 하나만 실행한다.
UCLASS(ClassGroup = (Cheonma), meta = (BlueprintSpawnableComponent))
class TAEGEUK_API UCheonmaSkillComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCheonmaSkillComponent();

	// 스킬을 시작한다. 시작했으면 true. 끝나는 시점은 OnSkillFinished로 알린다. 서버 전용.
	UFUNCTION(BlueprintCallable, Category = "Cheonma")
	bool TryUseSkill(ECheonmaSkill Skill, AActor* Target);

	// 이 보스에 있는 스킬이고 다른 스킬을 실행 중이 아닌지만 확인한다.
	// 쿨다운, 사거리, 페이즈는 BT 데코레이터가 맡는다.
	UFUNCTION(BlueprintPure, Category = "Cheonma")
	bool CanUseSkill(ECheonmaSkill Skill) const;

	UFUNCTION(BlueprintCallable, Category = "Cheonma")
	void CancelCurrentSkill();

	UFUNCTION(BlueprintPure, Category = "Cheonma")
	bool IsBusy() const { return CurrentSkill != nullptr; }

	UPROPERTY(BlueprintAssignable, Category = "Cheonma")
	FOnCheonmaSkillFinished OnSkillFinished;

	// 플레이어가 패링에 성공했을 때 부른다. 서버 전용.
	// 보스 공격에 맞는 순간(TakeDamage 안, DamageCauser가 보스) 패링 판정이 성공하면 호출한다.
	// 패링 가능한 공격이면 보스가 튕겨나고 true. 스킬처럼 패링이 안 되는 공격이면 false라서 피해를 그대로 받으면 된다.
	UFUNCTION(BlueprintCallable, Category = "Cheonma")
	bool ReceiveParry(AActor* Parrier);

	// 패링으로 보스가 튕겨났을 때. 서버와 모든 클라이언트에서 불린다.
	// 게이지 충전 같은 게임 로직은 서버(HasAuthority)에서만 처리한다.
	UPROPERTY(BlueprintAssignable, Category = "Cheonma")
	FOnCheonmaParried OnParried;

	// UCheonmaSkill이 끝날 때 부른다.
	void HandleSkillFinished(UCheonmaSkill* Skill, bool bInterrupted);

	// 2페이즈에 들어서 검을 들었는지. 서버와 클라이언트 모두에서 맞는 값이다.
	UFUNCTION(BlueprintPure, Category = "Cheonma|Sword")
	bool IsSwordDrawn() const { return bSwordDrawn; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// 2페이즈부터 오른손에 드는 검. 비워 두면 검을 들지 않는다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Sword")
	TObjectPtr<UStaticMesh> SwordMesh;

	// 검을 붙일 소켓. SK_HeavenlyDemon_Skeleton의 SwordSocket은 hand_r에 스케일 0.01로 붙어 있어서
	// 100배인 뼈 스케일을 상쇄한다. 쥐는 위치는 소켓에서 고친다(뼈 스케일 때문에 위치 값은 m 단위).
	UPROPERTY(EditAnywhere, Category = "Cheonma|Sword")
	FName SwordSocketName = TEXT("SwordSocket");

	// 패링당해 튕겨날 때 재생하는 몽타주.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Parry")
	TObjectPtr<UAnimMontage> DeflectMontage;

	// 튕겨난 뒤 다음 행동까지 경직 시간(초).
	UPROPERTY(EditAnywhere, Category = "Cheonma|Parry")
	float DeflectStunTime = 1.5f;

	// 체력이 다해 쓰러질 때 재생하는 몽타주. 비워 두면 그 자리에 서서 멈춘다.
	// 몽타주의 Enable Auto Blend Out을 꺼야 끝난 뒤 쓰러진 자세로 남는다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Death")
	TObjectPtr<UAnimMontage> DeathMontage;

	// 보스가 쓰는 스킬들. 디테일 패널에서 항목을 추가하고 스킬 클래스를 고른다.
	UPROPERTY(EditAnywhere, Instanced, Category = "Cheonma")
	TArray<TObjectPtr<UCheonmaSkill>> Skills;

	// 스킬 실행 중이면 true로 쓰는 BB bool 키. BT가 Blackboard 데코레이터로 다른 행동을 막는다.
	// 이 키를 보는 데코레이터를 실행 중인 스킬 가지에 Self 중단으로 걸면 스킬이 바로 끊긴다.
	UPROPERTY(EditAnywhere, Category = "Cheonma")
	FName BusyKeyName = TEXT("IsBusy");

private:
	UCheonmaSkill* FindSkill(ECheonmaSkill Skill) const;

	void SetBusyKey(bool bBusy) const;

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_PlayMontage(UAnimMontage* Montage);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_StopMontage(UAnimMontage* Montage);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Parried(AActor* Parrier);

	// 체력 컴포넌트의 OnCheonmaDied에 묶는다. 서버에서만 불린다.
	UFUNCTION()
	void HandleOwnerDied();

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_PlayDeath();

	UPROPERTY()
	TObjectPtr<UCheonmaSkill> CurrentSkill;

	// 서버에서 페이즈가 2가 됐는지 확인하고, 됐으면 검을 든다.
	void CheckPhaseForSword();

	// 검을 손에 붙인다. 한 번 들면 다시 넣지 않는다.
	UFUNCTION()
	void OnRep_SwordDrawn();

	UPROPERTY(ReplicatedUsing = OnRep_SwordDrawn)
	bool bSwordDrawn = false;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> SwordComponent;

	FTimerHandle SwordPhaseTimerHandle;
};
