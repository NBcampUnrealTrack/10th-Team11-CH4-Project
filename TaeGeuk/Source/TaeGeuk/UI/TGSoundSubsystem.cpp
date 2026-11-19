#include "UI/TGSoundSubsystem.h"
#include "CheonmaHealthComponent.h"
#include "Enemy/EnemyCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Sound/SoundClass.h"
#include "UI/TGSessionSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogTGSound, Log, All);

namespace TGSound
{
	// 사운드 주소
	const TCHAR* AudioRoot = TEXT("/Game/Taegeuk/Audio");
	const TCHAR* MusicClassPath = TEXT("/Game/Taegeuk/Audio/Settings/SC_Music.SC_Music");
	const TCHAR* AmbienceClassPath = TEXT("/Game/Taegeuk/Audio/Settings/SC_Ambience.SC_Ambience");

	// 서브시스템이 트는 소리 (Count 0 = 번호 없는 한 개, N = _01~_N 변형, DebounceSeconds 안에 다시 부르면 건너뜀)
	struct FCueDef
	{
		const TCHAR* Folder;
		const TCHAR* Name;
		int32 Count;
		float DebounceSeconds;
	};
	const FCueDef CueDefs[] = {
		{ TEXT("Player/Body"), TEXT("SW_Body_Hurt"), 3, 0.f },
		{ TEXT("Player/Body"), TEXT("SW_Body_Fall"), 0, 0.f },
		{ TEXT("UI/State"), TEXT("SW_State_QiFull"), 0, 3.f },
		{ TEXT("UI/State"), TEXT("SW_State_GemUp"), 0, 0.08f },
		{ TEXT("UI/State"), TEXT("SW_State_AwakeEnd"), 0, 0.f },
		{ TEXT("UI/State"), TEXT("SW_State_PotionReady"), 0, 0.f },
		{ TEXT("UI/State"), TEXT("SW_State_LevelUp"), 0, 0.f },
		{ TEXT("UI/State"), TEXT("SW_State_Unlock"), 0, 0.f },
		{ TEXT("UI/State"), TEXT("SW_State_QuestDone"), 0, 0.f },
		{ TEXT("UI/State"), TEXT("SW_State_PracticeOK"), 0, 0.f },
		{ TEXT("UI/State"), TEXT("SW_State_Death"), 0, 0.f },
		{ TEXT("UI"), TEXT("SW_UI_Notice_01"), 0, 0.f },
		{ TEXT("UI"), TEXT("SW_UI_Notice_02"), 0, 0.f },
		{ TEXT("UI"), TEXT("SW_UI_DialogNext"), 3, 0.1f },
		{ TEXT("UI"), TEXT("SW_UI_WindowOpen_01"), 0, 0.f },
		{ TEXT("UI"), TEXT("SW_UI_WindowOpen_02"), 0, 0.f },
		{ TEXT("UI"), TEXT("SW_UI_Hover"), 2, 0.065f },
		{ TEXT("UI"), TEXT("SW_UI_Select"), 2, 0.1f },
		{ TEXT("UI"), TEXT("SW_UI_Equip"), 2, 0.f },
		{ TEXT("UI"), TEXT("SW_UI_SetComplete"), 0, 0.f },
		{ TEXT("UI"), TEXT("SW_UI_Pickup"), 2, 0.1f },
		{ TEXT("UI"), TEXT("SW_UI_PotionDrop"), 0, 0.f },
		{ TEXT("UI"), TEXT("SW_UI_Clear"), 0, 0.f },
		{ TEXT("Enemy"), TEXT("SW_Enemy_Die"), 3, 0.f },
		{ TEXT("Boss"), TEXT("SW_Boss_Die"), 0, 0.f },
		{ TEXT("Boss"), TEXT("SW_Boss_Gyoju_Phase2"), 0, 0.f },
		{ TEXT("Player/Combat"), TEXT("SW_Sword_HitFlesh"), 4, 0.04f },
		{ TEXT("Player/Combat"), TEXT("SW_Sword_HitHeavy"), 3, 0.06f },
	};
	static_assert(UE_ARRAY_COUNT(CueDefs) == static_cast<int32>(ETGSoundCue::Count), "CueDefs와 ETGSoundCue 순서를 맞출 것");

	// 지역별 BGM·전역 환경음과 기본 음량 dB
	struct FRegionDef
	{
		const TCHAR* Music;
		float MusicDb;
		const TCHAR* Ambience;
		float AmbienceDb;
	};
	const FRegionDef RegionDefs[] = {
		{ nullptr, 0.f, nullptr, 0.f },
		{ TEXT("SW_BGM_Village"), -6.237737f, TEXT("SW_AMB_Village"), -1.f },
		{ TEXT("SW_BGM_Field"), -2.601732f, TEXT("SW_AMB_Field"), -1.f },
		{ TEXT("SW_BGM_Boss_Hobeop"), -5.549108f, TEXT("SW_AMB_Field"), -2.f },
		{ TEXT("SW_BGM_Boss_Gyoju1"), -4.046916f, TEXT("SW_AMB_BossRoom"), -2.f },
		{ TEXT("SW_BGM_Boss_Gyoju2"), -6.044582f, TEXT("SW_AMB_BossRoom"), -2.f },
	};
	static_assert(UE_ARRAY_COUNT(RegionDefs) == static_cast<int32>(ETGSoundRegion::Gyoju2) + 1, "RegionDefs와 ETGSoundRegion 순서를 맞출 것");

