#pragma once

#include "CoreMinimal.h"
#include "Boss/Cheonma/CheonmaSkill.h"
#include "CheonmaSkill_Singong.generated.h"

// 천마신공: 기본공격. 근접, 천마 바로 앞을 3번 치고 마지막 타격에 넘어뜨린다.
// BT 조건: 쿨 없음, DistanceToTarget 300 이하.
// 패링할 수 있는 유일한 공격이다.
// 처음엔 권(Montage)을 쓰고, 천마강기가 끝난 뒤부터 검(SwordMontage)을 쓴다.
UCLASS()
class TAEGEUK_API UCheonmaSkill_Singong : public UCheonmaSkill
{
	GENERATED_BODY()

public:
	UCheonmaSkill_Singong();

	virtual UAnimMontage* GetMontage() const override;
	virtual void InitializeSkill() override;

protected:
	virtual void OnActivated() override;

	// 천마강기 이후 쓰는 검 몽타주. 비어 있으면 권 몽타주를 계속 쓴다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	TObjectPtr<UAnimMontage> SwordMontage;

	// 각 타격이 이전 타격(첫 타는 시전 시작)으로부터 몇 초 뒤에 나가는지.
	// 0.8초 박자의 엇박(치고-쉬고-치고-치고): 0.8, 2.4, 3.2초에 타격. 권/검 몽타주가 이 박자에 맞춰져 있다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	TArray<float> HitIntervals;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float HitRadius = 250.f;

	// 정면 기준 반각(도).
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float HitHalfAngle = 60.f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float DamagePerHit = 15.f;

	// 타격마다 보스에게서 멀어지는 쪽으로 밀친다. 0이면 밀치지 않는다.
	// 약하게 둬야 다음 타격의 범위 밖으로 밀려나지 않는다. 300이면 두 번 맞고 250 밖으로 나가 막타가 빗나갔다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float KnockbackStrength = 150.f;

	// 마지막 타격은 크게 밀친다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float FinalKnockbackStrength = 800.f;

	// 마지막 타격의 피해 타입. 기본은 넘어짐.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	TSubclassOf<UDamageType> FinalHitDamageType;

private:
	void DoHit(int32 HitIndex);

	UFUNCTION()
	void HandleSkillFinished(ECheonmaSkill FinishedSkill, bool bInterrupted);

	bool bUseSword = false;
};
