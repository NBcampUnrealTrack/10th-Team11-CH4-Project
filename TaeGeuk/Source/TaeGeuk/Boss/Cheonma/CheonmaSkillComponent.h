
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

	// 스킬을 시작한다. 시작했으면 true.
	// 끝나는 시점은 OnSkillFinished로 알린다. 서버 전용.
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
	// 보스 공격에 맞는 순간 패링 판정이 성공하면 호출한다.
	UFUNCTION(BlueprintCallable, Category = "Cheonma")
	bool ReceiveParry(AActor* Parrier);

	// 패링으로 보스가 튕겨났을 때.
	// 서버와 모든 클라이언트에서 불린다.
	UPROPERTY(BlueprintAssignable, Category = "Cheonma")
	FOnCheonmaParried OnParried;

	// UCheonmaSkill이 끝날 때 부른다.
	void HandleSkillFinished(UCheonmaSkill* Skill, bool bInterrupted);

	// 2페이즈에 들어서 검을 들었는지.
	UFUNCTION(BlueprintPure, Category = "Cheonma|Sword")
	bool IsSwordDrawn() const { return bSwordDrawn; }

protected:
	virtual void BeginPlay() override;

	virtual void EndPlay(
		const EEndPlayReason::Type EndPlayReason
	) override;

	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps
	) const override;

	// 2페이즈부터 오른손에 드는 검.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Sword")
	TObjectPtr<UStaticMesh> SwordMesh;

	// 검을 붙일 소켓.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Sword")
	FName SwordSocketName = TEXT("SwordSocket");

	// 패링당해 튕겨날 때 재생하는 몽타주.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Parry")
	TObjectPtr<UAnimMontage> DeflectMontage;

	// 튕겨난 뒤 다음 행동까지 경직 시간.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Parry")
	float DeflectStunTime = 1.5f;

	// 체력이 다해 쓰러질 때 재생하는 몽타주.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Death")
	TObjectPtr<UAnimMontage> DeathMontage;

	// 보스가 쓰는 스킬들.
	UPROPERTY(EditAnywhere, Instanced, Category = "Cheonma")
	TArray<TObjectPtr<UCheonmaSkill>> Skills;

	// 스킬 실행 중이면 true로 쓰는 BB bool 키.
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

	// 체력 컴포넌트의 OnCheonmaDied에 묶는다.
	UFUNCTION()
	void HandleOwnerDied();

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_PlayDeath();

	UPROPERTY()
	TObjectPtr<UCheonmaSkill> CurrentSkill;

	// 서버에서 페이즈가 2가 됐는지 확인한다.
	void CheckPhaseForSword();

	// 검을 손에 붙인다.
	UFUNCTION()
	void OnRep_SwordDrawn();

	UPROPERTY(ReplicatedUsing = OnRep_SwordDrawn)
	bool bSwordDrawn = false;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> SwordComponent;

	FTimerHandle SwordPhaseTimerHandle;
};
