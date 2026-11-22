#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatFX/TGBasicInkStroke.h"
#include "CombatFX/TGMeasuredSweep.h"
#include "TGBasicAttackFX.generated.h"

class ATGPlayerCharacter;
class ATGFreeInkSlash;
class UAnimMontage;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;
class UProceduralMeshComponent;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;
class UDamageType;

/** 평타 계열 몽타주 종류 */
enum class ETGMeleeKind : uint8
{
	None,
	Basic,
	Awaken,
	Dash,
	Forward,
	Counter
};

/** 칼 궤적 한 점: 붓 바깥 · 붓 몸통 안쪽 · 옅은 번짐 안쪽 */
struct FTGBladeSample
{
	FVector Outer = FVector::ZeroVector;
	FVector Inner = FVector::ZeroVector;
	FVector SmearInner = FVector::ZeroVector;
	float Age = 0.f;
	float Life = 0.2f;
	float Intensity = 1.f;
	int32 Stroke = 0;
	float Travel = 0.f;
	float Lead = 0.f;
	bool bHasEcho = false;
	bool bAwake = false;
};

/** 적중 때 생기는 먹 조각 하나: 먹 폭발 · 절단선 · 먹방울 · 충격 고리 · 바닥 먹 */
struct FTGInkSprite
{
	uint8 Type = 0;
	uint8 Variant = 0;
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	FVector Axis = FVector::ForwardVector;
	float Size = 10.f;
	float Length = 0.f;
	float Stretch = 1.f;
	float Age = 0.f;
	float Delay = 0.f;
	float Life = 0.1f;
	float Seed = 0.f;
	float Intensity = 1.f;
	float Gravity = 0.f;
	float Drag = 0.f;
	FVector SurfaceNormal = FVector::UpVector;
	double BirthTime = 0.;
	bool bAwake = false;
};

/** 역경직 중인 액터: 되돌릴 시간 배율, 맞은 쪽은 메시 떨림 */
struct FTGHitStopEntry
{
	TWeakObjectPtr<AActor> Actor;
	TWeakObjectPtr<USceneComponent> ShakeMesh;
	FVector MeshRestore = FVector::ZeroVector;
	FVector ShakeAxis = FVector::ZeroVector;
	float ShakeAmplitude = 0.f;
	float RestoreDilation = 1.f;
	double StartTime = 0.0;
	double EndTime = 0.0;
};

/** 맞은 적 몸에 덮어 그리는 번쩍임 */
struct FTGHitFlashEntry
{
	TWeakObjectPtr<UMeshComponent> Mesh;
	TWeakObjectPtr<UMaterialInterface> Previous;
	TWeakObjectPtr<UMaterialInstanceDynamic> Flash;
	double StartTime = 0.0;
	float Duration = 0.1f;
};

/**
 * 평타 · 각성 평타 연출: 칼 궤적 · 적중 먹 · 적 번쩍임 · 역경직 · 타격 보강음
 * UTGCombatFXSubsystem이 플레이어에 붙이고, 몽타주와 피해 알림만 읽음
 * 휘두름 · 적중음은 게임에 있는 소리를 그대로 두고 아래에 묵직한 타격층만 더함
 */
UCLASS(ClassGroup = Effects, meta = (BlueprintSpawnableComponent))
class TAEGEUK_API UTGBasicAttackFX : public UActorComponent
{
	GENERATED_BODY()

public:
	UTGBasicAttackFX();

	bool DrewImpactThisFrame(const AActor* Target) const
	{
		return LastInkFrame == GFrameCounter && LastInkTarget.Get() == Target;
	}

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** 끄면 궤적 · 적중 먹 · 번쩍임 · 역경직 · 보강음을 모두 멈추고 팀 궤적도 다시 보임 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX")
	bool bEnabled = true;

