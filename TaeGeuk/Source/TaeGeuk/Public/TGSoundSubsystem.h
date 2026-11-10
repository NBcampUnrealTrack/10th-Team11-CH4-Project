#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "TGSoundSubsystem.generated.h"

class UAudioComponent;
class USoundBase;
class AEnemyCharacter;
class UCheonmaHealthComponent;

/** 지역 (지역마다 BGM과 전역 환경음이 정해져 있음) */
UENUM(BlueprintType)
enum class ETGSoundRegion : uint8
{
	None,
	Village,
	Field,
	Hobeop,
	Gyoju1,
	Gyoju2
};

/** 서브시스템이 직접 트는 소리 (플레이어 동작·적 공격 소리는 팀 캐릭터·몽타주에서 틂) */
UENUM(BlueprintType)
enum class ETGSoundCue : uint8
{
	PlayerHurt,
	PlayerFall,
	QiFull,
	GemUp,
	AwakeEnd,
	PotionReady,
	LevelUp,
	Unlock,
	QuestDone,
	PracticeOK,
	Death,
	NoticeIn,
	NoticeOut,
	DialogNext,
	WindowOpen,
	WindowClose,
	Hover,
	Select,
	Equip,
	SetComplete,
	Pickup,
	PotionDrop,
	Clear,
	EnemyDie,
	BossDie,
	BossPhase2,
	Count UMETA(Hidden)
};

/** 배경음 낮춤 (배경음 = BGM·환경음, 효과음은 그대로) */
UENUM(BlueprintType)
enum class ETGDuckEvent : uint8
{
	DrawSword,
	Telegraph,
	Parry,
	Summon,
	Gunrim,
	PhaseChange,
	VillagePractice,
	FieldCombat,
	BossCombat,
	Death,
	Count UMETA(Hidden)
};

/** BGM 또는 환경음 한 곡 (바꿀 때 이전 곡은 줄어들며 꺼짐) */
USTRUCT()
struct FTGSoundTrack
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UAudioComponent> Component = nullptr;

	UPROPERTY()
	TObjectPtr<USoundBase> Sound = nullptr;

	/** 지역 기본 음량  */
	float BaseDb = 0.f;
	float FromDb = 0.f;
	float ToDb = 0.f;

	/** 바꿀 때 섞는 비율 (새 곡 0 → 1, 이전 곡 1 → 0) */
	float Weight = 0.f;
	float FromWeight = 0.f;
	float ToWeight = 0.f;

	double ChangeStart = 0.0;
	float ChangeSeconds = 0.f;
};

/** 소리 하나의 변형들 (무작위로 고르고 바로 앞과 같은 것은 피함) */
USTRUCT()
struct FTGCueVariants
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> Sounds;

	int32 LastVariant = INDEX_NONE;
	double LastPlayTime = -1000.0;
};

/**
 * 사운드 관리 (BGM 전환, 배경음 낮춤, 상태 소리)
 * 레벨에 맞는 BGM·환경음을 틀고, 천마 페이즈/사망과 일반 적 사망을 직접 살펴 소리를 냄
 * 플레이어 상태 소리는 ATGHUD가 팀 델리게이트를 받아 여기로 부름
 */
