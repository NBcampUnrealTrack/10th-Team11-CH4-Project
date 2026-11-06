// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "TGGameInstance.generated.h"

UENUM(BlueprintType)
enum class ETGSkillSlot : uint8
{
	Q,
	E,
	R,
	MAX UMETA(Hidden)
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnExpChanged, int32, CurrentExp);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLevelUp, int32, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSkillUnlocked, ETGSkillSlot, SkillSocket);
/**
 * 
 */
UCLASS()
class TAEGEUK_API UTGGameInstance : public UGameInstance
{
	GENERATED_BODY()
	
#pragma region Level
public:
	virtual void Init() override;

	UFUNCTION(BlueprintCallable, Category = "Level")
	void AddExp(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Level")
	int32 GetLevel() const { return CurrentLevel; }

	UFUNCTION(BlueprintCallable, Category = "Level")
	int32 GetMaxLevel() const { return ExpToNextLevel.Num(); }

	UFUNCTION(BlueprintCallable, Category = "Level")
	int32 GetCurrentExp() const { return CurrentExp; }

	UFUNCTION(BlueprintCallable, Category = "Level")
	int32 GetExpToNextLevel()const;

	// 경험치 UI 표시를 위해 계산용
	UFUNCTION(BlueprintPure, Category = "Level")
	int32 GetCurrentLevelStartExp() const;

	// 경험치 UI 표시용 
	UFUNCTION(BlueprintPure, Category = "Level")
	float GetLevelProgress() const;

	UFUNCTION(BlueprintCallable, Category = "Level")
	bool IsMaxLevel() const { return CurrentLevel >= GetMaxLevel(); }

	UFUNCTION(BlueprintPure, Category = "Level|Skill")
	int32 GetSkillUnlockLevel(ETGSkillSlot SkillSlot) const;

	UFUNCTION(BlueprintPure, Category = "Level|Skill")
	bool IsSkillUnlocked(ETGSkillSlot SkillSlot) const { return CurrentLevel >= GetSkillUnlockLevel(SkillSlot); }

	UPROPERTY(BlueprintAssignable, Category = "Level")
	FOnExpChanged OnExpChanged;

	UPROPERTY(BlueprintAssignable, Category = "Level")
	FOnLevelUp OnLevelUp;

	UPROPERTY(BlueprintAssignable, Category = "Level|Skill")
	FOnSkillUnlocked OnSkillUnlocked;


	// --- 개발용 콘솔 명령 (~ 키 → TGAddExp 500) ---
	UFUNCTION(Exec)
	void DebugAddExp(int32 Amount);

	UFUNCTION(Exec)
	void DebugSetLevel(int32 Level);
	// --- 
protected:
	UPROPERTY(EditDefaultsOnly, Category = "Level|Data")
	TArray<int32> ExpToNextLevel = { 100, 250, 450, 700, 1000, 1350, 1750, 2200, 2700, 3250 };

	UPROPERTY(EditDefaultsOnly, Category = "Level|Data")
	TArray<int32> SkillUnlockLevels = { 0, 5, 10 };

private:
	void BroadcastLevelChanged(int32 Level);

	int32 CurrentLevel = 0;
	int32 CurrentExp = 0;
#pragma endregion
};
