#pragma once

#include "CoreMinimal.h"
#include "Boss/Cheonma/CheonmaSkill.h"
#include "CheonmaSkill_Strike.generated.h"

// 준비시간 뒤 한 번 크게 치는 스킬. 군림보, 천마장이 이 형태다.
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

// 천마군림보: 근접, 기 모으기, 천마 기준 전방위 원형.
// 한 번에 치지 않고, HitRadius를 WaveCount개 고리로 나눠 안쪽부터 차례로 터뜨린다.
// Damage는 고리 하나의 피해량이다. 맞으면 다음 고리 자리로 밀려나 후속타도 맞는다.
// 밀치기는 고리 폭과 간격으로 계산하므로 KnockbackStrength는 쓰지 않는다.
// BT 조건: 쿨 20초, DistanceToTarget 400 이하.
// 기획상 흡기공을 쓰면 쿨이 초기화되는데, 쿨이 BT로 옮겨가서 아직 연결되지 않았다.
UCLASS()
class TAEGEUK_API UCheonmaSkill_Gunrimbo : public UCheonmaSkill_Strike
{
	GENERATED_BODY()

public:
	UCheonmaSkill_Gunrimbo();

protected:
	virtual void OnActivated() override;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Gunrimbo", meta = (ClampMin = "1"))
	int32 WaveCount = 3;

	// 고리 사이 간격(초). 플레이어의 피격 무적(0.5초)보다 짧으면 후속타 피해가 막힌다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Gunrimbo")
	float WaveInterval = 0.6f;

	// 맞은 플레이어를 다음 고리 자리로 밀어낸다. 끄면 제자리에서 한 번만 맞는다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Gunrimbo")
	bool bPushToNextWave = true;

private:
	void DoWave(int32 WaveIndex);
	void PushOutward(AActor* Victim, float Distance) const;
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
