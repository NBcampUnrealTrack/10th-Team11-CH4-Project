#pragma once

// 장비 창 · 획득 판이 DT_Item · DT_SetBonus에서 세트와 부위 정보를 찾는 도우미

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "UI/TGItemData.h"

#define LOCTEXT_NAMESPACE "TGItemUI"

/**
 * 세트 한 벌 (DT_SetBonus 한 행)
 */
struct FTGSetInfo
{
	ETGEquipSet Set = ETGEquipSet::None;
	int32 Tier = 0;
	FText Name;
	FText Condition;
	FText Effect;
};

/**
 * 장비 한 부위 (DT_Item 한 행)
 */
struct FTGPartInfo
{
	FName ItemID;
	FText Name;
	TSoftObjectPtr<UTexture2D> Icon;
	ETGEquipSlot Slot = ETGEquipSlot::None;
	ETGEquipSet Set = ETGEquipSet::None;
	float Stat = 0.f;
};

namespace TGItemUI
{
	inline const TCHAR* ItemTablePath = TEXT("/Game/Taegeuk/Items/Data/DT_Item.DT_Item");
	inline const TCHAR* SetTablePath = TEXT("/Game/Taegeuk/Items/Data/DT_SetBonus.DT_SetBonus");

	/** 장비 창 탭 · 획득 판 줄 순서 */
	inline const ETGEquipSlot Slots[3] = { ETGEquipSlot::Bracer, ETGEquipSlot::Ring, ETGEquipSlot::Necklace };

	inline UDataTable* ItemTable()
	{
		return LoadObject<UDataTable>(nullptr, ItemTablePath);
	}

	inline UDataTable* SetTable()
	{
		return LoadObject<UDataTable>(nullptr, SetTablePath);
	}

	inline FText SlotName(ETGEquipSlot Slot)
	{
		switch (Slot)
		{
		case ETGEquipSlot::Bracer: return LOCTEXT("Bracer", "팔목보호대");
		case ETGEquipSlot::Ring: return LOCTEXT("Ring", "반지");
		case ETGEquipSlot::Necklace: return LOCTEXT("Necklace", "목걸이");
		default: return FText::GetEmpty();
		}
	}

	/** 부위가 올리는 능력치 이름 */
	inline FText StatName(ETGEquipSlot Slot)
	{
		switch (Slot)
		{
		case ETGEquipSlot::Bracer: return LOCTEXT("Health", "체력");
		case ETGEquipSlot::Ring: return LOCTEXT("Stamina", "스태미나");
		case ETGEquipSlot::Necklace: return LOCTEXT("Attack", "공격력");
		default: return FText::GetEmpty();
		}
	}

	inline float StatOf(const FTGItemData& Item)
	{
		switch (Item.EquipSlot)
		{
		case ETGEquipSlot::Bracer: return Item.BonusHealth;
		case ETGEquipSlot::Ring: return Item.BonusStamina;
		case ETGEquipSlot::Necklace: return Item.BonusAttack;
		default: return 0.f;
		}
	}

	/** 증가량 표시 글자 (예: '+20') */
	inline FText Plus(float Value)
	{
		return FText::FromString(FString::Printf(TEXT("+%d"), FMath::RoundToInt(Value)));
	}

	/** 능력치 한 줄 글자 (예: '체력 +20') */
	inline FText StatText(ETGEquipSlot Slot, float Value)
	{
		return FText::Format(LOCTEXT("StatLine", "{0} {1}"), StatName(Slot), Plus(Value));
	}

	/** 세트 차수 글자 (예: '2차') */
	inline FText TierText(int32 Tier)
	{
		return FText::Format(LOCTEXT("Tier", "{0}차"), FText::AsNumber(Tier));
	}

	inline void ToPart(const FName& RowName, const FTGItemData& Row, FTGPartInfo& Out)
	{
		Out.ItemID = RowName;
		Out.Name = Row.DisplayName;
		Out.Icon = Row.Icon;
		Out.Slot = Row.EquipSlot;
		Out.Set = Row.EquipSet;
		Out.Stat = StatOf(Row);
	}

	/** 모든 세트를 차수 순서로 정렬해 돌려줌 */
	inline TArray<FTGSetInfo> GetSets()
	{
		TArray<FTGSetInfo> Sets;
		if (UDataTable* Table = SetTable())
		{
			Table->ForeachRow<FTGSetBonusData>(TEXT("TGItemUI"), [&Sets](const FName&, const FTGSetBonusData& Row)
			{
				FTGSetInfo& Info = Sets.AddDefaulted_GetRef();
				Info.Set = Row.Set;
				Info.Tier = Row.Tier;
				Info.Name = Row.DisplayName;
				Info.Condition = Row.AcquireCondition;
				Info.Effect = Row.EffectText;
			});
		}
		Sets.Sort([](const FTGSetInfo& A, const FTGSetInfo& B)
		{
			return A.Tier < B.Tier;
		});
		return Sets;
	}

	inline bool FindSet(ETGEquipSet Set, FTGSetInfo& Out)
	{
		for (const FTGSetInfo& Info : GetSets())
		{
			if (Info.Set == Set)
			{
				Out = Info;
				return true;
			}
		}
		return false;
	}

	/** 세트에서 해당 부위의 장비를 찾음 */
	inline bool FindPart(ETGEquipSet Set, ETGEquipSlot Slot, FTGPartInfo& Out)
	{
		bool bFound = false;
		if (UDataTable* Table = ItemTable())
		{
			Table->ForeachRow<FTGItemData>(TEXT("TGItemUI"), [&](const FName& RowName, const FTGItemData& Row)
			{
				if (!bFound && Row.ItemType == ETGItemType::Equipment && Row.EquipSet == Set && Row.EquipSlot == Slot)
				{
					ToPart(RowName, Row, Out);
					bFound = true;
				}
			});
		}
		return bFound;
	}

	/** 아이템 ID로 장비 정보를 찾음 */
	inline bool FindItem(const FName& ItemID, FTGPartInfo& Out)
	{
		UDataTable* Table = ItemTable();
		const FTGItemData* Row = Table && !ItemID.IsNone() ? Table->FindRow<FTGItemData>(ItemID, TEXT("TGItemUI"), false) : nullptr;
		if (!Row)
		{
			return false;
		}
		ToPart(ItemID, *Row, Out);
		return true;
	}
}

#undef LOCTEXT_NAMESPACE