	/** 애니메이션에 든 팀 칼 궤적(NS_Trail · NS_InkSwordTrail)을 이 궤적으로 바꿈 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX")
	bool bReplaceTeamTrails = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX")
	bool bHitStop = true;

	/** 맞은 적 몸을 잠깐 하얗게 덮어 그림, 각성은 주홍 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX")
	bool bHitFlash = true;

	/** 역경직 동안 맞은 적 메시를 휘두른 방향으로 떨게 함 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX")
	bool bHitShake = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX")
	TObjectPtr<UMaterialInterface> TrailMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX")
	TObjectPtr<UMaterialInterface> HitMaterial = nullptr;

	/** 바닥 먹 번짐 재질, 캐릭터를 가리지 않게 깊이 검사를 켬 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX")
	TObjectPtr<UMaterialInterface> GroundMaterial = nullptr;

	/** 적 몸 번쩍임을 덮어 그리는 재질 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX")
	TObjectPtr<UMaterialInterface> FlashMaterial = nullptr;

	/** 적중음 위에 겹치는 타격 보강층: 1 · 2타 / 3 · 4타 · 회피 · 전진 · 반격 / 5타 / 각성 1~4타 / 각성 5타 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Sound")
	TArray<TObjectPtr<USoundBase>> LightImpactSounds;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Sound")
	TArray<TObjectPtr<USoundBase>> MediumImpactSounds;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Sound")
	TArray<TObjectPtr<USoundBase>> FinisherImpactSounds;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Sound")
	TArray<TObjectPtr<USoundBase>> AwakenImpactSounds;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Sound")
	TArray<TObjectPtr<USoundBase>> AwakenFinisherSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Sound")
	float ImpactVolume = 1.f;

	/** 궤적을 그리기 시작하는 칼끝 속도(cm/s), 멈출 때는 StopSpeed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Trail")
	float StartSpeed = 600.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Trail")
	float StopSpeed = 380.f;

	/** 붓 몸통이 칼끝부터 칼날을 덮는 비율: 일반 / 각성, 타수가 오를수록 넓어짐 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Trail")
	float TrailCoverage = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Trail")
	float AwakenTrailCoverage = 0.92f;

	/** 붓 바깥 가장자리를 칼끝보다 더 뻗는 길이(cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Trail")
	float TipExtend = 16.f;

	/** 콤보 몽타주는 적중 시점 앞 StrikeLead초부터 뒤 StrikeTail초까지만 궤적을 그림 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Trail")
	float StrikeLead = 0.22f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Trail")
	float StrikeTail = 0.1f;

	/** 궤적 수명(초): 일반 / 각성, 5타는 1.4배 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Trail")
	float TrailLife = 0.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Trail")
	float AwakenTrailLife = 0.26f;

	/** 적중 먹의 수명 · 크기 배율 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Impact")
	float ImpactLifeScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Impact")
	float ImpactSizeScale = 1.f;

	/** 역경직 길이 배율 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Impact")
	float HitStopScale = 1.f;

	/** 맞은 적 떨림 폭(cm), 5타는 1.8배 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Impact")
	float ShakeAmplitude = 5.f;

	/** 적 번쩍임 길이(초), 5타는 1.4배 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BasicAttackFX|Impact")
	float FlashTime = 0.11f;

	/** 시험용 적중 횟수 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BasicAttackFX|Debug")
	int32 HitEvents = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BasicAttackFX|Debug")
	int32 SwingEvents = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BasicAttackFX|Debug")
	int32 LeadSamples = 0;
	int32 EdgeEvents = 0;
	int32 GroundEvents = 0;
	int32 AirChips = 0;
	int32 GroundFilaments = 0;
	int32 WingEvents = 0;
	int32 WashSprays = 0;
	int32 ContactReturns = 0;
	int32 PoseEvents = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BasicAttackFX|Debug")
	int32 FinisherCuts = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BasicAttackFX|Debug")
	int32 HitStops = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BasicAttackFX|Debug")
	int32 HitFlashes = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BasicAttackFX|Debug")
	int32 HitShakes = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BasicAttackFX|Debug")
	int32 ShakeFrames = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BasicAttackFX|Debug")
	int32 SuppressedTeamTrails = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BasicAttackFX|Debug")
	int32 LiveTrailSamples = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BasicAttackFX|Debug")
	int32 LiveSprites = 0;

private:
	TWeakObjectPtr<AActor> LastInkTarget;
	uint64 LastInkFrame = MAX_uint64;
	UFUNCTION()
	void HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	void HandleActorSpawned(AActor* Actor);
	void Watch(AActor* Actor);
	ETGMeleeKind CurrentMeleeKind(int32& OutIndex, int32& OutCount) const;
	bool IsAwakened() const;
	bool IsFinalAttacking() const;
	UAnimMontage* MontageProperty(FName Name) const;
	void CollectHitTimes(const UAnimMontage* Montage, TArray<float>& Out) const;
	bool InStrikeWindow(const UAnimMontage* Montage, const TArray<float>& Times) const;

	void UpdateTrail(float Dt);
	FTGBladePose ReadBladePose() const;
	void UpdateBladeSweep(float WorldDt);
	ATGFreeInkSlash* AcquireInkSlash();
	void UpdateInkSlashes(float WorldDt, const FTGBladePose& Pose, UAnimMontage* Combo, int32 Stage, bool bAwake);
	UPROPERTY()
	TArray<TObjectPtr<ATGFreeInkSlash>> FreeSlashes;
	TWeakObjectPtr<ATGFreeInkSlash> GuidedSlash;
	TWeakObjectPtr<UAnimMontage> CueMontage;
	int32 LastInkCue = INDEX_NONE;
	float GuideEndPosition = 0.f, GuideCutPosition = 0.f, GuideMontageRate = 1.f;
	float PreviousComboPosition = 0.f;
	FTGMeasuredSweep BladeSweep;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> SweepMesh;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> SweepMaterial;
	bool bMeasuredSockets = false;

	struct FPendingCut
	{
		FVector Point;
		FVector View;
		int32 Stage;
		bool bAwake;
	};

	TArray<FPendingCut> PendingCuts;
	FTGBasicInkStrokeField InkField;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> InkMesh;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> InkMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> AwakeSilverContact;

	void CapturePoseEcho(bool bAwake);
	void FadePoseEcho(float Dt);
	void TryGroundWake(const FVector& Tip, int32 Index, bool bAwake);
	bool FindFloor(const FVector& Center, float Down, FHitResult& Hit) const;
	void AddGroundSprite(const FTGInkSprite& Sprite);
	void ShedBladeInk(const FVector& Start, const FVector& End, const FVector& Blade, int32 Index, bool bAwake);
	float TravelToNextChip = 0.f;
	void BuildTrail();
	void SpawnImpact(AActor* Target, int32 Index, int32 Count, ETGMeleeKind Kind, bool bAwake);
	void UpdateSprites(float Dt);
	void BuildSprites();
	void StartHitStop(AActor* Target, float Duration, float AttackerScale, float Shake);
	void UpdateHitStop();
	void RestoreAllHitStops();
	void StartHitFlash(AActor* Target, bool bAwake, float Duration);
	void UpdateHitFlashes();
	void RestoreAllHitFlashes();
	void SuppressTeamTrails();
	void PlayRandom(const TArray<TObjectPtr<USoundBase>>& Sounds, float Volume, float PitchCents);
	void LoadDefaults();

	UPROPERTY()
	TObjectPtr<ATGPlayerCharacter> Player = nullptr;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Sword = nullptr;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> TrailMesh = nullptr;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> HitMesh = nullptr;
	UPROPERTY()
	TObjectPtr<UAnimMontage> BasicMontage = nullptr;
	UPROPERTY()
	TObjectPtr<UAnimMontage> AwakenMontage = nullptr;
	UPROPERTY()
	TObjectPtr<UAnimMontage> DashMontage = nullptr;
	UPROPERTY()
	TObjectPtr<UAnimMontage> ForwardMontage = nullptr;
	UPROPERTY()
	TObjectPtr<UAnimMontage> CounterMontage = nullptr;

	/** 덮어 그리는 동안 붙잡아 두는 번쩍임 재질 인스턴스 */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> FlashInstances;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> EchoMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> GroundWakeMaterial;
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> EdgeSounds;
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> DeepEdgeSounds;
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> AwakeEdgeSounds;
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> GroundSounds;
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> LongEdgeSounds;
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> TouchReturnSounds;
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> ReferenceHitSounds;