	// 배경음 낮춤: BGM dB, 환경음 dB, 낮아지는 시간, 돌아오기 시작(음수는 끌 때까지), 돌아오는 시간
	struct FDuckDef
	{
		float MusicDb;
		float AmbienceDb;
		float AttackSeconds;
		float ReleaseStartSeconds;
		float ReleaseSeconds;
	};
	const FDuckDef DuckDefs[] = {
		{ -6.f, -8.f, 0.035f, 0.55f, 0.9f },
		{ -4.f, -5.f, 0.06f, 0.65f, 0.6f },
		{ -5.5f, -7.f, 0.025f, 0.32f, 0.8f },
		{ -5.f, -7.f, 0.08f, 3.3f, 1.1f },
		{ -4.5f, -7.f, 0.08f, 1.4f, 1.f },
		{ -5.f, -7.f, 0.08f, 3.5f, 1.3f },
		{ -1.5f, -2.f, 0.35f, -1.f, 1.6f },
		{ -2.5f, -4.f, 0.35f, -1.f, 1.8f },
		{ -3.f, -5.f, 0.3f, -1.f, 2.f },
		// 사망 화면 동안
		{ -18.f, -10.f, 1.f, -1.f, 2.f },
		// 대화 동안
		{ -5.f, -3.f, 0.5f, -1.f, 1.2f },
	};
	static_assert(UE_ARRAY_COUNT(DuckDefs) == static_cast<int32>(ETGDuckEvent::Count), "DuckDefs와 ETGDuckEvent 순서를 맞출 것");

	// 전역 환경음 추가 낮춤
	constexpr float AmbienceTrimDb = -5.94f;
	// 지역 바꿀 때 두 곡을 섞는 시간
	constexpr float CrossfadeSeconds = 2.f;
	// 적·천마를 살피는 간격
	constexpr float ScanInterval = 0.1f;
	// 전투 중 배경음을 낮추는 거리
	constexpr float FieldCombatRange = 1500.f;
	constexpr float BossCombatRange = 5000.f;
	// 천마 사망 뒤 BGM 끄는 시간
	constexpr float BossMusicFadeSeconds = 2.2f;

	// 발소리: 흙 · 돌 · 나무는 걷기 · 달리기 공용, 눈은 따로 (음량은 에셋에서 정함)
	struct FStepSetDef
	{
		const TCHAR* Name;
		int32 First;
		int32 Count;
	};
	enum EStepSet : int32
	{
		StepDirt,
		StepStone,
		StepWood,
		StepSnowWalk,
		StepSnowRun,
		StepSetCount
	};
	const FStepSetDef StepSetDefs[] = {
		{ TEXT("SW_Body_Step"), 1, 4 },
		{ TEXT("SW_Body_Step"), 5, 4 },
		{ TEXT("SW_Body_Step_Wood"), 1, 4 },
		{ TEXT("SW_Body_Step_Snow_Walk"), 1, 5 },
		{ TEXT("SW_Body_Step_Snow_Run"), 1, 5 },
	};
	static_assert(UE_ARRAY_COUNT(StepSetDefs) == StepSetCount, "StepSetDefs와 EStepSet 순서를 맞출 것");
	// 이보다 느리면 제자리로 보고 발소리를 내지 않음 (cm/s)
	constexpr float StepMinSpeed = 30.f;
	// 같은 발이 이보다 빨리 다시 울리면 건너뜀 (블렌드스페이스의 걷기 · 조깅이 같이 울릴 때)
	constexpr float StepRepeatSeconds = 0.18f;
	// 전투 중 걷기는 공격 · 패링 소리를 가리지 않게 더 낮춤
	constexpr float StepCombatWalkDb = -2.f;
	// 레벨 업과 해금이 같이 오면 해금을 늦추는 시간
	constexpr float UnlockAfterLevelUpSeconds = 0.6f;

	FString AssetPath(const TCHAR* Folder, const FString& Name)
	{
		return FString::Printf(TEXT("%s/%s/%s.%s"), AudioRoot, Folder, *Name, *Name);
	}

	float DbToLinear(float Db)
	{
		return FMath::Pow(10.f, Db / 20.f);
	}

	// dB 영역 반 코사인 곡선 (0 → 1)
	float HalfCosine(float U)
	{
		return 0.5f * (1.f - FMath::Cos(PI * FMath::Clamp(U, 0.f, 1.f)));
	}

	// BGM 재생 위치 기준 추가 음량: 초 → dB, 점 사이는 dB 영역 반 코사인
	// 목소리마다 자기 재생 위치로 계산 (반복하면 처음부터)
	struct FCurveKey
	{
		float Seconds;
		float Db;
	};
	const FCurveKey VillageCurve[] = {
		{ 0.f, 0.f }, { 48.f, 0.f }, { 60.f, 0.f }, { 66.f, -0.6f }, { 72.f, -1.2f }, { 78.f, -1.2f }, { 84.f, -2.2f }, { 90.f, -2.2f } };
	const FCurveKey FieldCurve[] = {
		{ 0.f, 0.f }, { 39.f, 0.f }, { 40.4f, -8.2f }, { 42.f, -6.f }, { 43.f, -7.f }, { 44.2f, -4.f }, { 48.f, -4.f }, { 52.f, -5.f },
		{ 56.f, -6.f }, { 64.f, -6.f }, { 69.f, -7.f }, { 76.f, -6.f }, { 82.f, -4.5f }, { 88.f, -2.f }, { 94.f, 0.f }, { 120.f, 0.f } };
	const FCurveKey HobeopCurve[] = {
		{ 0.f, 0.f }, { 48.f, 0.f }, { 54.f, -1.f }, { 60.f, -1.2f }, { 69.f, -1.2f }, { 75.f, 0.f }, { 90.f, 0.f } };
	const FCurveKey Gyoju1Curve[] = {
		{ 0.f, 0.f }, { 48.f, 0.f }, { 54.f, -1.5f }, { 60.f, -2.5f }, { 72.f, -2.5f }, { 78.f, -3.f }, { 90.f, -3.5f }, { 96.f, -4.f },
		{ 108.f, -4.f }, { 120.f, -4.f } };
	const FCurveKey Gyoju2Curve[] = {
		{ 0.f, 0.f }, { 48.f, 0.f }, { 54.f, -1.f }, { 60.f, 0.f }, { 90.f, 0.f }, { 102.f, -0.5f }, { 108.f, -1.f }, { 114.f, -1.5f },
		{ 120.f, -1.5f } };

