#pragma once

#include "CoreMinimal.h"
#include "Boss/Cheonma/CheonmaSkill.h"
#include "CheonmaSkill_Strike.generated.h"

// 준비시간 뒤 한 번 크게 치는 스킬. 군림보, 천마장, 천마검이 이 형태다.
// 기본값은 기획 표 기준이고, 피해량(+ 15, ++ 30, +++ 50)은 임시값이다.
UCLASS(Abstract)
class TAEGEUK_API UCheonmaSkill_Strike : public UCheonmaSkill
{
	GENERATED_BODY()

protected:
	virtual void OnActivated() override;

	// 시전 시작부터 판정까지(초). 표의 준비시간.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Strike")
	float WindupTime = 1.f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Strike")
	float HitRadius = 500.f;

	// 정면 기준 반각(도). 180이면 전방위.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Strike")
	float HitHalfAngle = 180.f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Strike")
	float Damage = 30.f;

	// 0이면 밀치지 않는다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Strike")
	float KnockbackStrength = 0.f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Strike")
	TSubclassOf<UDamageType> DamageTypeClass;

private:
	void DoStrike();
};

// 천마군림보: 근접, 기 모으기 3초, 천마 기준 전방위 원형, 밀치기.
// BT 조건: 쿨 20초, DistanceToTarget 400 이하.
// 기획상 흡기공을 쓰면 쿨이 초기화되는데, 쿨이 BT로 옮겨가서 아직 연결되지 않았다.
UCLASS()
class TAEGEUK_API UCheonmaSkill_Gunrimbo : public UCheonmaSkill_Strike
{
	GENERATED_BODY()

public:
	UCheonmaSkill_Gunrimbo();
};

// 천마장: 준비 1초, 원뿔 범위 강타.
// BT 조건: 1페이즈, 쿨 12초, DistanceToTarget 500 이하.
UCLASS()
class TAEGEUK_API UCheonmaSkill_Jang : public UCheonmaSkill_Strike
{
	GENERATED_BODY()

public:
	UCheonmaSkill_Jang();
};

// 천마검: 준비 1초, 넓은 범위로 검기.
// BT 조건: 2페이즈, 쿨 12초, DistanceToTarget 1500 이하.
// 지금은 넓은 부채꼴 즉시 판정이다. 날아가는 검기가 필요하면 투사체로 바꾼다.
UCLASS()
class TAEGEUK_API UCheonmaSkill_Geom : public UCheonmaSkill_Strike
{
	GENERATED_BODY()

public:
	UCheonmaSkill_Geom();
};