	int32 LastAccentStage = INDEX_NONE;
	bool bPlayedEdge = false;
	UPROPERTY()
	TObjectPtr<class UPoseableMeshComponent> PoseEcho;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> PoseMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PoseMID;
	float PoseLife = 0.f;
	float PoseAge = 0.f;
	bool bBrushedGround = false;

	TArray<FTGBladeSample> Samples;
	TArray<FTGInkSprite> Sprites;
	TArray<FTGHitStopEntry> HitStopped;
	TArray<FTGHitFlashEntry> Flashes;
	TSet<TWeakObjectPtr<AActor>> Watched;
	FDelegateHandle SpawnHandle;

	float BladeTipY = 0.f;
	float BladeHiltY = 0.f;
	FVector PrevTip = FVector::ZeroVector;
	FVector SwingDir = FVector::RightVector;
	bool bHavePrevTip = false;
	bool bEmitting = false;
	double LastHitSoundTime = -10.0;
	int32 ExtraHitSoundsThisWindow = 0;
	uint64 LastHitStopFrame = 0;
	int32 Variation = 0;
	int32 StrokeCounter = 0;
	bool bFinisherCutPlayed = false;
	int32 LastSoundPick = -1;
	TArray<float> BasicHitTimes;
	TArray<float> AwakenHitTimes;
};
