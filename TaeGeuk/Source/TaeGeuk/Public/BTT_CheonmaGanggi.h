
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTT_CheonmaGanggi.generated.h"

class ACharacter;
class UAnimMontage;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UNiagaraSystem;
class UNiagaraComponent;

/**
 * 천마강기 - 1페이즈에서 2페이즈 전환
 *
 * [기본 타이밍]
 * 0.00초  : 몽타주 및 에너지 Niagara 시작
 * 2.00초  : SM_Sphere 확대 시작
 * 2.30초  : SM_Sphere 확대 완료
 * 6.00초  : 에너지 Niagara 종료
 * 7.00초  : SM_Sphere 축소 시작
 * 7.30초  : spine_01 기 충전 시작
 * 8.00초  : SM_Sphere 숨김
 * 8.90초  : spine_01 폭발 + 광역 넉백
 * 10.33초 : 2페이즈 전환 완료
 */
UCLASS()
class TAEGEUK_API UBTT_CheonmaGanggi : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTT_CheonmaGanggi();

protected:

	// =========================================
	// Behavior Tree
	// =========================================

	virtual EBTNodeResult::Type ExecuteTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory) override;

	virtual void TickTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory,
		float DeltaSeconds) override;

	virtual EBTNodeResult::Type AbortTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory) override;

	// =========================================
	// 애니메이션
	// =========================================

	UPROPERTY(EditAnywhere, Category = "Ganggi|Animation")
	TObjectPtr<UAnimMontage> GanggiMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Animation",
		meta = (ClampMin = "0.1")
	)
	float MontagePlayRate = 1.0f;

	// =========================================
	// 전체 타이밍
	// =========================================

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Timing",
		meta = (ClampMin = "0.1")
	)
	float TotalDuration = 10.33f;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Timing",
		meta = (ClampMin = "0.0")
	)
	float ChargeStartTime = 7.30f;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Timing",
		meta = (ClampMin = "0.0")
	)
	float ExplosionTime = 8.90f;

	// =========================================
	// Static Mesh 구체
	// =========================================

	// BP_Cheonma에 배치한 Static Mesh 컴포넌트
	UPROPERTY(EditAnywhere, Category = "Ganggi|StaticSphere")
	FName SphereComponentName = TEXT("SM_Sphere");

	// 구체는 기존처럼 골반을 따라가도록 유지
	UPROPERTY(EditAnywhere, Category = "Ganggi|StaticSphere")
	FName SphereAttachBone = TEXT("pelvis");

	UPROPERTY(EditAnywhere, Category = "Ganggi|StaticSphere")
	FVector SphereBoneOffset = FVector::ZeroVector;

	// pelvis 본이 없을 경우 Mesh 기준 오프셋
	UPROPERTY(EditAnywhere, Category = "Ganggi|StaticSphere")
	FVector SphereMeshOffset = FVector(0.f, 0.f, 100.f);

	// 구체 등장 시점
	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|StaticSphere",
		meta = (ClampMin = "0.0")
	)
	float SphereStartTime = 2.0f;

	// 구체 확대 소요 시간
	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|StaticSphere",
		meta = (ClampMin = "0.01")
	)
	float SphereGrowDuration = 0.3f;

	// 구체 축소 시작 시점
	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|StaticSphere",
		meta = (ClampMin = "0.0")
	)
	float SphereShrinkStartTime = 7.0f;

	// 구체 완전 소멸 시점
	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|StaticSphere",
		meta = (ClampMin = "0.0")
	)
	float SphereHideTime = 8.0f;

	// 확대 곡선
	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|StaticSphere",
		meta = (ClampMin = "1.0")
	)
	float SphereGrowExponent = 2.0f;

	// 축소 곡선
	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|StaticSphere",
		meta = (ClampMin = "1.0")
	)
	float SphereShrinkExponent = 2.0f;

	// 구체 월드 크기를 직접 설정할지 여부
	UPROPERTY(EditAnywhere, Category = "Ganggi|StaticSphere")
	bool bOverrideSphereWorldScale = false;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|StaticSphere",
		meta = (EditCondition = "bOverrideSphereWorldScale")
	)
	FVector SphereWorldScaleOverride = FVector(2.f, 2.f, 2.f);

	// =========================================
	// 기존 에너지 Niagara
	// =========================================

	UPROPERTY(EditAnywhere, Category = "Ganggi|EnergySphere")
	TObjectPtr<UNiagaraSystem> EnergySphereEffect = nullptr;

	UPROPERTY(EditAnywhere, Category = "Ganggi|EnergySphere")
	FName EnergySphereAttachBone = TEXT("pelvis");

	UPROPERTY(EditAnywhere, Category = "Ganggi|EnergySphere")
	FVector EnergySphereBoneOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Ganggi|EnergySphere")
	FVector EnergySphereOffset = FVector(0.f, 0.f, 100.f);

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|EnergySphere",
		meta = (ClampMin = "0.01")
	)
	float EnergySphereScale = 1.0f;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|EnergySphere",
		meta = (ClampMin = "0.0")
	)
	float EnergySphereEndTime = 6.0f;

	// =========================================
	// 기 충전 / 폭발 Niagara
	// =========================================

	UPROPERTY(EditAnywhere, Category = "Ganggi|Effects")
	TObjectPtr<UNiagaraSystem> ChargeEffect = nullptr;

	UPROPERTY(EditAnywhere, Category = "Ganggi|Effects")
	TObjectPtr<UNiagaraSystem> ExplosionEffect = nullptr;

	// 두 이펙트가 공통으로 사용하는 본
	// 기본값: spine_01
	UPROPERTY(EditAnywhere, Category = "Ganggi|Effects")
	FName EffectAttachBone = TEXT("spine_01");

	// spine_01 본의 로컬 좌표 기준 오프셋
	UPROPERTY(EditAnywhere, Category = "Ganggi|Effects")
	FVector EffectOffset = FVector::ZeroVector;

	// 부모 본의 크기를 상속하지 않을 때 사용할 크기
	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Effects",
		meta = (ClampMin = "0.01")
	)
	float ChargeEffectWorldScale = 1.0f;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Effects",
		meta = (ClampMin = "0.01")
	)
	float ExplosionEffectWorldScale = 1.0f;

	// =========================================
	// 광역 충격파
	// =========================================

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0")
	)
	float KnockbackRadius = 750.0f;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0")
	)
	float KnockbackStrength = 1100.0f;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0")
	)
	float UpwardStrength = 250.0f;

