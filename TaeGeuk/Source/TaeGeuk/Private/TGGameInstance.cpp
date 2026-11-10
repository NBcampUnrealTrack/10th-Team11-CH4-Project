// Fill out your copyright notice in the Description page of Project Settings.


#include "TGGameInstance.h"

void UTGGameInstance::Init()
{
	Super::Init();

	CurrentLevel = 0;
	CurrentExp = 0;
}

int32 UTGGameInstance::GetExpToNextLevel() const
{
	return IsMaxLevel() ? 0 : ExpToNextLevel[CurrentLevel];
}
int32 UTGGameInstance::GetCurrentLevelStartExp() const
{
	return CurrentLevel <= 0 ? 0 : ExpToNextLevel[CurrentLevel - 1];
}

int32 UTGGameInstance::GetSkillUnlockLevel(ETGSkillSlot SkillSlot) const
{
	const int32 Index = static_cast<int32>(SkillSlot);

	// 데이터 없으면 잠금처리
	return SkillUnlockLevels.IsValidIndex(Index) ? SkillUnlockLevels[Index] : MAX_int32;
}
float UTGGameInstance::GetLevelProgress() const
{
	if (IsMaxLevel())
	{
		return 1.f;
	}

	const int32 StartExp = GetCurrentLevelStartExp();
	const int32 EndExp = GetExpToNextLevel();
	return EndExp > StartExp ? static_cast<float>(CurrentExp - StartExp) / static_cast<float>(EndExp - StartExp) : 0.f;
}
void UTGGameInstance::AddExp(int32 Amount)
{
	if (Amount <= 0 || IsMaxLevel()) return;

	const int32 Level = CurrentLevel;
	CurrentExp += Amount;

	while (!IsMaxLevel() && CurrentExp >= GetExpToNextLevel())
	{
		CurrentLevel++;
	}

	OnExpChanged.Broadcast(CurrentExp);

	if (CurrentLevel != Level)
	{
		BroadcastLevelChanged(Level);
	}
}
void UTGGameInstance::BroadcastLevelChanged(int32 Level)
{
	OnLevelUp.Broadcast(CurrentLevel);

	const int32 NumSlots = FMath::Min(SkillUnlockLevels.Num(), static_cast<int32>(ETGSkillSlot::MAX));
	for (int32 Index = 0; Index < NumSlots; ++Index)
	{
		const int32 UnlockLevel = SkillUnlockLevels[Index];
		if (UnlockLevel > Level && UnlockLevel <= CurrentLevel)
		{
			OnSkillUnlocked.Broadcast(static_cast<ETGSkillSlot>(Index));
		}
	}
}


// 디버그용 함수
void UTGGameInstance::DebugAddExp(int32 Amount)
{
	UE_LOG(LogTemp, Warning, TEXT("[DebugAddExp] 호출됨! Amount=%d"), Amount);

	AddExp(Amount);

	UE_LOG(LogTemp, Warning, TEXT("[DebugAddExp] Level=%d, Exp=%d"),
		CurrentLevel, CurrentExp);
}

void UTGGameInstance::DebugSetLevel(int32 Level)
{
	Level = FMath::Clamp(Level, 0, GetMaxLevel());
	const int32 NowLevel = CurrentLevel;
	if (NowLevel == Level) return;

	const int32 OldLevel = CurrentLevel;
	CurrentExp = (Level <= 0) ? 0 : ExpToNextLevel[Level - 1];
	CurrentLevel = Level;


	OnExpChanged.Broadcast(CurrentExp);
	BroadcastLevelChanged(OldLevel);
}
