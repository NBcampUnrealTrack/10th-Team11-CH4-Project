#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "Animation/AnimInstance.h" 
#include "TGGameInstance.h"
#include "TGPlayerCharacter.generated.h"

class UAnimMontage;
class USoundBase;
class ATGKunaiProjectile;
class UTGEquipmentComponent;
class UBoxComponent;
class UAudioComponent;
struct FTGMontageSound
{
	TWeakObjectPtr<UAnimMontage> Montage;
	TWeakObjectPtr<UAudioComponent> Audio;
};
// 체력 변경 이벤트
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnHealthChanged,
	float, CurrentHealth,
	float, MaxHealth
);

// 스킬 쿨타임 변경 이벤트
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FOnSkillCooldownChanged,
	uint8, SkillSlot,
	float, RemainingTime,
	float, TotalCooldown
);
// 각성상태 전환 이벤트
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAwakeningStateChanged, bool, bAwakened);
UCLASS()
class TAEGEUK_API ATGPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	ATGPlayerCharacter();

	// 전투 연출(CombatFX) 연결점: 파이널 시작 때 화면 안 대상 고정, 관통 검기가 피해를 대신 넣음
	FSimpleDelegate OnFinalTargetLock;
	FSimpleDelegate OnPiercingFinalRelease;
	// 파이널 피해를 대상 하나에 한 번 넣음(일반 몹 · 보스 공식은 ApplyFinalAttackDamage와 같음). 체력이 실제로 줄었으면 true
	bool DamageFinalTarget(AActor* Target);
	// R 각성 연출이 각성 몽타주 · 소리 · 타이머를 직접 다룸
	friend class UTGInkAwakeningFX;



protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 플레이어 이동 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> MoveAction;

	// 플레이어 입력 매핑 컨텍스트
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputMappingContext> DefaultMappingContext;

	// 회피 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> DodgeAction;

	// 패링 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> ParryAction;

	// 패링 스테미나 소모량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float ParryStaminaCost = 30.f;

	// Q 발도 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> DrawSwordAction;

	// 쿠나이 입력
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> KunaiAction;

	// R 각성 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> AwakeningAction;

	// V 호리병 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> HealAction;

	// 발도 돌진 거리
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Skill")
	float DrawSwordDistance = 1000.f;

	// 발도 돌진 시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Skill")
	float DrawSwordDuration = 0.15f;

	// 발도 공격 배율
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Skill")
	float DrawSwordDamageMultiplier = 2.5f;

	// 발도 쿨타임
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Skill")
	float DrawSwordCooldown = 6.f;

	// 발도 몽타주
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Skill|Animation")
	TObjectPtr<UAnimMontage> DrawSwordMontage;

	// 발도 사운드
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Skill|Sound")
	TObjectPtr<USoundBase> DrawSwordSound;

	// 쿠나이 몽타주 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Animation")
	TObjectPtr<UAnimMontage> KunaiMontage;

	// 쿠나이 사운드
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Animation")
	TObjectPtr<USoundBase> KunaiSound;

	// 각성 몽타주 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Animation")
	TObjectPtr<UAnimMontage> AwakeningMontage;

	// 각성 사운드
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Animation")
	TObjectPtr<USoundBase> AwakeningSound;

	// 파이널 어택 몽타주 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Animation")
	TObjectPtr<UAnimMontage> FinalAttackMontage;

	// 파이널 어택 사운드
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Animation")
	TObjectPtr<USoundBase> FinalAttackSound;


	// 쿠나이 투사체 클래스
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Skill")
	TSubclassOf<ATGKunaiProjectile> KunaiProjectileClass;

	// 쿠나이 설정
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Skill")
	float KunaiCooldown = 6.f;

	// 각성 자원 설정
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Awakening")
	float CurrentQi = 0.f;

	// Qi 충전량 설정
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Awakening")
	float BasicAttackQiGain = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Awakening")
	float KunaiQiGain = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Awakening")
	float DrawSwordQiGain = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Awakening")
	float DodgeQiGain = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Awakening")
	float ParryQiGain = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Awakening")
	float MaxQi = 100.f;

	// 각성 지속 시간 설정
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Awakening")
	float AwakeningBaseDuration = 60.f;

	// 검기 충전 시 각성 지속 시간 추가
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Awakening")
	float AwakeningExtensionPerEnergy = 3.f;

	// 각성 상태
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Awakening")
	bool bIsAwakened = false;

	// 파이널 어택 실행 중 여부
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Awakening")
	bool bIsFinalAttacking = false;

	// 검기 설정
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Awakening")
	float CurrentSwordEnergy = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Awakening")
	float MaxSwordEnergy = 3.f;

	// 발도 실행 함수
	void DrawSword();

	// 발도 종료 후 카메라 회전
	bool bIsDrawSwordCameraTurning = false;
	float DrawSwordCameraTurnElapsed = 0.f;
	float DrawSwordCameraTurnDuration = 0.18f; // 초
	float DrawSwordCameraStartYaw = 0.f;

	// 발도 공격 적중 여부
	bool bDrawSwordHit = false;

	// 발도 중 적 충돌 무시 설정
	void SetDrawSwordEnemyCollisionIgnored(bool bIgnore);

	// 발도 쿨타임 남은 시간
	float DrawSwordCooldownRemainingTime = 0.f;

	// 발도 돌진 무적 시간
	float DrawSwordInvincibleRemainingTime = 0.f;

	// 발도 돌진 방향
	FVector DrawSwordDirection = FVector::ZeroVector;

	// 발도 돌진 시작 위치
	FVector DrawSwordStartLocation = FVector::ZeroVector;

	// 발도 돌진 경과 시간
	float DrawSwordElapsedTime = 0.f;

	// 발도 돌진 중 여부
	bool bIsDrawingSword = false;

	// 발도 공격 대기 시간
	float DrawSwordAttackDelayRemainingTime = 0.f;

	// 발도 공격 대기 중 여부
	bool bDrawSwordAttackPending = false;

	// 발도 공격 판정 함수
	void ApplyDrawSwordDamage();

	// 쿠나이 쿨타임 남은 시간
	float KunaiCooldownRemainingTime = 0.f;

	// 연속 발사 관리
	int32 KunaiShotsRemaining = 0;
	FTimerHandle KunaiThrowTimerHandle;

	// 쿠나이 투척 중 여부
	bool bIsThrowingKunai = false;

	// 쿠나이 발사 함수
	void ThrowKunai();
	void OnKunaiMontageEnded(UAnimMontage* Montage, bool bInterrupted);
	void SpawnKunai();

	// 화면 중앙 기준으로 쿠나이 타깃 탐색
	AActor* FindKunaiTarget() const;

	// 호리병 설정
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Item")
	float HealAmountRatio = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Item")
	float HealDuration = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Item")
	float HealCooldown = 15.f; // 초

	// 호리병 사용 상태
	bool bIsHealing = false;
	float HealElapsedTime = 0.f;
	float HealCooldownRemainingTime = 0.f;
	float HealTotalAmount = 0.f;
	float HealOriginalWalkSpeed = 0.f;
	// 이번 호리병 회복을 이미 시작했는지 여부
	bool bHealConsumed = false;

	// 호리병 사용 함수
	void UseHealingPotion();

	// 카메라 시점 회전 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> LookAction;