	// 지역별 BGM 곡선과 곡 길이
	struct FMusicDef
	{
		const FCurveKey* Keys;
		int32 NumKeys;
		float Seconds;
	};
	const FMusicDef MusicDefs[] = {
		{ nullptr, 0, 0.f },
		{ VillageCurve, UE_ARRAY_COUNT(VillageCurve), 90.f },
		{ FieldCurve, UE_ARRAY_COUNT(FieldCurve), 120.f },
		{ HobeopCurve, UE_ARRAY_COUNT(HobeopCurve), 90.f },
		{ Gyoju1Curve, UE_ARRAY_COUNT(Gyoju1Curve), 120.f },
		{ Gyoju2Curve, UE_ARRAY_COUNT(Gyoju2Curve), 120.f },
	};
	static_assert(UE_ARRAY_COUNT(MusicDefs) == UE_ARRAY_COUNT(RegionDefs), "MusicDefs와 RegionDefs 순서를 맞출 것");

	// BGM 반복: 곡 끝 2초 전에 같은 곡을 처음부터 새로 틀어 2초 동안 겹침 (BGM 파일 자체 반복은 끔)
	constexpr float MusicLoopOverlapSeconds = 2.f;

	float EvalCurve(const FMusicDef& Def, float Cursor)
	{
		if (!Def.Keys || Def.NumKeys <= 0)
		{
			return 0.f;
		}
		if (Cursor <= Def.Keys[0].Seconds)
		{
			return Def.Keys[0].Db;
		}
		for (int32 Index = 1; Index < Def.NumKeys; ++Index)
		{
			const FCurveKey& A = Def.Keys[Index - 1];
			const FCurveKey& B = Def.Keys[Index];
			if (Cursor <= B.Seconds)
			{
				const float U = B.Seconds > A.Seconds ? (Cursor - A.Seconds) / (B.Seconds - A.Seconds) : 1.f;
				return FMath::Lerp(A.Db, B.Db, HalfCosine(U));
			}
		}
		return Def.Keys[Def.NumKeys - 1].Db;
	}
}

bool UTGSoundSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTGSoundSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// 소리 변형을 미리 불러 둠
	Cues.SetNum(static_cast<int32>(ETGSoundCue::Count));
	for (int32 Index = 0; Index < Cues.Num(); ++Index)
	{
		const TGSound::FCueDef& Def = TGSound::CueDefs[Index];
		TArray<FString> Names;
		if (Def.Count <= 0)
		{
			Names.Add(Def.Name);
		}
		for (int32 Variant = 1; Variant <= Def.Count; ++Variant)
		{
			Names.Add(FString::Printf(TEXT("%s_%02d"), Def.Name, Variant));
		}
		for (const FString& Name : Names)
		{
			if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *TGSound::AssetPath(Def.Folder, Name)))
			{
				Cues[Index].Sounds.Add(Sound);
			}
			else
			{
				UE_LOG(LogTGSound, Warning, TEXT("소리를 못 찾음: %s"), *TGSound::AssetPath(Def.Folder, Name));
			}
		}
	}

	// 발소리 묶음
	StepSets.SetNum(TGSound::StepSetCount);
	for (int32 Index = 0; Index < TGSound::StepSetCount; ++Index)
	{
		const TGSound::FStepSetDef& Def = TGSound::StepSetDefs[Index];
		for (int32 Number = Def.First; Number < Def.First + Def.Count; ++Number)
		{
			const FString Name = FString::Printf(TEXT("%s_%02d"), Def.Name, Number);
			if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *TGSound::AssetPath(TEXT("Player/Body"), Name)))
			{
				StepSets[Index].Sounds.Add(Sound);
			}
			else
			{
				UE_LOG(LogTGSound, Warning, TEXT("발소리를 못 찾음: %s"), *Name);
			}
		}
	}
}

void UTGSoundSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}
	auto StopTrack = [](FTGSoundTrack& Track)
	{
		if (Track.Component)
		{
			Track.Component->Stop();
			Track.Component->DestroyComponent();
		}
		Track = FTGSoundTrack();
	};
	StopTrack(Music);
	StopTrack(Ambience);
	for (FTGSoundTrack& Track : FadingMusic)
	{
		StopTrack(Track);
	}
	for (FTGSoundTrack& Track : FadingAmbience)
	{
		StopTrack(Track);
	}
	FadingMusic.Reset();
	FadingAmbience.Reset();
	Ducks.Reset();
	if (UTGSpawnHistory* History = BoundHistory.Get())
	{
		History->OnQuestChanged.RemoveDynamic(this, &UTGSoundSubsystem::HandleQuestChanged);
	}
	BoundHistory.Reset();

	Super::Deinitialize();
}

void UTGSoundSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (!CanPlayAudio())
	{
		return;
	}
	// 설정의 종류별 소리 크기를 다시 걺
	if (UTGSessionSubsystem* Session = InWorld.GetGameInstance() ? InWorld.GetGameInstance()->GetSubsystem<UTGSessionSubsystem>() : nullptr)
	{
		Session->ApplyVolumes();
	}
	MusicClass = LoadObject<USoundClass>(nullptr, TGSound::MusicClassPath);
	AmbienceClass = LoadObject<USoundClass>(nullptr, TGSound::AmbienceClassPath);
	// 레벨 이름으로 지역을 정함
	const FString MapName = InWorld.GetMapName();
	if (MapName.Contains(TEXT("VillageWorldone")))
	{
		SetRegion(ETGSoundRegion::Field);
	}
	else if (MapName.Contains(TEXT("VillageWorld")))
	{
		SetRegion(ETGSoundRegion::Village);
	}
	// 보스 맵: 근정전 맵(Demo_Geunjeongjeon)과 L_BossWorld
	else if (MapName.Contains(TEXT("BossWorld")) || MapName.Contains(TEXT("Geunjeongjeon")))
	{
		SetRegion(ETGSoundRegion::Gyoju1);
	}
	else if (MapName.Contains(TEXT("MainMenu")))
	{
		// 메인메뉴·프롤로그: 마을 BGM만 (환경음 없음). 게임 시작 뒤 마을에서 같은 곡이 이어짐
		const int32 VillageIndex = static_cast<int32>(ETGSoundRegion::Village);
		const TGSound::FRegionDef& Def = TGSound::RegionDefs[VillageIndex];
		const TGSound::FMusicDef& MusicDef = TGSound::MusicDefs[VillageIndex];
		const float LoopAt = MusicDef.Seconds > TGSound::MusicLoopOverlapSeconds ? MusicDef.Seconds - TGSound::MusicLoopOverlapSeconds : 0.f;
		USoundBase* MenuMusic = LoadObject<USoundBase>(nullptr, *TGSound::AssetPath(TEXT("BGM"), Def.Music));
		SwitchTrack(Music, FadingMusic, MenuMusic, Def.MusicDb, TGSound::CrossfadeSeconds, VillageIndex, LoopAt);
	}

	// 필드에서 호법 퀘스트가 진행되는 동안은 호법 BGM
	if (UGameInstance* GameInstance = InWorld.GetGameInstance())
	{
		if (UTGSpawnHistory* History = GameInstance->GetSubsystem<UTGSpawnHistory>())
		{
			BoundHistory = History;
			History->OnQuestChanged.AddUniqueDynamic(this, &UTGSoundSubsystem::HandleQuestChanged);
		}
	}
	UpdateFieldRegion();
}

void UTGSoundSubsystem::HandleQuestChanged(FName QuestId, FTGHuntQuestProgress Progress)
{
	UpdateFieldRegion();
}

void UTGSoundSubsystem::UpdateFieldRegion()
{
	UTGSpawnHistory* History = BoundHistory.Get();
	if (!History || (Region != ETGSoundRegion::Field && Region != ETGSoundRegion::Hobeop))
	{
		return;
	}
	// 호법 퀘스트 (ATGHUD::BossQuests와 같은 이름)
	static const FName GuardianQuests[] = { FName(TEXT("NewRow")), FName(TEXT("VillageQuest03")) };
	bool bGuardian = false;
	for (const FName& Id : GuardianQuests)
	{
		FTGHuntQuestProgress Progress;
		if (History->GetQuestProgress(Id, Progress) && Progress.State == ETGHuntQuestState::Active)
		{
			bGuardian = true;
			break;
		}
	}
	const ETGSoundRegion Target = bGuardian ? ETGSoundRegion::Hobeop : ETGSoundRegion::Field;
	if (Target != Region)
	{
		SetRegion(Target);
	}
}

void UTGSoundSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!CanPlayAudio())
	{
		return;
	}
	ScanTimer += DeltaTime;
	if (ScanTimer >= TGSound::ScanInterval)
	{
		ScanTimer = 0.f;
		ScanWorld();
	}
	UpdateMix(Now());
}

TStatId UTGSoundSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTGSoundSubsystem, STATGROUP_Tickables);
}

void UTGSoundSubsystem::SetRegion(ETGSoundRegion NewRegion)
{
	const TGSound::FRegionDef& Def = TGSound::RegionDefs[static_cast<int32>(NewRegion)];
	Region = NewRegion;
	UE_LOG(LogTGSound, Log, TEXT("지역: %s"), *UEnum::GetValueAsString(NewRegion));
	if (!CanPlayAudio())
	{
		return;
	}
	USoundBase* MusicSound = Def.Music ? LoadObject<USoundBase>(nullptr, *TGSound::AssetPath(TEXT("BGM"), Def.Music)) : nullptr;
	USoundBase* AmbienceSound = Def.Ambience ? LoadObject<USoundBase>(nullptr, *TGSound::AssetPath(TEXT("World/Ambience"), Def.Ambience)) : nullptr;
	const TGSound::FMusicDef& MusicDef = TGSound::MusicDefs[static_cast<int32>(NewRegion)];
	const float LoopAt = MusicDef.Seconds > TGSound::MusicLoopOverlapSeconds ? MusicDef.Seconds - TGSound::MusicLoopOverlapSeconds : 0.f;
	SwitchTrack(Music, FadingMusic, MusicSound, Def.MusicDb, TGSound::CrossfadeSeconds, static_cast<int32>(NewRegion), LoopAt);
	SwitchTrack(Ambience, FadingAmbience, AmbienceSound, Def.AmbienceDb, TGSound::CrossfadeSeconds);
}

