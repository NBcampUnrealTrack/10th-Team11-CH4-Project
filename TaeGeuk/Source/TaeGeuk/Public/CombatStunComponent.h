
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatStunComponent.generated.h"

class UAnimMontage;
class USoundBase;
class UAnimInstance;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStunEvent);

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class TAEGEUK_API UCombatStunComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatStunComponent();

	UPROPERTY(BlueprintAssignable, Category = "Stun")
	FOnStunEvent OnStunStarted;

	UPROPERTY(BlueprintAssignable, Category = "Stun")
	FOnStunEvent OnStunEnded;

	UFUNCTION(BlueprintCallable, Category = "Stun")
	void ApplyStun(float Duration);

	UFUNCTION(BlueprintCallable, Category = "Stun")
	void EndStun();

	UFUNCTION(BlueprintPure, Category = "Stun")
	bool IsStunned() const { return bStunned; }

protected:
	// 경직 애니메이션
	UPROPERTY(EditAnywhere, Category = "Stun|Animation")
	TObjectPtr<UAnimMontage> StunMontage = nullptr;

	// 경직 사운드
	UPROPERTY(EditAnywhere, Category = "Stun|Sound")
	TObjectPtr<USoundBase> StunSound = nullptr;

private:
	bool bStunned = false;
	FTimerHandle StunTimer;

	TWeakObjectPtr<UAnimInstance> PlayingAnimInstance;
};
