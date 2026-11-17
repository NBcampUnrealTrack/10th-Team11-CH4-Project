
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTT_CheonmaGanggi.generated.h"

class ACharacter;
class UAnimMontage;
class UStaticMeshComponent;
class UNiagaraSystem;
class UNiagaraComponent;

/**
 * 천마강기 - 1페이즈에서 2페이즈로 전환
 *
 * 0.00 : 강기 몽타주 / Niagara 구체
 * 2.00 : SM_Sphere 확대 시작
 * 2.30 : SM_Sphere 확대 완료
 * 6.00 : Niagara 구체 종료
 * 7.30 : 기 충전 시작
 * 8.00 : SM_Sphere 숨김
 * 8.90 : 광역 충격파
 * 10.33: 2페이즈 전환
 *
 * SM_Sphere는 천마의 pelvis 본을 따라 이동한다.
 * 무기 장착은 CheonmaSkillComponent가 담당한다.
 */
UCLASS()
class TAEGEUK_API UBTT_CheonmaGanggi : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTT_CheonmaGanggi();

protected:
	// ===== BT 실행 =====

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

	// ===== 애니메이션 =====

	UPROPERTY(EditAnywhere, Category = "Ganggi|Animation")
	TObjectPtr<UAnimMontage> GanggiMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Animation",
		meta = (ClampMin = "0.1")
	)
	float MontagePlayRate = 1.0f;

	// ===== 전체 타이밍 =====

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

	// ===== Static Mesh 구체 =====

	// BP_Cheonma에 배치한 Static Mesh Component
	UPROPERTY(EditAnywhere, Category = "Ganggi|StaticSphere")
	FName SphereComponentName = TEXT("SM_Sphere");

	// 따라갈 본 또는 소켓
	UPROPERTY(EditAnywhere, Category = "Ganggi|StaticSphere")
	FName SphereAttachBone = TEXT("pelvis");

	// pelvis 기준 상대 위치
	UPROPERTY(EditAnywhere, Category = "Ganggi|StaticSphere")
	FVector SphereBoneOffset = FVector::ZeroVector;

	// 본이 없을 때 Mesh 기준 오프셋
	UPROPERTY(EditAnywhere, Category = "Ganggi|StaticSphere")
	FVector SphereMeshOffset = FVector(0.f, 0.f, 100.f);

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|StaticSphere",
		meta = (ClampMin = "0.0")
	)
	float SphereStartTime = 2.0f;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|StaticSphere",
		meta = (ClampMin = "0.01")
	)
	float SphereGrowDuration = 0.3f;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|StaticSphere",
		meta = (ClampMin = "0.0")
	)
	float SphereHideTime = 8.0f;

	// 구체 확대 감속 정도
	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|StaticSphere",
		meta = (ClampMin = "1.0")
	)
	float SphereGrowExponent = 2.0f;

	// true면 BP의 현재 월드 크기 대신
	// 아래 SphereWorldScaleOverride를 최종 크기로 사용
	UPROPERTY(EditAnywhere, Category = "Ganggi|StaticSphere")
	bool bOverrideSphereWorldScale = false;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|StaticSphere",
		meta = (EditCondition = "bOverrideSphereWorldScale")
	)
	FVector SphereWorldScaleOverride = FVector(2.f, 2.f, 2.f);

	// ===== 기존 Niagara 구체 =====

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

	// ===== Niagara =====

	UPROPERTY(EditAnywhere, Category = "Ganggi|Effects")
	TObjectPtr<UNiagaraSystem> ChargeEffect = nullptr;

	UPROPERTY(EditAnywhere, Category = "Ganggi|Effects")
	TObjectPtr<UNiagaraSystem> ExplosionEffect = nullptr;

	// ===== 충격파 =====

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0")
	)
	float KnockbackRadius = 750.f;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0")
	)
	float KnockbackStrength = 1100.f;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0")
	)
	float UpwardStrength = 250.f;

private:
	// ===== 실행 중 참조 =====

	TWeakObjectPtr<ACharacter> BossCharacter;

	TWeakObjectPtr<UStaticMeshComponent> SphereRef;

	TWeakObjectPtr<UNiagaraComponent> EnergySphereComponent;
	TWeakObjectPtr<UNiagaraComponent> ChargeEffectComponent;

	// 본의 Scale에 영향을 받지 않는 최종 월드 크기
	FVector SphereTargetWorldScale = FVector::OneVector;

	float StartWorldTime = 0.f;

	bool bSphereStarted = false;
	bool bSphereHidden = false;
	bool bSphereFinishedGrowing = false;

	bool bChargeStarted = false;
	bool bExplosionTriggered = false;
	bool bEnergySphereStopped = false;

	// ===== Static Mesh 구체 =====

	void SetupSphere();
	void UpdateSphere(float ElapsedTime);
	void ResetSphere();

	// ===== Niagara 구체 =====

	void SpawnEnergySphere();
	void StopEnergySphere();

	// ===== 기 충전 / 충격파 =====

	void StartCharging();
	void StopCharging();
	void ExecuteShockwave();

	// ===== 종료 =====

	void StopGanggiMontage();
	void Cleanup(bool bStopMontage);
};