void UTGSoundSubsystem::StopMusic(float FadeSeconds)
{
	SwitchTrack(Music, FadingMusic, nullptr, 0.f, FadeSeconds);
}

void UTGSoundSubsystem::FadeOutBackground(float Seconds)
{
	// 오디오 컴포넌트 자체 페이드라 이 서브시스템이 틱하지 않아도(일시정지 메뉴에서 떠날 때) 줄어듦
	auto Fade = [Seconds](FTGSoundTrack& Track)
	{
		if (Track.Component)
		{
			Track.Component->FadeOut(Seconds, 0.f);
		}
	};
	Fade(Music);
	Fade(Ambience);
	for (FTGSoundTrack& Track : FadingMusic)
	{
		Fade(Track);
	}
	for (FTGSoundTrack& Track : FadingAmbience)
	{
		Fade(Track);
	}
}

void UTGSoundSubsystem::SwitchTrack(FTGSoundTrack& Current, TArray<FTGSoundTrack>& Fading, USoundBase* Sound, float BaseDb, float Seconds,
	int32 Curve, float LoopAt)
{
	const double Time = Now();
	UpdateTrack(Current, Time);

	// 같은 곡이면 끊지 않고 음량만 옮김
	if (Sound && Current.Component && Current.Sound == Sound)
	{
		Current.FromDb = Current.BaseDb;
		Current.ToDb = BaseDb;
		Current.FromWeight = Current.Weight;
		Current.ToWeight = 1.f;
		Current.ChangeStart = Time;
		Current.ChangeSeconds = Seconds;
		return;
	}

	// 이전 곡은 서서히 줄어들며 꺼짐
	if (Current.Component)
	{
		FTGSoundTrack Old = Current;
		Old.FromDb = Old.BaseDb;
		Old.ToDb = Old.BaseDb;
		Old.FromWeight = Old.Weight;
		Old.ToWeight = 0.f;
		Old.ChangeStart = Time;
		Old.ChangeSeconds = Seconds;
		Fading.Add(Old);
	}
	Current = FTGSoundTrack();
	if (!Sound)
	{
		return;
	}

	// 새 곡은 서서히 커짐
	UAudioComponent* Component = UGameplayStatics::CreateSound2D(GetWorld(), Sound, 1.f, 1.f, 0.f, nullptr, false, false);
	if (!Component)
	{
		return;
	}
	Current.Component = Component;
	Current.Sound = Sound;
	Current.BaseDb = BaseDb;
	Current.FromDb = BaseDb;
	Current.ToDb = BaseDb;
	Current.Weight = 0.f;
	Current.FromWeight = 0.f;
	Current.ToWeight = 1.f;
	Current.ChangeStart = Time;
	Current.ChangeSeconds = Seconds;
	Current.SourceStart = Time;
	Current.Curve = Curve;
	Current.LoopAt = LoopAt;
	ApplyTrackVolume(Current, 0.f);
	// 게임을 멈춰도 배경음이 계속 나도록 UI 소리로 둠
	Component->bIsUISound = true;
	Component->SoundClassOverride = &Current == &Music ? MusicClass : AmbienceClass;
	Component->Play();
	UE_LOG(LogTGSound, Log, TEXT("곡 시작: %s (%.2fdB)"), *Sound->GetName(), BaseDb);
}

void UTGSoundSubsystem::LoopMusic(double Time)
{
	if (!Music.Component || !Music.Sound || Music.LoopAt <= 0.f || Time - Music.SourceStart < Music.LoopAt)
	{
		return;
	}
	UAudioComponent* Component = UGameplayStatics::CreateSound2D(GetWorld(), Music.Sound, 1.f, 1.f, 0.f, nullptr, false, false);
	if (!Component)
	{
		Music.LoopAt = 0.f;
		return;
	}

	// 이전 목소리는 끝날 때까지 2초 동안 줄어듦
	FTGSoundTrack Old = Music;
	Old.FromDb = Old.BaseDb;
	Old.ToDb = Old.BaseDb;
	Old.FromWeight = Old.Weight;
	Old.ToWeight = 0.f;
	Old.ChangeStart = Time;
	Old.ChangeSeconds = TGSound::MusicLoopOverlapSeconds;
	FadingMusic.Add(Old);

	// 새 목소리는 처음부터 2초 동안 커짐, 음량 곡선도 처음부터
	Music.Component = Component;
	Music.SourceStart = Time;
	Music.FromDb = Music.BaseDb;
	Music.Weight = 0.f;
	Music.FromWeight = 0.f;
	Music.ToWeight = 1.f;
	Music.ChangeStart = Time;
	Music.ChangeSeconds = TGSound::MusicLoopOverlapSeconds;
	Component->SetVolumeMultiplier(0.f);
	Component->bIsUISound = true;
	Component->SoundClassOverride = MusicClass;
	Component->Play();
	UE_LOG(LogTGSound, Log, TEXT("곡 반복: %s"), *Music.Sound->GetName());
}

float UTGSoundSubsystem::GetMusicCurveDb(const FTGSoundTrack& Track, double Time) const
{
	if (Track.Curve < 0 || Track.Curve >= static_cast<int32>(UE_ARRAY_COUNT(TGSound::MusicDefs)))
	{
		return 0.f;
	}
	return TGSound::EvalCurve(TGSound::MusicDefs[Track.Curve], static_cast<float>(Time - Track.SourceStart));
}

