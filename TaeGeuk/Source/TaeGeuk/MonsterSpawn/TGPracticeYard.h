#pragma once

#include "CoreMinimal.h"
#include "Enemy/EnemyCharacter.h"
#include "TGPracticeYard.generated.h"

class ATGPlayerCharacter;
class UTGSpawnHistory;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class USceneComponent;
class UAnimMontage;
class UAnimSequence;

struct TAEGEUK_API FTGPracticeComboProgress
{
	bool RecordHit(int32 Index, int32 Instance, double Now, double ExpiresAt);

	int32 NextHit = 0;
	int32 LastIndex = INDEX_NONE;
	int32 LastInstance = INDEX_NONE;
	double Expiration = 0.0;
};


UCLASS()
class TAEGEUK_API ATGPracticeYard : public AEnemyCharacter
{
	GENERATED_BODY()
public:
	ATGPracticeYard();
	FVector GetElderGuideLocation() const;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, Category = "Practice")
	TObjectPtr<USkeletalMeshComponent> Elder;

	UPROPERTY(EditAnywhere, Category = "Practice", meta = (ClampMin = "200"))
	float YardRadius = 1000.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Practice|Attack")
	TObjectPtr<USceneComponent> TrainingArmPivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Practice|Attack")
	TObjectPtr<UStaticMeshComponent> TrainingArm;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Practice|Attack", meta = (ClampMin = "0.1"))
	float AttackInterval = 2.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Practice|Attack", meta = (ClampMin = "0.1"))
	float WindupDuration = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Practice|Attack", meta = (ClampMin = "0.1"))
	float SwingDuration = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Practice|Attack", meta = (ClampMin = "50"))
	float ArmLength = 260.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Practice|Attack", meta = (ClampMin = "1"))
	float ArmRadius = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Practice|Attack")
	bool bUseRotatingArm = true;
	// 무기 끝 소켓을 지정하면 애니메이션의 소켓 궤적으로 접촉을 검사한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Practice|Animation")
	FName AttackTipSocket;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Practice|Animation")
	TObjectPtr<UAnimMontage> TrainingAttackMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Practice|Animation")
	TObjectPtr<UAnimMontage> TrainingHitMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Practice|Animation")
	TObjectPtr<UAnimSequence> TrainingAttackAnimation;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Practice|Animation")
	TObjectPtr<UAnimSequence> TrainingHitAnimation;
	UFUNCTION(BlueprintNativeEvent, Category = "Practice|Animation")
	void OnTrainingAttackStarted(bool bParryLesson);
	UFUNCTION(BlueprintNativeEvent, Category = "Practice|Animation")
	void OnTrainingAttackEnded();
	UFUNCTION(BlueprintNativeEvent, Category = "Practice|Animation")
	void OnTrainingHit();
	UFUNCTION(BlueprintImplementableEvent, Category = "Practice|Feedback")
	void OnTrainingDefenseResolved(ATGPlayerCharacter* Player, bool bSucceeded, bool bParryLesson);

private:
	friend class FTGPracticeDefenseTest;
	bool IsActive(FName Id) const;
	void ResetDefenseAttack();
	void UpdateTrainingArm(float Yaw);
	void TrainDefense(ATGPlayerCharacter& Player, FName Id, float DeltaSeconds);
	UPROPERTY()
	TObjectPtr<UTGSpawnHistory> History;
	UPROPERTY(EditDefaultsOnly, Category = "Practice")
	TSoftObjectPtr<UDataTable> QuestTable;

	TWeakObjectPtr<ATGPracticeYard> DefenseTarget;
	FName DefenseQuest;
	float StrikeTimer = 0.f;
	float SwingElapsed = 0.f;
	float SwingYaw = 0.f;
	FVector PreviousTip = FVector::ZeroVector;
	bool bSwinging = false;
	bool bContactResolved = false;
	bool bTalking = false;
	FTGPracticeComboProgress ComboProgress;
};