public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;


	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInput	) override;

	// 피해 처리
	virtual float TakeDamage(
		float DamageAmount,
		FDamageEvent const& DamageEvent,
		AController* EventInstigator,
		AActor* DamageCauser
	) override;

	// 플레이어 이동 처리
	void Move(const struct FInputActionValue& Value);

	// 카메라 시점 회전 처리
	void Look(const FInputActionValue& Value);

	// 회피 이동 거리
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float DodgeDistance = 600.f;

	// 회피 이동 시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float DodgeDuration = 0.25f;

	// 일반 회피 스테미나 소모량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float DodgeStaminaCost = 20.f;

	// 2초 이내 재회피 스테미나 소모량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float RepeatedDodgeStaminaCost = 40.f;
	// 랜덤 데미지용
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float RandomDamageValue = 0.1f;
	// 현재 체력
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Combat")
	float CurrentHealth = 100.f;

	// 체력 변경 이벤트
	UPROPERTY(BlueprintAssignable, Category = "Character|Combat")
	FOnHealthChanged OnHealthChanged;

	// 스킬 쿨타임 변경 이벤트
	UPROPERTY(BlueprintAssignable, Category = "Character|Skill")
	FOnSkillCooldownChanged OnSkillCooldownChanged;
	// 각성 상태 전환 이벤트 
	UPROPERTY(BlueprintAssignable, Category = "Character|Awakening")
	FOnAwakeningStateChanged OnAwakeningStateChanged;
	// 사망 상태
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Combat")
	bool bIsDead = false;

	// 피격 후 무적 남은 시간
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Combat")
	float HitInvincibleRemainingTime = 0.f;

	// 피격 후 무적 지속 시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float HitInvincibleDuration = 0.5f;

	// 부활까지 대기 시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float RespawnDelay = 3.f;
	// 사망 뒤 저절로 부활할지 (끄면 사망 화면에서 Space 부활 · F 마을로를 고름)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	bool bAutoRespawn = false;
	// 사망 애니메이션 몽타주
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Animation")
	TObjectPtr<UAnimMontage> DeathMontage = nullptr;

	// 게임 시작 시 캐릭터 위치 저장
	FTransform StartTransform;

	// 부활 타이머 핸들
	FTimerHandle RespawnTimerHandle;

	// 사망 후 부활 처리
	UFUNCTION()
	void RespawnPlayer();



	// 기본 최대 체력
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float BaseMaxHealth = 100.f;

	// 레벨당 최대 체력 증가량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float HealthPerLevel = 10.f;

	// 장비로 증가하는 최대 체력
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float BonusMaxHealth = 0.f;

	// 현재 최대 체력
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Combat")
	float MaxHealth = 100.f;

	// 재회피 판정 시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float DodgeRepeatInterval = 2.f;

	// 마지막 회피 시각
	float LastDodgeTime = -1000.f;

	// 패링 판정 지속시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float ParryDuration = 0.4f;

	// 일반 피격 경직 지속시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Hit")
	float HitStunDuration = 0.2f;

	// 강한 피격 경직 지속시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Hit")
	float HeavyHitStunDuration = 0.6f;

	// 현재 남은 경직 시간
	float HitStunRemainingTime = 0.f;

	// 회피 무적 지속시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float DodgeInvincibleDuration = 0.2f;

	// 저스트 회피 시간 감속 배율
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float JustDodgeTimeDilation = 0.1f;

	// 저스트 회피 시간 감속 지속 시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float JustDodgeSlowDuration = 1.0f;

	// 시간 감속 복구 타이머
	FTimerHandle JustDodgeTimerHandle;

	// 시간 감속 복구 함수
	void RestoreTimeDilation();

	// 기본 공격 진행 여부
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Combat")
	bool bIsAttacking = false;

	// 검 충돌 판정 박스
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Combat")
	TObjectPtr<UBoxComponent> SwordBox;

	// 기본 공격 판정 거리
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float BasicAttackRange = 300.f;

	// 공격력 스탯
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stats")
	float BaseAttackPower = 10.f;

	// 레벨업, 장비, 세트 효과 등으로 증가하는 공격력
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stats")
	float BonusAttackPower = 0.f;

	// 현재 최종 공격력 반환
	float GetCurrentAttackPower() const;
	float GetRandomizedDamage(float BaseDamage) const;
	// 현재 스테미나
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Combat")
	float CurrentStamina = 100.f;

	// 기본 최대 스테미나
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float BaseMaxStamina = 100.f;

	// 레벨당 최대 스테미나 증가량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float StaminaPerLevel = 5.f;

	// 반지로 증가하는 최대 스테미나
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float RingStaminaBonus = 0.f;

	// 현재 최대 스테미나
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Combat")
	float MaxStamina = 100.f;

	// 초당 스테미나 자연 회복량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float StaminaRecoveryRate = 2.f;

	// 기본 공격 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> BasicAttackAction;

	// 기본 공격 쿨타임
	//UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	//float BasicAttackCooldown = 0.5f;

	// 기본 공격 쿨타임 남은 시간
	//float BasicAttackCooldownRemainingTime = 0.f;

	// 회피 무적 남은 시간
	float DodgeInvincibleRemainingTime = 0.f;

	// 패링 남은 시간
	float ParryRemainingTime = 0.f;

	// 현재 패링의 성공 환급 처리 여부
	bool bParrySuccessHandled = false;
	bool bJustDodgeHandled = false;

	// 패링 성공 후 반격 가능 시간
	float CounterAttackRemainingTime = 0.f;

	// 반격 가능 여부
	bool bCounterAttackReady = false;

	// 반격 공격 진행 여부
	bool bCounterAttackActive = false;

	// 반격 가능 지속 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat")
	float CounterAttackWindow = 1.5f;

	// 반격 피해 배율
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat")
	float CounterAttackDamageMultiplier = 2.f;

	// 회피 및 패링 성공 누적 횟수
	int32 DodgeParrySuccessCount = 0;

	// 회피 진행 방향
	FVector DodgeDirection;

	// 회피 남은 시간
	float DodgeRemainingTime = 0.f;

	// 회피 및 패링 처리
	void Dodge();
	void Parry();

	// 현재 패링 중인지 확인
	bool IsParrying() const;

	// 패링 성공 처리
	void OnParrySuccess();

	// 회피 및 패링 성공 횟수 누적
	void AddDodgeParrySuccess();

	// 현재 회피 무적 상태인지 확인
	bool IsInvincible() const;

	// 피격 경직 적용
	void ApplyHitStun(
		float StunDuration,
		const FVector& KnockbackDirection = FVector::ZeroVector,
		float KnockbackStrength = 0.f,
		bool bInterruptMontage = true
	);

	// 기본 공격 처리 / 시도랑 판정 체크랑 나누었음
	void TryBasicAttack();
	int32 ApplyBasicAttack(float DamageScale = 1.f);
	struct FPendingBasicHit
	{
		int32 MontageInstanceID;
		float DamageScale;
		bool bFinalHit;
	};
	TArray<FPendingBasicHit> PendingBasicHits;
	FDelegateHandle PostActorTickHandle;
	void ResolvePendingBasicHits(UWorld* World, ELevelTick TickType, float DeltaSeconds);
	void FinishMeleeHit(int32 HitCount, bool bFinalHit);

	// 반격 전용 원형 공격 판정
	int32 ApplyCounterAttack(float DamageScale = 1.f);

	// 기 충전
	void AddQi(float Amount);

	// 쿠나이프로젝타일에서의 접근 권한
	float GetKunaiQiGain() const { return KunaiQiGain; }

	// 검기 충전
	void AddSwordEnergy(float Amount);

	// 각성 상태 시작
	void ActivateAwakening();

	// 각성 종료 처리
	void EndAwakening();

	// 파이널 어택 실행
	void ActivateFinalAttack();

	// 파이널 어택 종료 처리
	UFUNCTION()
	void EndFinalAttack();
	void OnFinalAttackMontageEnded(UAnimMontage* Montage, bool bInterrupted);
	// 파이널 어택 공격 판정
	void ApplyFinalAttackDamage();

	// 파이널 어택 실행 시 저장한 검기 게이지
	float FinalAttackSwordEnergy = 0.f;

	// 파이널 어택 공격 판정 노티파이 이름
	UPROPERTY(EditDefaultsOnly, Category = "Combat|FinalAttack")
	FName FinalAttackNotify = TEXT("FinalAttackHit");

	// 파이널 어택 임시 실행 시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Awakening")
	float FinalAttackDuration = 1.0f;

	// 파이널 어택 종료 타이머
	FTimerHandle FinalAttackTimerHandle;

	// 각성 종료 타이머
	FTimerHandle AwakeningTimerHandle;
	// 레벨업 시 스탯 갱신
	UFUNCTION()
	void OnPlayerLevelUp(int32 NewLevel);

	//회복하는 동안에만 표시할 호리병
	UPROPERTY(EditDefaultsOnly, Category = "Character|Item")
	FName GourdComponentTag = TEXT("Gourd");
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> GourdMesh;

