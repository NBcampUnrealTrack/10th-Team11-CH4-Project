// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UI/TGItemData.h"
#include "TGEquipmentComponent.generated.h"

class UDataTable;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnEquipChanged);

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class TAEGEUK_API UTGEquipmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UTGEquipmentComponent();
	static constexpr int32 NumEquipSlots = 3;

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	bool Equip(FName ItemID);
	
	UFUNCTION(BlueprintCallable, Category = "Equipment")
	void Unequip(ETGEquipSlot Slot);

	UFUNCTION(BlueprintPure, Category = "Equipment")
	FName GetEquipGear(ETGEquipSlot Slot) const { return EquippedItems.FindRef(Slot); }

	//Stat Bonus
	UFUNCTION(BlueprintPure, Category = "Equipment")
	float GetBonusHealth() const { return TotalBonusHealth;	}
	UFUNCTION(BlueprintPure, Category = "Equipment")
	float GetBonusStamina() const { return TotalBonusStamina; }
	UFUNCTION(BlueprintPure, Category = "Equipment")
	float GetBonusAttack() const { return TotalBonusAttack; }

	UFUNCTION(BlueprintPure, Category = "Equipment|Set")
	ETGEquipSet GetActiveSet() const { return ActiveSet; }

	// 세트 없으면 1
	UFUNCTION(BlueprintPure, Category = "Equipment|Set")
	float GetGourdHealMultiplier() const { return ActiveSetBonus.GourdHealMultiplier; }

	// 세트 없으면 0
	UFUNCTION(BlueprintPure, Category = "Equipment|Set")
	float GetGourdCooldownReduction() const { return ActiveSetBonus.GourdCooldownReduction; }

	// 세트 없으면 1
	UFUNCTION(BlueprintPure, Category = "Equipment|Set")
	float GetQiGainMultiplier() const { return ActiveSetBonus.QiGainMultiplier; }

	UPROPERTY(BlueprintAssignable, Category = "Equipment")
	FOnEquipChanged OnEquipmentChanged;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Equipment|Data")
	TObjectPtr<UDataTable> ItemTable;
	UPROPERTY(EditDefaultsOnly, Category = "Equipment|Data")
	TObjectPtr<UDataTable> SetBonusTable;

private:
	void RecalcBonus();

	UPROPERTY(VisibleInstanceOnly, Category = "Equipment")
	TMap<ETGEquipSlot, FName> EquippedItems;

	float TotalBonusHealth = 0.f;
	float TotalBonusStamina = 0.f;
	float TotalBonusAttack = 0.f;

	ETGEquipSet ActiveSet = ETGEquipSet::None;

	FTGSetBonusData ActiveSetBonus;
};