private:

	// =========================================
	// 실행 중 참조
	// =========================================

	TWeakObjectPtr<ACharacter> BossCharacter;
	TWeakObjectPtr<UStaticMeshComponent> SphereRef;

	TWeakObjectPtr<UNiagaraComponent> EnergySphereComponent;
	TWeakObjectPtr<UNiagaraComponent> ChargeEffectComponent;

	FVector SphereTargetWorldScale = FVector::OneVector;

	double StartWorldTime = 0.0;

	bool bSphereStarted = false;
	bool bSphereHidden = false;
	bool bSphereFinishedGrowing = false;

	bool bEnergySphereStopped = false;
	bool bChargeStarted = false;
	bool bExplosionTriggered = false;

	// =========================================
	// SM_Sphere
	// =========================================

	void SetupSphere();
	void UpdateSphere(float ElapsedTime);
	void ResetSphere();

	// =========================================
	// Niagara
	// =========================================

	void SpawnEnergySphere();
	void StopEnergySphere();

	void StartCharging();
	void StopCharging();

	// spine_01의 월드 위치를 계산
	FVector GetEffectWorldLocation(
		const ACharacter* Boss) const;

	// =========================================
	// 광역 충격파
	// =========================================

	void ExecuteShockwave();

	// =========================================
	// 종료
	// =========================================

	void StopGanggiMontage();
	void Cleanup(bool bStopMontage);
};