void UTGSoundSubsystem::UpdateTrack(FTGSoundTrack& Track, double Time) const
{
	if (Track.ChangeSeconds <= 0.f)
	{
		Track.BaseDb = Track.ToDb;
		Track.Weight = Track.ToWeight;
		return;
	}
	const float U = FMath::Clamp(static_cast<float>((Time - Track.ChangeStart) / Track.ChangeSeconds), 0.f, 1.f);
	Track.BaseDb = FMath::Lerp(Track.FromDb, Track.ToDb, U);
	Track.Weight = FMath::Lerp(Track.FromWeight, Track.ToWeight, U);
}

void UTGSoundSubsystem::ApplyTrackVolume(FTGSoundTrack& Track, float ExtraDb) const
{
	if (Track.Component)
	{
		// 음량은 여기서 한 번만 곱함
		Track.Component->SetVolumeMultiplier(TGSound::DbToLinear(Track.BaseDb + ExtraDb) * Track.Weight);
	}
}

void UTGSoundSubsystem::UpdateMix(double Time)
{
	Ducks.RemoveAll([Time](const FTGDuckRequest& Request)
	{
		const TGSound::FDuckDef& Def = TGSound::DuckDefs[static_cast<int32>(Request.Event)];
		return Request.ReleaseTime >= 0.0 && Time >= Request.ReleaseTime + Def.ReleaseSeconds;
	});

	const float MusicDuckDb = GetDuckDb(Time, true);
	const float AmbienceDuckDb = GetDuckDb(Time, false) + TGSound::AmbienceTrimDb;

	UpdateTrack(Music, Time);
	LoopMusic(Time);
	ApplyTrackVolume(Music, MusicDuckDb + GetMusicCurveDb(Music, Time));
	UpdateTrack(Ambience, Time);
	ApplyTrackVolume(Ambience, AmbienceDuckDb);

	// 줄어드는 이전 곡 (다 줄면 끔)
	auto UpdateFading = [this, Time](TArray<FTGSoundTrack>& Fading, float ExtraDb)
	{
		for (int32 Index = Fading.Num() - 1; Index >= 0; --Index)
		{
			FTGSoundTrack& Track = Fading[Index];
			UpdateTrack(Track, Time);
			ApplyTrackVolume(Track, ExtraDb + GetMusicCurveDb(Track, Time));
			if (Time >= Track.ChangeStart + Track.ChangeSeconds)
			{
				if (Track.Component)
				{
					Track.Component->Stop();
					Track.Component->DestroyComponent();
				}
				Fading.RemoveAt(Index);
			}
		}
	};
	UpdateFading(FadingMusic, MusicDuckDb);
	UpdateFading(FadingAmbience, AmbienceDuckDb);
}

float UTGSoundSubsystem::GetDuckDb(double Time, bool bMusic) const
{
	// 여러 요청이 겹치면 더하지 않고 가장 많이 낮추는 것 하나만 씀
	float Result = 0.f;
	for (const FTGDuckRequest& Request : Ducks)
	{
		const TGSound::FDuckDef& Def = TGSound::DuckDefs[static_cast<int32>(Request.Event)];
		const float Target = bMusic ? Def.MusicDb : Def.AmbienceDb;
		float Level = Def.AttackSeconds > 0.f
			? TGSound::HalfCosine(static_cast<float>((Time - Request.StartTime) / Def.AttackSeconds))
			: 1.f;
		if (Request.ReleaseTime >= 0.0 && Time > Request.ReleaseTime)
		{
			const float Release = Def.ReleaseSeconds > 0.f
				? TGSound::HalfCosine(static_cast<float>((Time - Request.ReleaseTime) / Def.ReleaseSeconds))
				: 1.f;
			Level *= 1.f - Release;
		}
		Result = FMath::Min(Result, Target * Level);
	}
	return Result;
}

void UTGSoundSubsystem::RequestDuck(ETGDuckEvent Event)
{
	const TGSound::FDuckDef& Def = TGSound::DuckDefs[static_cast<int32>(Event)];
	if (Def.ReleaseStartSeconds < 0.f)
	{
		UE_LOG(LogTGSound, Warning, TEXT("켜 두는 낮춤은 SetDuckState로 부를 것 (%d)"), static_cast<int32>(Event));
		return;
	}
	const double Time = Now();
	Ducks.Add({ Event, Time, Time + Def.ReleaseStartSeconds });
	UE_LOG(LogTGSound, Verbose, TEXT("배경음 낮춤 한 번: %s"), *UEnum::GetValueAsString(Event));
}

void UTGSoundSubsystem::SetDuckState(ETGDuckEvent Event, bool bActive)
{
	FTGDuckRequest* Active = Ducks.FindByPredicate([Event](const FTGDuckRequest& Request)
	{
		return Request.Event == Event && Request.ReleaseTime < 0.0;
	});
	if (bActive && !Active)
	{
		Ducks.Add({ Event, Now(), -1.0 });
		UE_LOG(LogTGSound, Verbose, TEXT("배경음 낮춤 켬: %s"), *UEnum::GetValueAsString(Event));
	}
	else if (!bActive && Active)
	{
		Active->ReleaseTime = Now();
		UE_LOG(LogTGSound, Verbose, TEXT("배경음 낮춤 끔: %s"), *UEnum::GetValueAsString(Event));
	}
}

void UTGSoundSubsystem::PlayCue(ETGSoundCue Cue)
{
	PlayCueInternal(Cue, nullptr);
}

