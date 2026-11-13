#include "UI/TGSessionSubsystem.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "HAL/PlatformTime.h"

void UTGSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	StartSeconds = FPlatformTime::Seconds();
}

float UTGSessionSubsystem::GetPlayTimeSeconds() const
{
	return static_cast<float>(FPlatformTime::Seconds() - StartSeconds);
}

void UTGSessionSubsystem::AddKill()
{
	++Kills;
}

void UTGSessionSubsystem::AddAwakening()
{
	++Awakenings;
}

void UTGSessionSubsystem::AddDeath()
{
	++Deaths;
}

int32 UTGSessionSubsystem::GetKills() const
{
	return Kills;
}

int32 UTGSessionSubsystem::GetAwakenings() const
{
	return Awakenings;
}

int32 UTGSessionSubsystem::GetDeaths() const
{
	return Deaths;
}

void UTGSessionSubsystem::AddOwnedItems(const TArray<FName>& ItemIDs)
{
	for (const FName& ItemID : ItemIDs)
	{
		if (!ItemID.IsNone())
		{
			OwnedItems.Add(ItemID);
		}
	}
}

bool UTGSessionSubsystem::IsItemOwned(FName ItemID) const
{
	return OwnedItems.Contains(ItemID);
}

TArray<FName> UTGSessionSubsystem::GetOwnedItems() const
{
	return OwnedItems.Array();
}

void UTGSessionSubsystem::SetCarriedGear(const TArray<FName>& ItemIDs)
{
	CarriedGear.Reset();
	for (const FName& ItemID : ItemIDs)
	{
		if (!ItemID.IsNone())
		{
			CarriedGear.Add(ItemID);
		}
	}
}

bool UTGSessionSubsystem::HasCarriedGear() const
{
	return CarriedGear.Num() > 0;
}

TArray<FName> UTGSessionSubsystem::TakeCarriedGear()
{
	TArray<FName> Gear = MoveTemp(CarriedGear);
	CarriedGear.Reset();
	return Gear;
}

void UTGSessionSubsystem::SetCarriedQi(float Qi)
{
	CarriedQi = FMath::Max(Qi, 0.f);
}

bool UTGSessionSubsystem::HasCarriedQi() const
{
	return CarriedQi >= 0.f;
}

float UTGSessionSubsystem::TakeCarriedQi()
{
	const float Qi = CarriedQi;
	CarriedQi = -1.f;
	return Qi;
}

void UTGSessionSubsystem::ResetRecord()
{
	OwnedItems.Reset();
	CarriedGear.Reset();
	CarriedQi = -1.f;
	StartSeconds = FPlatformTime::Seconds();
	Kills = 0;
	Awakenings = 0;
	Deaths = 0;
}

void UTGSessionSubsystem::SetMasterVolume(float Volume)
{
	MasterVolume = FMath::Clamp(Volume, 0.f, 1.f);
	// 게임 전체 소리 크기
	if (GEngine)
	{
		if (FAudioDeviceHandle Device = GEngine->GetMainAudioDevice())
		{
			Device->SetTransientPrimaryVolume(MasterVolume);
		}
	}
}

float UTGSessionSubsystem::GetMasterVolume() const
{
	return MasterVolume;
}

void UTGSessionSubsystem::SetShowDamageNumbers(bool bShow)
{
	bShowDamageNumbers = bShow;
}

bool UTGSessionSubsystem::GetShowDamageNumbers() const
{
	return bShowDamageNumbers;
}