#pragma region AnimVFXAndSFX
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	TObjectPtr<UAnimMontage> CounterAttackMontage; // 패리카운터 몽타주
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat", meta = (ClampMin = "1"))
	int32 CounterNextComboNumber = 3; 
	bool bComboAfterCounter = false; // 반격 직후 다음 기본공격을 지정 타수로 고정
	void StartCounterAttack();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|HitFX")
	TObjectPtr<class UNiagaraSystem> HitFX; // 적 타격시 나올 VFX
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|HitFX")
	FVector HitNiagaraScale = FVector(1.f); // 파티클 크기
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|HitFX")
	TObjectPtr<class UParticleSystem> HitParticle;  // 적 타격시 나올 파티클
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|HitFX")
	FVector HitParticleScale = FVector(1.f); // 파티클 크기
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|HitFX")
	TMap<FName, float> HitFXOffsetByTag;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|CameraShake")
	TSubclassOf<class UCameraShakeBase> BasicAttackEnemyHitShake; // 타격시 재생될 쉐이크
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	TArray<TObjectPtr<class USoundBase>> EnemyHitSounds;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	float EnemyHitVolume = 1.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	float EnemyHitPitch = 1.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	float EnemyHitRandomPitch = 0.1f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	int32 MaxEnemyHitSounds = 3;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	float EnemyHitSoundInterval = 0.06f; // 여러 적 타격시 사운드 간격
	void PlayEnemyHitSoundPick();
	void PlayEnemyHitSounds(int32 HitCount);
	void PlayHitFeedback(AActor* HitActor, const AActor* SourceActor = nullptr) const;
	void RegisterMontageSound(UAnimMontage* Montage, UAudioComponent* Audio); // 노티파이 사운드 등록

	UFUNCTION()
	void OnAnyMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted); // 몽타주 끊김 → 사운드 정지

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	float MontageSoundFadeOutTime = 0.1f; // 끊길 때 사운드 페이드 아웃 시간

	TArray<FTGMontageSound> ActiveMontageSounds;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	TArray<FName> BasicAttackMontages;// 콤보 공격 몽타주
	void BuildBasicAttackSections(); // 
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|CameraShake")
	TSubclassOf<class UCameraShakeBase> BasicAttackHitShake; // 기본 공격 쉐이크
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|CameraShake")
	TSubclassOf<class UCameraShakeBase> BasicAttackFinalHitShake; // 기본 공격 마지막 쉐이크
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|CameraShake")
	float BasicAttackShakeScale = 1.f;

	bool IsFinalBasicAttackHit(const FBranchingPointNotifyPayload& Payload) const; // 몽타주 내 마지막 Hit인지
	void PlayBasicAttackHitShake(bool bFinalHit) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	TObjectPtr<UAnimMontage> BasicAttackComboMontage; // 평샤ㅏㅇ시 콤보
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	TObjectPtr<UAnimMontage> AwakenAttackComboMontage; // 각성상태일 때, 기본공격 콤보

	void UpdateComboMontage(); // 기본공격 콤보 전환

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	TObjectPtr<UAnimMontage> DodgeAttackMontage; // 회피공격 몽타주
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat")
	float DodgeAttackInputWindow = 0.2f;
	bool bDodgeAttackUsed = false;
	bool bComboQueuedAfterDodgeAttack = false;

	bool CanDodgeAttack() const;
	void StartDodgeAttack();
	void OnDodgeAttackBlendingOut(UAnimMontage* Montage, bool bInterrupted);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	TObjectPtr<UAnimMontage> ForwardAttackMontage; // 전진공격 몽타주 (W + 좌클릭)

	void StartForwardAttack();

	UAnimMontage* GetActiveSpecialAttackMontage() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	FString RecoverySectionSuffix = TEXT("_Recovery"); // 기본공격 회복 몽타주, 접미사만 체크
	bool IsRecoverySection(FName SectionName) const; // 위 접미사 보고 회복중인지 판단할 함수
	bool IsInRecoverySection() const; // recovery 중인지  체크
	void BeginHealing();
	void OnHealMontageEnded(UAnimMontage* Montage, bool bInterrupted);
	// 회복 몽타주
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Item|Animation")
	TObjectPtr<UAnimMontage> HealMontage;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Item|Sound")
	TObjectPtr<USoundBase> HealSound;

	// 회복할 노티파이 이름
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Item|Animation")
	FName HealNotify = TEXT("HealStart");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	float RecoveryCancelBlendTime = 0.2f; // Recovery -> 이동 전환 시 블랜드 아웃 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	TObjectPtr<class UAnimMontage> BasicAttackMontage; // 현재 콤보 몽타주
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	FName BasicAttackNotify = TEXT("Hit"); // 몽타주 노티파이 이름
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	TObjectPtr<class USoundBase> BasicAttackSound; // 기본공격 실행 사운드
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	TObjectPtr<class USoundBase> BasicAttackHitSound; // 기본공격 타격시 사운드
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	TObjectPtr<class UAnimMontage> DodgeMontage; // 회피 몽타주
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	TObjectPtr<class USoundBase> DodgeSound; // 회피 사운드
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	TObjectPtr<class UAnimMontage> JustDodgeMontage; // 저스트 회피 몽타주
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	TObjectPtr<class USoundBase> JustDodgeSound; // 저스트 회피 사운드
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	TObjectPtr<class UAnimMontage> ParryMontage; // 패링 몽타주
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	TObjectPtr<class USoundBase> ParrySound; // 패링 사운드
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Animation")
	TObjectPtr<class UAnimMontage> SuccessParryMontage; // 패링 성공 몽타주
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat|Sound")
	TObjectPtr<class USoundBase> SuccessParrySound; // 패링 성공 사운드
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Animation")
	TObjectPtr<class UAnimMontage> HitReactMontage = nullptr; // 피격 몽타주 
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat")
	TObjectPtr<class USoundBase> HitReactSound; // 패링 성공 사운드
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Combat")
	int32 BasicAttackComboIndex = INDEX_NONE; // 이 전에 몇번째 콤보였는지 체크 (Index_None = 없음)
	
	int32 QueuedComboIndex = INDEX_NONE; // 다음 콤보 공격 예약을 한 콤보공격 색션의 번호 (IndexNone = 없음)
	int32 GetBasicAttackIndex() const; // 위 변수 Getter
	FName GetBasicAttackSection() const; // 현재 재생중인 공격 몽타주 색션 getter

	// 콤보 이어질 시간 초
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Combat")
	float ComboResetTime = 1.0f;

	// 마지막으로 기본 공격한 시간 체크
	float LastBasicAttackInputTime = -1000.f;

	// 지정한 타부터 기본 공격 몽타주 재생
	void StartBasicAttack(int32 Index);

	// 콤보 섹션의 복귀 섹션 이름 (Attack1 → Attack1_Recovery)
	FName GetRecoverySectionName(int32 Index) const;

	// 기본 공격 3타 끝나면 콤보 초기화
	void OnBasicAttackEnd(UAnimMontage* Montage, bool bInterrupted);
	//몽타주랑 사운드 재생
	void PlayEffects(class UAnimMontage* Montage, class USoundBase* Sound, float PlayRate = 1.f);
	//몽타주 노티파이 신호 수신
	UFUNCTION()
	void OnMontageNotifyBegin(FName NotifyName, const FBranchingPointNotifyPayload& BranchingPointPayload);

	bool CanMove() const; // 몽타주 중 움직임 판정

	// 방향키 최초 입력 상태 저장
	bool bMoveForwardPressed = false;  // W
	bool bMoveBackwardPressed = false; // S
	bool bMoveLeftPressed = false;     // A
	bool bMoveRightPressed = false;    // D

	bool IsAwakeningMontagePlaying() const; // 각성 몽타주 재생 여부
	FVector MoveInputDirection = FVector::ZeroVector; // 못 움직일 때 누르고 있는 입력 방향 저장용
	void StopMoveInput(); // 이동키 땠을 때 초기화
#pragma endregion
#pragma region Equipments
	public:
		UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Components|Equip")
		TObjectPtr<UTGEquipmentComponent> EquipmentComponent;

		UFUNCTION(Exec)
		void DebugEquip(FName ItemID);
	private:
		UFUNCTION()
		void HandleEquipChanged();
		UFUNCTION()
		void RecalcStats();
#pragma endregion

};
