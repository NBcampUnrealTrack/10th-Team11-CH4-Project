#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "TGItemData.generated.h"

class UTexture2D;

/** 아이템 종류 */
UENUM(BlueprintType)
enum class ETGItemType : uint8
{
	Potion UMETA(DisplayName = "환약"),
	Equipment UMETA(DisplayName = "장비"),
	Manual UMETA(DisplayName = "비급")
};

/** 장비 부위 (환약은 None) */
UENUM(BlueprintType)
enum class ETGEquipSlot : uint8
{
	None UMETA(DisplayName = "없음"),
	Bracer UMETA(DisplayName = "팔목보호대"),
	Ring UMETA(DisplayName = "반지"),
	Necklace UMETA(DisplayName = "목걸이")
};

/** 장비 세트, 받는 순서(차수)대로 (환약은 None) */
UENUM(BlueprintType)
enum class ETGEquipSet : uint8
{
	None UMETA(DisplayName = "없음"),
	DawnMist UMETA(DisplayName = "새벽안개"),
	MoonHalo UMETA(DisplayName = "달무리"),
	DarkCloud UMETA(DisplayName = "먹구름")
};

/**
 * 아이템 한 개의 데이터 (DT_Item의 행)
 * 행 이름이 아이템 ID
 * 효과 적용은 이 값을 읽는 쪽(장비 · 환약 담당)에서 함
 */
USTRUCT(BlueprintType)
struct TAEGEUK_API FTGItemData : public FTableRowBase
{
	GENERATED_BODY()

	/** 화면에 보이는 이름 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	FText DisplayName;

	/** 환약 · 장비 · 비급 구분 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	ETGItemType ItemType = ETGItemType::Equipment;

	/** 장착 부위 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	ETGEquipSlot EquipSlot = ETGEquipSlot::None;

	/** 속한 세트 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	ETGEquipSet EquipSet = ETGEquipSet::None;

	/** 장비 창 · 보상 창 · 획득 기록 아이콘 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	TSoftObjectPtr<UTexture2D> Icon;

	/** 장착하면 오르는 최대 체력 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	float BonusHealth = 0.0f;

	/** 장착하면 오르는 최대 스태미나 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	float BonusStamina = 0.0f;

	/** 장착하면 오르는 공격력 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	float BonusAttack = 0.0f;

	/** 환약: 주우면 회복하는 양 (최대 체력 대비, 0.12 = 12%) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	float HealFraction = 0.0f;

	/** 환약: 몬스터를 처치했을 때 떨어뜨릴 확률 (0.15 = 15%) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	float DropChance = 0.0f;

	/** 환약: 이 거리 안에 들어가면 자동으로 주움 (uu, 150 = 1.5m) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	float PickupRadius = 0.0f;

	/** 비급: 얻으면 바로 받는 경험치 (상자에서 얻음) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	int32 ExpAmount = 0;
};

/**
 * 세트 효과 데이터 (DT_SetBonus의 행, 행 이름 = 세트 이름)
 * 세 부위를 같은 세트로 맞췄을 때만 적용
 * 배율 기본값 1, 감소 기본값 0이라 효과가 없는 항목은 그대로 곱하거나 빼도 됨
 */
USTRUCT(BlueprintType)
struct TAEGEUK_API FTGSetBonusData : public FTableRowBase
{
	GENERATED_BODY()

	/** 세트 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	ETGEquipSet Set = ETGEquipSet::None;

	/** 화면에 보이는 세트 이름 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	FText DisplayName;

	/** 받는 순서 (1차 ~ 3차) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	int32 Tier = 0;

	/** 받는 때 (장비 창 「다음에 받을 것」에 보임) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	FText AcquireCondition;

	/** 세트 효과 설명 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	FText EffectText;

	/** 호리병 회복량 배율 (1.1 = +10%) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	float GourdHealMultiplier = 1.0f;

	/** 호리병 쿨타임 감소 (초) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	float GourdCooldownReduction = 0.0f;

	/** 기 게이지 충전량 배율 (1.15 = +15%) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Data")
	float QiGainMultiplier = 1.0f;
};
