// Fill out your copyright notice in the Description page of Project Settings.


#include "Component/TGEquipmentComponent.h"
#include "Engine/DataTable.h"

// Sets default values for this component's properties
UTGEquipmentComponent::UTGEquipmentComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = false;

	// ...
}
bool UTGEquipmentComponent::Equip(FName ItemID)
{
	if (!ItemTable) return false;

	const FTGItemData* Item = ItemTable->FindRow<FTGItemData>(ItemID, TEXT("Equip"));
	if (!Item || Item->ItemType != ETGItemType::Equipment || Item->EquipSlot == ETGEquipSlot::None) return false; // 장비가 아님 or 부위가 미지정 -> 반려
	if (EquippedItems.FindRef(Item->EquipSlot) == ItemID) return true; // 이미 장착 중 

	EquippedItems.Add(Item->EquipSlot, ItemID);
	RecalcBonus();
	return true;
}

void UTGEquipmentComponent::Unequip(ETGEquipSlot Slot)
{
	if (EquippedItems.Remove(Slot) > 0)
	{
		RecalcBonus();
	}
}
void UTGEquipmentComponent::RecalcBonus()
{

	TotalBonusHealth = 0.f;
	TotalBonusAttack = 0.f;
	TotalBonusStamina = 0.f;
	ActiveSet = ETGEquipSet::None;
	ActiveSetBonus = FTGSetBonusData();
	ETGEquipSet NowSet = ETGEquipSet::None;
	int32 SetCount = 0;
	if (!ItemTable) { OnEquipmentChanged.Broadcast(); return; }
	for (const TPair<ETGEquipSlot, FName>& Pair : EquippedItems)
	{
		const FTGItemData* Item = ItemTable->FindRow<FTGItemData>(Pair.Value, TEXT("RecalcBonus"));
		if (!Item) continue;
		TotalBonusHealth += Item->BonusHealth;
		TotalBonusAttack += Item->BonusAttack;
		TotalBonusStamina += Item->BonusStamina;

		if (SetCount == 0) {
			NowSet = Item->EquipSet;
		}
		if (Item->EquipSet == NowSet)
		{
			SetCount++;
		}
	}
	if (SetCount == NumEquipSlots && NowSet != ETGEquipSet::None && SetBonusTable)
	{
		SetBonusTable->ForeachRow<FTGSetBonusData>(TEXT("RecalcBonus"),
			[this, NowSet](const FName& RowName, const FTGSetBonusData& Row)
			{
				if (Row.Set == NowSet)
				{
					ActiveSet = NowSet;
					ActiveSetBonus = Row;
				}
			});
	}
	OnEquipmentChanged.Broadcast();
}
