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

	// 각 타격이 이전 타격(첫 타는 시전 시작)으로부터 몇 초 뒤에 나가는지. 표: 1초, 1초, 1.5초.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	TArray<float> HitIntervals;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float HitRadius = 250.f;

	// 정면 기준 반각(도).
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float HitHalfAngle = 60.f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float DamagePerHit = 15.f;

	// 마지막 타격의 피해 타입. 기본은 넘어짐.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	TSubclassOf<UDamageType> FinalHitDamageType;

private:
	void DoHit(int32 HitIndex);

	UFUNCTION()
	void HandleSkillFinished(ECheonmaSkill FinishedSkill, bool bInterrupted);

	bool bUseSword = false;
};