void UTGSoundSubsystem::PlayCueAtLocation(ETGSoundCue Cue, FVector Location)
{
	PlayCueInternal(Cue, &Location);
}

UAudioComponent* UTGSoundSubsystem::PlayCueInternal(ETGSoundCue Cue, const FVector* Location)
{
	const int32 Index = static_cast<int32>(Cue);
	if (!CanPlayAudio() || !Cues.IsValidIndex(Index))
	{
		return nullptr;
	}
	FTGCueVariants& Variants = Cues[Index];
	const double Time = Now();
	if (Time - Variants.LastPlayTime < TGSound::CueDefs[Index].DebounceSeconds)
	{
		return nullptr;
	}

	// 레벨 업과 해금이 같이 오면 해금을 조금 늦춤
	if (Cue == ETGSoundCue::Unlock && Time - LevelUpTime < TGSound::UnlockAfterLevelUpSeconds)
	{
		const float Delay = TGSound::UnlockAfterLevelUpSeconds - static_cast<float>(Time - LevelUpTime) + 0.01f;
		GetWorld()->GetTimerManager().SetTimer(UnlockTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			PlayCue(ETGSoundCue::Unlock);
		}), Delay, false);
		return nullptr;
	}

	USoundBase* Sound = PickVariant(Cue);
	if (!Sound)
	{
		return nullptr;
	}
	Variants.LastPlayTime = Time;
	if (Cue == ETGSoundCue::LevelUp)
	{
		LevelUpTime = Time;
	}

	// 창 소리는 일시정지 중에도 나도록 UI 소리로 틂
	const bool bWindowCue = Cue == ETGSoundCue::Hover || Cue == ETGSoundCue::Select
		|| Cue == ETGSoundCue::WindowOpen || Cue == ETGSoundCue::WindowClose;
	if (bWindowCue && !Location)
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound);
		return nullptr;
	}

	UAudioComponent* Component = Location
		? UGameplayStatics::SpawnSoundAtLocation(GetWorld(), Sound, *Location)
		: UGameplayStatics::SpawnSound2D(GetWorld(), Sound);
	if (Cue == ETGSoundCue::QiFull)
	{
		QiFullComponent = Component;
	}
	UE_LOG(LogTGSound, Verbose, TEXT("소리: %s%s"), *Sound->GetName(), Location ? TEXT(" (위치)") : TEXT(""));
	return Component;
}

USoundBase* UTGSoundSubsystem::PickVariant(ETGSoundCue Cue)
{
	return PickFrom(Cues[static_cast<int32>(Cue)]);
}

void UTGSoundSubsystem::PlayFootstep(USkeletalMeshComponent* Mesh, FName FootBone, bool bRun)
{
	UWorld* World = GetWorld();
	if (!CanPlayAudio() || !Mesh || StepSets.Num() != TGSound::StepSetCount)
	{
		return;
	}
	// 내 캐릭터만
	const ACharacter* Character = Cast<ACharacter>(Mesh->GetOwner());
	if (!Character || !Character->IsLocallyControlled() || !Character->IsPlayerControlled())
	{
		return;
	}
	// 땅 위에서 움직일 때만
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (!Movement || !Movement->IsMovingOnGround() || Character->GetVelocity().Size2D() < TGSound::StepMinSpeed)
	{
		return;
	}
	// 같은 발이 너무 빨리 다시 울리면 건너뜀
	const double Time = World->GetTimeSeconds();
	double& LastStep = FootBone.ToString().EndsWith(TEXT("_r")) ? LastStepRight : LastStepLeft;
	if (Time - LastStep < TGSound::StepRepeatSeconds)
	{
		return;
	}
	LastStep = Time;

	// 발밑 물리 재질 이름에 snow · stone(rock) · wood가 있으면 그 소리, 없으면 맵 기본 (보스맵 눈, 그 밖 흙)
	const FVector Foot = Mesh->DoesSocketExist(FootBone) ? Mesh->GetSocketLocation(FootBone) : Character->GetActorLocation();
	const bool bSnowMap = Region == ETGSoundRegion::Gyoju1 || Region == ETGSoundRegion::Gyoju2;
	int32 Set = bSnowMap ? (bRun ? TGSound::StepSnowRun : TGSound::StepSnowWalk) : TGSound::StepDirt;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TGFootstep), false, Character);
	Params.bReturnPhysicalMaterial = true;
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Foot + FVector(0.f, 0.f, 30.f), Foot - FVector(0.f, 0.f, 60.f), ECC_Visibility, Params) && Hit.PhysMaterial.IsValid())
	{
		const FString Surface = Hit.PhysMaterial->GetName().ToLower();
		if (Surface.Contains(TEXT("snow")))
		{
			Set = bRun ? TGSound::StepSnowRun : TGSound::StepSnowWalk;
		}
		else if (Surface.Contains(TEXT("stone")) || Surface.Contains(TEXT("rock")))
		{
			Set = TGSound::StepStone;
		}
		else if (Surface.Contains(TEXT("wood")))
		{
			Set = TGSound::StepWood;
		}
	}
	USoundBase* Sound = PickFrom(StepSets[Set]);
	if (!Sound)
	{
		return;
	}

	// 전투 중 걷기는 더 낮춤
	const bool bCombat = Ducks.ContainsByPredicate([](const FTGDuckRequest& Request)
	{
		return Request.ReleaseTime < 0.0 && (Request.Event == ETGDuckEvent::FieldCombat || Request.Event == ETGDuckEvent::BossCombat);
	});
	const float Volume = !bRun && bCombat ? TGSound::DbToLinear(TGSound::StepCombatWalkDb) : 1.f;
	UGameplayStatics::PlaySoundAtLocation(World, Sound, Foot, Volume);
	UE_LOG(LogTGSound, Verbose, TEXT("발소리: %s %s"), *Sound->GetName(), *FootBone.ToString());
}

