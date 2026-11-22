#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "TGSoundSubsystem.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;
class USoundClass;
class USkeletalMeshComponent;
class AEnemyCharacter;
class UCheonmaHealthComponent;
struct FAnimMontageInstance;

/** BGM · 환경음을 고르는 지역 */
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

/** 서브시스템이 직접 트는 소리 */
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
	EnemyHit,
	EnemyHitHeavy,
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
	Dialogue,
	Count UMETA(Hidden)
};

/**
 * BGM 또는 환경음 한 곡
 * 곡을 바꾸면 이전 곡은 줄어들며 꺼짐
 */
USTRUCT()
struct FTGSoundTrack
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UAudioComponent> Component = nullptr;

	UPROPERTY()
	TObjectPtr<USoundBase> Sound = nullptr;

	/** 지역 기본 음량 dB */
	float BaseDb = 0.f;
	float FromDb = 0.f;
	float ToDb = 0.f;

	/** 바꿀 때 섞는 비율 (새 곡 0 → 1, 이전 곡 1 → 0) */
	float Weight = 0.f;
	float FromWeight = 0.f;
	float ToWeight = 0.f;

	double ChangeStart = 0.0;
	float ChangeSeconds = 0.f;

	/** BGM 목소리: 곡을 처음부터 튼 시각, 음량 곡선(지역 번호, -1 = 없음), 다음 목소리를 시작할 재생 위치(0 = 파일 반복) */
	double SourceStart = 0.0;
	int32 Curve = INDEX_NONE;
	float LoopAt = 0.f;
};

/**
 * 소리 하나의 변형 묶음
 * 무작위로 고르되 바로 앞에 튼 것은 피함
 */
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

	/** 지역을 바꾸고 그 지역 BGM · 환경음으로 섞어 넘김 */
	UFUNCTION(BlueprintCallable, Category = "Sound|BGM")
	void SetRegion(ETGSoundRegion NewRegion);

	UFUNCTION(BlueprintPure, Category = "Sound|BGM")
	ETGSoundRegion GetRegion() const { return Region; }

	/** BGM을 서서히 끔 */
	UFUNCTION(BlueprintCallable, Category = "Sound|BGM")
	void StopMusic(float FadeSeconds = 2.f);

	/** 배경음 · 환경음을 Seconds초 동안 줄여 끔 (레벨 이동 때, 게임을 멈춘 채여도 줄어듦) */
	void FadeOutBackground(float Seconds);

	/** 소리를 화면 소리로 틂 */
	UFUNCTION(BlueprintCallable, Category = "Sound|SFX")
	void PlayCue(ETGSoundCue Cue);

	/** 소리를 그 위치에서 틂 (멀수록 작게 들림) */
	UFUNCTION(BlueprintCallable, Category = "Sound|SFX")
	void PlayCueAtLocation(ETGSoundCue Cue, FVector Location);

	/** 배경음을 한 번 짧게 낮췄다 되돌림 (스킬 · 보스 단계 전환 같은 순간 소리 때) */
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

	/** 발밑 표면에 맞는 발소리를 그 발 위치에서 냄 (발소리 노티파이가 부름) */
	void PlayFootstep(USkeletalMeshComponent* Mesh, FName FootBone, bool bRun);

