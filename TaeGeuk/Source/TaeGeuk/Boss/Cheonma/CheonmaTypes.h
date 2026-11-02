#pragma once

#include "CoreMinimal.h"
#include "GameFramework/DamageType.h"
#include "CheonmaTypes.generated.h"

// 천마 보스의 스킬 목록. BT 태스크와 스킬 컴포넌트가 이 값으로 스킬을 찾는다.
UENUM(BlueprintType)
enum class ECheonmaSkill : uint8
{
	None,
	Gunrimbo,		// 천마군림보
	Heupgigong,		// 천마흡기공
	Ganggi,			// 천마강기
	DeathBeam,		// 천마데스빔
	Singong,		// 천마신공
	Jang,			// 천마장
	Geom,			// 천마검
	SincheonJingi	// 천마신천진기흡기공
};

// 맞으면 넘어지는 공격의 피해 타입. 플레이어 TakeDamage에서 이 타입이면 넘어짐 처리를 한다.
UCLASS()
class TAEGEUK_API UCheonmaDamageType_Knockdown : public UDamageType
{
	GENERATED_BODY()
};