USoundBase* UTGSoundSubsystem::PickFrom(FTGCueVariants& Variants)
{
	const int32 Num = Variants.Sounds.Num();
	if (Num == 0)
	{
		return nullptr;
	}
	// 바로 앞에 튼 것은 피함
	int32 Pick = 0;
	if (Num > 1)
	{
		if (Variants.LastVariant == INDEX_NONE)
		{
			Pick = FMath::RandRange(0, Num - 1);
		}
		else
		{
			Pick = FMath::RandRange(0, Num - 2);
			if (Pick >= Variants.LastVariant)
			{
				++Pick;
			}
		}
	}
	Variants.LastVariant = Pick;
	return Variants.Sounds[Pick];
}

void UTGSoundSubsystem::NotifyAwakening(bool bAwake)
{
	if (bAwake)
	{
		// 각성이 시작되면 기 가득 소리를 줄임
		if (QiFullComponent && QiFullComponent->IsPlaying())
		{
			QiFullComponent->FadeOut(0.3f, 0.f);
		}
		QiFullComponent = nullptr;
		return;
	}
	PlayCue(ETGSoundCue::AwakeEnd);
}

void UTGSoundSubsystem::NotifyPlayerDeath(bool bDead)
{
	if (bDead == bPlayerDead)
	{
		return;
	}
	bPlayerDead = bDead;
	if (bDead)
	{
		PlayCue(ETGSoundCue::Death);
		PlayCue(ETGSoundCue::PlayerFall);
	}
	SetDuckState(ETGDuckEvent::Death, bDead);
}

void UTGSoundSubsystem::ScanWorld()
{
	UWorld* World = GetWorld();
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* PlayerPawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	const FVector Origin = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;
	bool bNearEnemy = false;
	bool bNearBoss = false;

	for (TActorIterator<APawn> It(World); It; ++It)
	{
		APawn* Pawn = *It;
		const float DistanceSquared = PlayerPawn ? FVector::DistSquared2D(Pawn->GetActorLocation(), Origin) : TNumericLimits<float>::Max();

		// 천마: 단계 전환과 사망
		if (UCheonmaHealthComponent* Cheonma = Pawn->FindComponentByClass<UCheonmaHealthComponent>())
		{
			const bool bDead = Cheonma->IsDead();
			const int32 Phase = Cheonma->GetCurrentPhase();
			const bool* WasDead = CheonmaDead.Find(Cheonma);
			const int32* WasPhase = CheonmaPhase.Find(Cheonma);
			if (WasDead && !*WasDead && bDead)
			{
				PlayCueAtLocation(ETGSoundCue::BossDie, Pawn->GetActorLocation());
				StopMusic(TGSound::BossMusicFadeSeconds);
			}
			else if (WasPhase && *WasPhase < 2 && Phase >= 2 && !bDead)
			{
				PlayCue(ETGSoundCue::BossPhase2);
				RequestDuck(ETGDuckEvent::PhaseChange);
				if (Region == ETGSoundRegion::Gyoju1)
				{
					SetRegion(ETGSoundRegion::Gyoju2);
				}
			}
			CheonmaDead.Add(Cheonma, bDead);
			CheonmaPhase.Add(Cheonma, Phase);
			if (!bDead && DistanceSquared < FMath::Square(TGSound::BossCombatRange))
			{
				bNearBoss = true;
			}
			continue;
		}

		// 일반 적: 사망 (OnDied가 서버 전용이라 상태를 직접 봄)
		if (AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Pawn))
		{
			const bool bDead = Enemy->IsDead();
			if (const bool* WasDead = EnemyDead.Find(Enemy))
			{
				if (!*WasDead && bDead)
				{
					PlayCueAtLocation(ETGSoundCue::EnemyDie, Enemy->GetActorLocation());
				}
			}
			EnemyDead.Add(Enemy, bDead);
			if (!bDead && DistanceSquared < FMath::Square(TGSound::FieldCombatRange))
			{
				bNearEnemy = true;
			}
		}
	}

	// 사라진 적·천마 정리
	for (auto It = EnemyDead.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = CheonmaDead.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = CheonmaPhase.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}

	// 전투 중 배경음 낮춤
	const bool bAlive = PlayerPawn && !bPlayerDead;
	const bool bVillage = Region == ETGSoundRegion::Village;
	SetDuckState(ETGDuckEvent::BossCombat, bAlive && bNearBoss);
	SetDuckState(ETGDuckEvent::FieldCombat, bAlive && bNearEnemy && !bNearBoss && !bVillage);
	SetDuckState(ETGDuckEvent::VillagePractice, bAlive && bNearEnemy && !bNearBoss && bVillage);
}

bool UTGSoundSubsystem::CanPlayAudio() const
{
	const UWorld* World = GetWorld();
	return World && World->IsGameWorld() && World->GetNetMode() != NM_DedicatedServer;
}

double UTGSoundSubsystem::Now() const
{
	// 각성 슬로 모션에도 섞는 시간이 늘어나지 않게 실제 시간으로 셈
	const UWorld* World = GetWorld();
	return World ? World->GetRealTimeSeconds() : 0.0;
}
