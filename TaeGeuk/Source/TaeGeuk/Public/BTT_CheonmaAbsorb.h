#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTT_CheonmaAbsorb.generated.h"

class ACharacter;
class UAnimInstance;
class UAnimMontage;
class UNiagaraSystem;
class UNiagaraComponent;

UCLASS()
class TAEGEUK_API UBTT_CheonmaAbsorb : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTT_CheonmaAbsorb();

protected:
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

	UPROPERTY(EditAnywhere, Category = "Absorb|Animation")
	TObjectPtr<UAnimMontage> AbsorbMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Absorb|Timing")
	float TargetingDuration = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Absorb|Timing")
	float GrabDuration = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Absorb|Combat")
	float GrabDamage = 15.0f;

	UPROPERTY(EditAnywhere, Category = "Absorb|Movement")
	float StopDistance = 160.0f;

	UPROPERTY(EditAnywhere, Category = "Absorb|Movement")
	float PullSpeed = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Absorb|Movement")
	float RotationSpeed = 360.0f;

	UPROPERTY(EditAnywhere, Category = "Absorb|Effects")
	TObjectPtr<UNiagaraSystem> TargetingEffect = nullptr;

	UPROPERTY(EditAnywhere, Category = "Absorb|Effects")
	TObjectPtr<UNiagaraSystem> GrabEffect = nullptr;

private:
	enum class EAbsorbState : uint8
	{
		Targeting,
		Grabbing
	};

	EAbsorbState State = EAbsorbState::Targeting;

	float ElapsedTime = 0.0f;
	bool bMovementLocked = false;

	uint8 SavedMovementMode = 0;
	uint8 SavedCustomMovementMode = 0;

	TWeakObjectPtr<ACharacter> BossRef;
	TWeakObjectPtr<ACharacter> TargetRef;
	TWeakObjectPtr<UAnimInstance> AnimRef;

	TWeakObjectPtr<UNiagaraComponent> TargetingEffectRef;
	TWeakObjectPtr<UNiagaraComponent> GrabEffectRef;

	void RotateTowardTarget(float DeltaSeconds);
	bool BeginGrab();
	void UpdateGrab(float DeltaSeconds);
	void ReleaseGrab();
	void Cleanup();
};