UCLASS()
class TAEGEUK_API UTGSoundSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** 지역을 바꿈  */
	UFUNCTION(BlueprintCallable, Category = "Sound|BGM")
	void SetRegion(ETGSoundRegion NewRegion);

	UFUNCTION(BlueprintPure, Category = "Sound|BGM")
	ETGSoundRegion GetRegion() const { return Region; }

	/** BGM을 서서히 끔 */
	UFUNCTION(BlueprintCallable, Category = "Sound|BGM")
	void StopMusic(float FadeSeconds = 2.f);

	/** 소리를 화면 소리로 틂 */
	UFUNCTION(BlueprintCallable, Category = "Sound|SFX")
	void PlayCue(ETGSoundCue Cue);

	/** 소리를 거리비율로 그 위치에서 틂 */
	UFUNCTION(BlueprintCallable, Category = "Sound|SFX")
	void PlayCueAtLocation(ETGSoundCue Cue, FVector Location);

	/** 한 번 짧게 배경음을 낮춤 (스킬 사운드에 따라 단계 전환) */
	UFUNCTION(BlueprintCallable, Category = "Sound|Mix")
	void RequestDuck(ETGDuckEvent Event);

	/** 켜 둔 동안 배경음을 낮춤 (전투 중, 사망) */
	UFUNCTION(BlueprintCallable, Category = "Sound|Mix")
	void SetDuckState(ETGDuckEvent Event, bool bActive);

	/** 각성이 켜지고 꺼질 때 (켜지면 기 가득 소리를 줄이고, 꺼지면 각성 종료 소리) */
	UFUNCTION(BlueprintCallable, Category = "Sound|SFX")
	void NotifyAwakening(bool bAwake);

	/** 플레이어 사망·부활 (사망 소리와 쓰러짐, 배경음 낮춤) */
	UFUNCTION(BlueprintCallable, Category = "Sound|SFX")
	void NotifyPlayerDeath(bool bDead);

private:
	/** 곡을 바꿈 (같은 곡이면 음량만 옮기고 이어서 틂) */
	void SwitchTrack(FTGSoundTrack& Current, TArray<FTGSoundTrack>& Fading, USoundBase* Sound, float BaseDb, float Seconds);

	/** 바뀌는 중인 음량·비율을 지금 시각에 맞춤 */
	void UpdateTrack(FTGSoundTrack& Track, double Time) const;

	/** 지역 사운드를 실제 재생 음량으로 넣음 */
	void ApplyTrackVolume(FTGSoundTrack& Track, float ExtraDb) const;

	/** BGM·환경음 음량과 끝난 곡 정리 */
	void UpdateMix(double Time);

	/** 지금 걸린 사운드 중 가장 큰 값 */
	float GetDuckDb(double Time, bool bMusic) const;

	/** 적·천마 상태를 살펴 사망·단계 소리와 전투 사운드를 정함 */
	void ScanWorld();

	USoundBase* PickVariant(ETGSoundCue Cue);
	UAudioComponent* PlayCueInternal(ETGSoundCue Cue, const FVector* Location);
	bool CanPlayAudio() const;
	double Now() const;

	ETGSoundRegion Region = ETGSoundRegion::None;

	UPROPERTY()
	FTGSoundTrack Music;

	UPROPERTY()
	FTGSoundTrack Ambience;

	UPROPERTY()
	TArray<FTGSoundTrack> FadingMusic;

	UPROPERTY()
	TArray<FTGSoundTrack> FadingAmbience;

	/** 소리마다 불러 둔 변형 */
	UPROPERTY()
	TArray<FTGCueVariants> Cues;

	/** 각성이 켜지면 기 소리 줄이는용도 */
	UPROPERTY()
	TObjectPtr<UAudioComponent> QiFullComponent;

	/** 걸린 배경 사운드 조절 요청 */
	struct FTGDuckRequest
	{
		ETGDuckEvent Event = ETGDuckEvent::DrawSword;
		double StartTime = 0.0;
		double ReleaseTime = -1.0;
	};
	TArray<FTGDuckRequest> Ducks;

	/** 살펴보는 적·천마의 지난 상태 */
	TMap<TWeakObjectPtr<AEnemyCharacter>, bool> EnemyDead;
	TMap<TWeakObjectPtr<UCheonmaHealthComponent>, int32> CheonmaPhase;
	TMap<TWeakObjectPtr<UCheonmaHealthComponent>, bool> CheonmaDead;

	float ScanTimer = 0.f;
	double LevelUpTime = -1000.0;
	bool bClearPlayed = false;
	bool bPlayerDead = false;
	FTimerHandle ClearTimer;
	FTimerHandle UnlockTimer;
};