private:
	/** 곡을 바꿈 (같은 곡이면 음량만 옮기고 이어서 틂, Curve · LoopAt은 BGM만 씀) */
	void SwitchTrack(FTGSoundTrack& Current, TArray<FTGSoundTrack>& Fading, USoundBase* Sound, float BaseDb, float Seconds,
		int32 Curve = INDEX_NONE, float LoopAt = 0.f);

	/** BGM이 끝 2초 전이면 같은 곡을 처음부터 새 목소리로 틀어 2초 동안 겹쳐 넘김 */
	void LoopMusic(double Time);

	/** BGM 목소리의 재생 위치 기준 추가 음량 dB */
	float GetMusicCurveDb(const FTGSoundTrack& Track, double Time) const;

	/** 필드 맵에서 호법 퀘스트가 진행 중이면 호법 BGM, 아니면 필드 BGM */
	void UpdateFieldRegion();

	UFUNCTION()
	void HandleQuestChanged(FName QuestId, FTGHuntQuestProgress Progress);

	/** 바뀌는 중인 음량·비율을 지금 시각에 맞춤 */
	void UpdateTrack(FTGSoundTrack& Track, double Time) const;

	/** 기본 음량에 ExtraDb를 더하고 섞는 비율을 곱해 오디오 컴포넌트 음량으로 넣음 */
	void ApplyTrackVolume(FTGSoundTrack& Track, float ExtraDb) const;

	/** BGM·환경음 음량과 끝난 곡 정리 */
	void UpdateMix(double Time);

	/** 지금 걸린 배경음 낮춤 중 가장 많이 낮추는 값 (dB, bMusic이면 BGM 기준) */
	float GetDuckDb(double Time, bool bMusic) const;

	/** 적 · 천마 상태를 살펴 사망 · 단계 소리를 내고 전투 중 배경음 낮춤을 켜고 끔 */
	void ScanWorld();

	/** 몬스터의 순간(스킬 이름 · Death) 보이스를 틂 */
	void PlayVoice(FName Speaker, FName Event, AActor* Source);

	/** 보스의 몽타주가 새로 시작됐으면 몽타주 이름으로 스킬을 알아내 그 보이스를 틂 */
	void CheckBossVoice(APawn* Pawn, FName Speaker);

	/**
	 * 천마강기가 시작되면 폭발 순간에 타격이 오도록 2페이즈 전환 효과음을 맞춰 둠
	 * 그때 배경음 낮춤 · 2페이즈 곡 전환도 같이 하고, 2페이즈가 됐을 때는 다시 틀지 않음
	 */
	void ScheduleGanggiImpact(APawn* Pawn, const FAnimMontageInstance& Instance);
	void PlayPhase2Transition(const TCHAR* Reason);

	/** 보이스 캐릭터 이름 (보이스가 없는 적이면 None) */
	static FName GetVoiceSpeaker(const APawn* Pawn);

	USoundBase* PickVariant(ETGSoundCue Cue);
	USoundBase* PickFrom(FTGCueVariants& Variants);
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

	/** 배경음 · 환경음 소리 분류 (설정의 배경음 · 환경음 크기가 걸림) */
	UPROPERTY()
	TObjectPtr<USoundClass> MusicClass;

	UPROPERTY()
	TObjectPtr<USoundClass> AmbienceClass;

	/** 소리마다 불러 둔 변형 */
	UPROPERTY()
	TArray<FTGCueVariants> Cues;

	/** 발소리 묶음 (흙 · 돌 · 나무 · 눈 걷기 · 눈 달리기) */
	UPROPERTY()
	TArray<FTGCueVariants> StepSets;

	/** 발마다 지난 발소리 시각 */
	double LastStepLeft = -1000.0;
	double LastStepRight = -1000.0;

	/** 각성이 시작되면 줄일 기 가득 소리 */
	UPROPERTY()
	TObjectPtr<UAudioComponent> QiFullComponent;

	/**
	 * 걸려 있는 배경음 낮춤 요청
	 * ReleaseTime부터 되돌아가고, -1이면 끌 때까지 유지함
	 */
	struct FTGDuckRequest
	{
		ETGDuckEvent Event = ETGDuckEvent::DrawSword;
		double StartTime = 0.0;
		double ReleaseTime = -1.0;
	};
	TArray<FTGDuckRequest> Ducks;

	/** 캐릭터_순간별 보이스 변형, 처음 쓸 때 불러 둠 */
	UPROPERTY()
	TMap<FName, FTGCueVariants> VoiceSets;

	/** 보이스 거리별 음량 설정 */
	UPROPERTY()
	TObjectPtr<USoundAttenuation> VoiceAttenuation;

	/** 보스마다 지난번 본 몽타주 인스턴스 */
	TMap<TWeakObjectPtr<APawn>, int32> BossMontageIds;

	/** 캐릭터마다 지난 스킬 보이스 시각과 졸개 쓰러짐 보이스를 낸 시각들 */
	TMap<FName, double> LastVoiceTime;
	TArray<double> RecentDeathVoices;

	/** 살펴보는 적·천마의 지난 상태 */
	TMap<TWeakObjectPtr<AEnemyCharacter>, bool> EnemyDead;
	TMap<TWeakObjectPtr<UCheonmaHealthComponent>, int32> CheonmaPhase;
	TMap<TWeakObjectPtr<UCheonmaHealthComponent>, bool> CheonmaDead;
	TSet<TWeakObjectPtr<UCheonmaHealthComponent>> CheonmaGanggiImpact;

	/** 퀘스트 기록 (필드 ↔ 호법 BGM) */
	TWeakObjectPtr<UTGSpawnHistory> BoundHistory;

	float ScanTimer = 0.f;
	double LevelUpTime = -1000.0;
	bool bPlayerDead = false;
	FTimerHandle UnlockTimer;
	FTimerHandle GanggiImpactTimer;
};
