#include "UI/TGSessionSubsystem.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformTime.h"
#include "Misc/ConfigCacheIni.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "TGGameInstance.h"

namespace TGVolume
{
	// 게임 사용자 설정 파일에 저장
	const TCHAR* Section = TEXT("TaeGeuk.Audio");
	const TCHAR* Keys[] = { TEXT("Master"), TEXT("Effects"), TEXT("Music"), TEXT("Ambience") };
	const TCHAR* MixPath = TEXT("/Game/Taegeuk/Audio/Settings/MIX_Volume.MIX_Volume");
	const TCHAR* MusicClassPath = TEXT("/Game/Taegeuk/Audio/Settings/SCL_Music.SCL_Music");
	const TCHAR* AmbienceClassPath = TEXT("/Game/Taegeuk/Audio/Settings/SCL_Ambience.SCL_Ambience");
}

namespace TGScreen
{
	// 저장된 해상도가 모니터보다 크면(창 모드는 모니터와 같아도) 화면이 잘린 채 시작하므로 모니터에 맞춰 되돌림
	void FitSavedResolutionToMonitor()
	{
		UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		if (GIsEditor || !Settings)
		{
			return;
		}
		const FIntPoint Desktop = Settings->GetDesktopResolution();
		const FIntPoint Current = Settings->GetScreenResolution();
		const EWindowMode::Type Mode = Settings->GetFullscreenMode();
		const bool bTooLarge = Mode == EWindowMode::Windowed
			? (Current.X >= Desktop.X || Current.Y >= Desktop.Y)
			: (Current.X > Desktop.X || Current.Y > Desktop.Y);
		if (Desktop.X <= 0 || Desktop.Y <= 0 || Mode == EWindowMode::WindowedFullscreen || !bTooLarge)
		{
			return;
		}
		UE_LOG(LogTemp, Warning, TEXT("저장된 해상도 %dx%d가 모니터 %dx%d보다 커서 테두리 없는 창으로 되돌림"), Current.X, Current.Y, Desktop.X, Desktop.Y);
		Settings->SetFullscreenMode(EWindowMode::WindowedFullscreen);
		Settings->SetScreenResolution(Desktop);
		Settings->ApplyResolutionSettings(false);
		Settings->SaveSettings();
	}
}

void UTGSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	StartSeconds = FPlatformTime::Seconds();
	TGScreen::FitSavedResolutionToMonitor();
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Volumes); ++Index)
	{
		float Saved = 1.f;
		if (GConfig && GConfig->GetFloat(TGVolume::Section, TGVolume::Keys[Index], Saved, GGameUserSettingsIni))
		{
			Volumes[Index] = FMath::Clamp(Saved, 0.f, 1.f);
		}
	}
	ApplyVolumes();
}

float UTGSessionSubsystem::GetPlayTimeSeconds() const
{
	return static_cast<float>(FPlatformTime::Seconds() - StartSeconds);
}

void UTGSessionSubsystem::RestartPlayClock()
{
	StartSeconds = FPlatformTime::Seconds();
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

void UTGSessionSubsystem::ResetForNewGame()
{
	ResetRecord();
	UGameInstance* GameInstance = GetGameInstance();
	if (UTGSpawnHistory* History = GameInstance ? GameInstance->GetSubsystem<UTGSpawnHistory>() : nullptr)
	{
		History->ResetProgress();
	}
	if (UTGGameInstance* TGGameInstance = Cast<UTGGameInstance>(GameInstance))
	{
		TGGameInstance->DebugSetLevel(0);
	}
}

void UTGSessionSubsystem::SetVolume(ETGVolume Kind, float Volume)
{
	const int32 Index = static_cast<int32>(Kind);
	if (Index < 0 || Index >= UE_ARRAY_COUNT(Volumes))
	{
		return;
	}
	Volumes[Index] = FMath::Clamp(Volume, 0.f, 1.f);
	if (GConfig)
	{
		GConfig->SetFloat(TGVolume::Section, TGVolume::Keys[Index], Volumes[Index], GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	ApplyVolumes();
}

float UTGSessionSubsystem::GetVolume(ETGVolume Kind) const
{
	const int32 Index = static_cast<int32>(Kind);
	return Index >= 0 && Index < UE_ARRAY_COUNT(Volumes) ? Volumes[Index] : 1.f;
}

void UTGSessionSubsystem::ApplyVolumes()
{
	// 게임 화면이 쓰는 장치에 검: 에디터 플레이는 게임용 오디오 장치를 따로 만들어서 주 장치에 걸면 아무 소리에도 안 닿음
	FAudioDeviceHandle Device;
	if (const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		Device = World->GetAudioDevice();
	}
	if (!Device && GEngine)
	{
		Device = GEngine->GetMainAudioDevice();
	}
	if (!Device)
	{
		return;
	}
	// 전체는 장치 전체 크기
	Device->SetTransientPrimaryVolume(Volumes[static_cast<int32>(ETGVolume::Master)]);

	// 효과음은 기본 소리 분류(배경음 · 환경음을 뺀 모든 소리), 배경음 · 환경음은 사운드 서브시스템이 트는 소리의 분류
	if (!VolumeMix)
	{
		VolumeMix = LoadObject<USoundMix>(nullptr, TGVolume::MixPath);
	}
	if (!VolumeMix)
	{
		return;
	}
	USoundClass* EffectsClass = Cast<USoundClass>(GetDefault<UAudioSettings>()->DefaultSoundClassName.TryLoad());
	USoundClass* MusicClass = LoadObject<USoundClass>(nullptr, TGVolume::MusicClassPath);
	USoundClass* AmbienceClass = LoadObject<USoundClass>(nullptr, TGVolume::AmbienceClassPath);
	const TPair<USoundClass*, ETGVolume> Targets[] = { { EffectsClass, ETGVolume::Effects }, { MusicClass, ETGVolume::Music }, { AmbienceClass, ETGVolume::Ambience } };
	for (const TPair<USoundClass*, ETGVolume>& Target : Targets)
	{
		if (Target.Key)
		{
			Device->SetSoundMixClassOverride(VolumeMix, Target.Key, Volumes[static_cast<int32>(Target.Value)], 1.f, 0.f, true);
		}
	}
	// 맵마다 다시 걸어도 한 번만 걸리게 뺐다가 다시 넣음
	Device->PopSoundMixModifier(VolumeMix);
	Device->PushSoundMixModifier(VolumeMix);
	UE_LOG(LogTemp, Verbose, TEXT("음량 적용: 장치 %u, 주 장치 %u (전체 %.2f · 효과음 %.2f · 배경음 %.2f · 환경음 %.2f)"), Device.GetDeviceID(),
		GEngine ? GEngine->GetMainAudioDeviceID() : 0u, Volumes[0], Volumes[1], Volumes[2], Volumes[3]);
}

void UTGSessionSubsystem::SetMasterVolume(float Volume)
{
	SetVolume(ETGVolume::Master, Volume);
}

float UTGSessionSubsystem::GetMasterVolume() const
{
	return GetVolume(ETGVolume::Master);
}

void UTGSessionSubsystem::SetShowDamageNumbers(bool bShow)
{
	bShowDamageNumbers = bShow;
}

bool UTGSessionSubsystem::GetShowDamageNumbers() const
{
	return bShowDamageNumbers;
}
