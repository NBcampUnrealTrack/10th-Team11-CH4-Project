#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EnemyCharacter.generated.h"

class UAnimMontage;
class UBehaviorTree;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraComponent;
class UNiagaraSystem;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEnemyAttackFinished, bool, bInterrupted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEnemyDied, AEnemyCharacter*, Enemy);

UENUM(BlueprintType)
enum class EEnemyDashKind : uint8
{
	None,
	Backstep,
	Knockback,
	// 공격 중에 타깃 쪽으로 파고드는 돌진.
	Lunge
};

UENUM(BlueprintType)
enum class EEnemyMovePace : uint8
{
	Run,
	Strafe
};

// 공격권을 기다리는 동안 타깃 주변 링에서 움직이는 방식. 적 종류마다 성격이 달라서 BP에서 바꾼다.
USTRUCT(BlueprintType)
struct FEnemySpacingSettings
{
	GENERATED_BODY()

	// 원 돌기를 시작할 때마다 이 범위에서 반경을 골라 무리가 한 줄로 겹치지 않게 한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Spacing")
	float PreferredDistanceMin = 380.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Spacing")
	float PreferredDistanceMax = 480.f;

	// 타깃을 보며 옆걸음질할 때 속도. 빠르면 발이 미끄러져 보인다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Spacing")
	float StrafeSpeed = 180.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Spacing")
	float CircleTimeMin = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Spacing")
	float CircleTimeMax = 2.5f;

	// 빠지자마자 다시 덤비지 않게 원 돌기를 이만큼은 한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Spacing")
	float MinCircleTimeBeforeEngage = 0.6f;

	// 원을 돌지 않고 제자리에서 응시할 확률.
	UPROPERTY(EditAnywhere, Category = "Enemy|Spacing")
	float HoldStillChance = 0.25f;

	// 응시 중에는 링에서 이만큼 벗어나야 자리를 고친다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Spacing")
	float HoldTolerance = 60.f;

	// 링보다 이만큼 멀면 옆걸음질 대신 진행 방향을 보며 달려서 돌아온다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Spacing")
	float FarRunMargin = 300.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Spacing")
	float RepathInterval = 0.35f;
};

// 일반 적 기본 클래스. 플레이어를 쫓아가 근접 공격한다.
// 적 종류는 이 클래스를 부모로 BP를 만들고 수치와 몽타주만 바꾼다.
// AI는 서버에서만 돌고, 피해와 사망 판정도 서버에서만 한다.
UCLASS()
class TAEGEUK_API AEnemyCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AEnemyCharacter();

	// 공격을 시작한다. 시작했으면 true. 끝나는 시점은 OnAttackFinished로 알린다. 서버 전용.
	// 공격이 여러 종류인 적(중간보스)은 여기서 어떤 공격을 할지 고른다.
	UFUNCTION(BlueprintCallable, Category = "Enemy")
	virtual bool TryAttack(AActor* Target);

	// 사거리, 공격 중 여부, 사망 여부를 확인한다.
	UFUNCTION(BlueprintPure, Category = "Enemy")
	virtual bool CanAttack(const AActor* Target) const;

	// 기본 공격 말고 하나 더 가진 공격(돌격병의 돌진). BT가 조건을 보고 골라 쓴다. 없는 적은 쓸 수 없다고 답한다. 서버 전용.
	virtual bool CanSpecialAttack(const AActor* Target) const { return false; }
	virtual bool TrySpecialAttack(AActor* Target) { return false; }

	UFUNCTION(BlueprintCallable, Category = "Enemy")
	void CancelAttack();

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsAttacking() const { return bAttacking; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsDead() const { return bDead; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	float GetAttackRange() const { return AttackRange; }

	// Health는 복제되지 않으므로 서버에서 읽은 값만 정확하다.
	UFUNCTION(BlueprintPure, Category = "Enemy|Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Enemy|Health")
	float GetMaxHealth() const { return MaxHealth; }

	// 맞을 때 자기 피격 이펙트를 직접 띄우는 적이면 true. 때린 쪽이 이펙트를 겹쳐 띄우지 않도록 묻는다.
	bool HasHitEffect() const { return HitEffect != nullptr; }

	// 체력과 공격력에 곱한다. 같은 적을 퀘스트에 따라 약하게 내려는 스폰 쪽이 BeginPlay 전에 부른다.
	virtual void ScaleStats(float HealthScale, float DamageScale);

	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	// 패링 성공 시 피해 없이 경직 적용
	void ApplyParryStagger(AController* EventInstigator, AActor* DamageCauser);

	// 아래는 BT 노드와 컨트롤러가 쓰는 서버 전용 함수다.
	// 새 공격권을 잡아도 되는 상태인지. 공격·대시 중이거나 재진입 쿨 중이면 false.
	bool CanEngage() const;
	void StartEngageCooldown();

	// 사거리보다 조금 안쪽까지 붙어야 공격 시작 순간 타깃이 살짝 움직여도 사거리 안에 남는다.
	bool IsInStrikeRange(const AActor* Target) const;
	float GetStrikeRange() const { return AttackRange * ApproachRangeRatio; }

	// 확률로 타깃 반대쪽 대각선 뒤로 백스텝한다. 시작했으면 true.
	bool TryDisengage(const AActor* Target);

	// Threat가 이쪽을 보고 휘두르기 시작했을 때 확률로 백스텝해 피한다. 공격, 대시, 경직 중에는 피하지 않는다. 시작했으면 true.
	bool TryEvade(const AActor* Threat);

	bool IsDashing() const { return CurrentDashKind != EEnemyDashKind::None; }

	// 타깃이 RetreatDistance 안으로 파고들었고 지금 물러날 수 있는 상태인지. 공격이나 대시 중에는 물러나지 않는다.
	bool ShouldRetreatFrom(const AActor* Target) const;
	void StartRetreatCooldown();

	// 타깃까지 지형에 막히지 않고 던질 수 있는지. 다른 폰은 막힌 것으로 치지 않는다.
	bool HasLineOfSightTo(const AActor* Target) const;

	// OnlyKind가 None이면 종류와 상관없이 멈춘다.
	void StopDash(EEnemyDashKind OnlyKind = EEnemyDashKind::None);

	void SetMovePace(EEnemyMovePace Pace);

	int32 GetAttackSlotCost() const { return AttackSlotCost; }
	float GetEngageMaxDistance() const { return EngageMaxDistance; }
	float GetInterruptedSlotHoldTime() const { return InterruptedSlotHoldTime; }
	float GetApproachTimeout() const { return ApproachTimeout; }
	float GetDetectRadius() const { return DetectRadius; }
	UBehaviorTree* GetBehaviorTreeOverride() const { return BehaviorTreeOverride; }
	const FEnemySpacingSettings& GetSpacing() const { return Spacing; }
	bool ShouldDrawDebug() const { return bDrawDebug; }

	UPROPERTY(BlueprintAssignable, Category = "Enemy")
	FOnEnemyAttackFinished OnAttackFinished;

	// 서버에서만 불린다. 웨이브 클리어 집계 같은 데 쓴다.
	UPROPERTY(BlueprintAssignable, Category = "Enemy")
	FOnEnemyDied OnDied;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 공격 범위 표시가 차오르는 동안에만 켜진다.
	virtual void Tick(float DeltaSeconds) override;

	// 자식 생성자에서 부른다. 종류 태그를 기본값(Melee)에서 그 종류의 것으로 바꾼다. Enemy 태그는 그대로 둔다.
	void SetEnemyTypeTag(FName TypeTag);

	// 예비동작 동안 바닥에 그릴 판정 모양. 표시하지 않는 적은 false를 돌려준다. 서버 전용.
	// OutHalfWidth가 0보다 크면 부채꼴 대신 발밑에서 정면으로 뻗는 길이 OutRadius의 직사각형을 그린다.
	virtual bool GetAttackIndicatorShape(float& OutRadius, float& OutHalfAngle, float& OutHalfWidth) const;

	// 떠 있는 범위 표시의 모양만 바꾼다. 채움과 남은 시간은 그대로 둔다. 이 머신에서만 바뀐다.
	void SetAttackIndicatorShape(float Radius, float HalfAngle, float HalfWidth);

	virtual void HideAttackIndicator();

	// 예비동작 동안 몸에 붙여 트는 이펙트를 고른다. 공격 종류마다 다른 적은 Variant로 가른다.
	// 모든 머신에서 불리므로 BP 기본값처럼 어디서나 같은 값만 돌려준다.
	virtual void GetWindupEffectSetup(uint8 Variant, UNiagaraSystem*& OutEffect, FName& OutSocket, FTransform& OutTransform) const;

	// 지금 시작하는 공격이 쓸 Variant. 서버 전용.
	virtual uint8 GetWindupEffectVariant() const { return 0; }

	// 아래 BP 이벤트는 모든 머신에서 불린다. 데칼, 사운드, 이펙트 같은 연출만 붙인다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|Telegraph")
	void BP_OnTelegraphStarted(float WindupTime);

	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|Telegraph")
	void BP_OnTelegraphEnded();

	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|Disengage")
	void BP_OnDash(EEnemyDashKind Kind, FVector Direction);

	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|Stagger")
	void BP_OnHitReact(bool bStaggered);

	// 아래는 공격 흐름을 바꾸는 자식 클래스용이다. 서버 전용.
	// 예비동작이 끝나면 불린다. 판정을 내고 FinishAttack을 예약한다.
	virtual void DoAttackHit();
	void FinishAttack(bool bInterrupted);

	// 정면 부채꼴 안의 플레이어(와 등록된 테스트 더미)에게 피해를 준다. 맞은 수를 돌려준다.
	int32 ApplyAttackHit(float Radius, float HalfAngle, float Damage);

	bool StartDash(const FVector& Direction, float Distance, float Duration, EEnemyDashKind Kind, float MinDistance);

	// 신호가 유실되면 맞는 게 억울해지므로 Reliable로 보낸다.
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_SetTelegraph(bool bActive, float WindupTime);

	FTimerHandle AttackHitTimer;
	FTimerHandle AttackEndTimer;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Health")
	float MaxHealth = 100.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Enemy|Health")
	float Health = 0.f;

	// 이 거리 안에 타깃이 있어야 공격을 시작한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackRange = 200.f;

	// 공격 시작부터 판정까지(초). 몽타주에서 휘두르는 순간에 맞춘다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackHitDelay = 0.6f;

	// 판정 뒤 다음 행동까지(초). 다음 공격까지의 틈이 된다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackRecoveryTime = 0.7f;

	// 예비동작에 더하는 랜덤 시간(초). 여러 마리의 타격 박자가 똑같아지지 않게 한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackWindupJitter = 0.1f;

	// 판정 이 시간(초) 전부터 방향을 고정한다. 그 뒤에 옆으로 피하면 빗나간다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackFocusLockTime = 0.2f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackHitRadius = 180.f;

	// 정면 기준 반각(도). 180이면 전방위.
	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackHitHalfAngle = 60.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackDamage = 10.f;

	// 패턴으로 공격하는 자식 클래스도 쓰는 값이라 Attack 묶음과 따로 둔다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Damage")
	TSubclassOf<UDamageType> AttackDamageTypeClass;

	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	TObjectPtr<UAnimMontage> AttackMontage;

	// 판정 순간 정면에 터뜨리는 이펙트. 모든 머신에서 보인다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	TObjectPtr<UNiagaraSystem> AttackHitEffect;

	// 적 기준 위치, 회전, 크기.
	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	FTransform AttackHitEffectTransform;

	// 이 거리 안의 플레이어를 새로 발견한다. 한 번 잡은 타깃은 멀어져도 놓치지 않는다.
	// Find Nearest Player 서비스가 읽는다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Detect")
	float DetectRadius = 3000.f;

	// 이 적이 돌릴 행동 트리. 비워두면 컨트롤러의 기본 트리(BT_Enemy)를 쓴다.
	UPROPERTY(EditAnywhere, Category = "Enemy|AI")
	TObjectPtr<UBehaviorTree> BehaviorTreeOverride;

	// 타깃이 이 거리 안으로 들어오면 물러난다. 0 이하면 물러나지 않는다.
	// 트리에 Enemy Should Retreat 가지가 있는 적만 쓴다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Retreat")
	float RetreatDistance = 0.f;

	// 한 번 물러난 뒤 다시 물러나기까지(초). 그동안은 붙어 있어도 공격한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Retreat")
	float RetreatCooldown = 3.f;

	// 플레이어 한 명의 공격권 상한(BP_EnemyAIController) 중 이 적이 차지하는 양. 거한은 2로 두면 혼자 들어온다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	int32 AttackSlotCost = 1;

	// 이보다 먼 타깃에게는 공격권을 잡지 않는다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	float EngageMaxDistance = 900.f;

	// 공격을 마친 뒤 다시 공격권을 잡기까지(초). 범위 안에서 랜덤.
	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	float ReengageDelayMin = 1.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	float ReengageDelayMax = 2.f;

	// 경직이나 사망으로 끊겼을 때 공격권을 쥐고 있는 시간(초). 다음 적이 바로 덮치지 않게 한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	float InterruptedSlotHoldTime = 0.8f;

	// 이 시간(초) 안에 사거리에 못 들어가면 공격권을 내놓는다. 도망치는 플레이어를 끝없이 쫓지 않게 한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	float ApproachTimeout = 3.f;

	// AttackRange의 이 비율까지 붙은 뒤 공격한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	float ApproachRangeRatio = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Spacing")
	FEnemySpacingSettings Spacing;

	// 공격 뒤 백스텝할 확률. 실패하면 남아서 압박한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Disengage")
	float DisengageChance = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Disengage")
	float DisengageDistance = 250.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Disengage")
	float DisengageDuration = 0.3f;

	// 바로 뒤가 아니라 이 각도(도)만큼 비스듬히 빠진다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Disengage")
	float DisengageSideAngle = 30.f;

	// 구석이라 이보다 짧게밖에 못 빠지면 백스텝을 생략한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Disengage")
	float MinDashDistance = 60.f;

	// 이동은 루트 모션 소스가 하므로 몽타주의 루트 모션은 끈다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Disengage")
	TObjectPtr<UAnimMontage> BackstepMontage;

	// 노리던 타깃이 이쪽을 보고 휘두르기 시작할 때 백스텝으로 피할 확률. 0이면 피하지 않는다.
	// 빠지는 거리, 시간, 각도, 몽타주는 Disengage 값을 쓴다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Evade", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float EvadeChance = 0.f;

	// 타깃이 이 거리 안에서 휘두를 때만 피한다. 플레이어 공격이 닿는 거리보다 조금 길게 둔다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Evade")
	float EvadeRange = 330.f;

	// 한 번 피한 뒤 다시 피하기까지(초). 짧으면 때릴 수가 없다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Evade")
	float EvadeCooldown = 4.f;

	// 0 이하면 매 타격마다 경직된다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Stagger")
	float MaxPoise = 0.f;

	// 마지막 피격 뒤 이 시간(초)이 지나면 포이즈가 다시 가득 찬다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Stagger")
	float PoiseResetDelay = 2.f;

	// 켜면 공격 중에는 맞아도 끊기지 않고 플래시만 난다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Stagger")
	bool bSuperArmorWhileAttacking = false;

	UPROPERTY(EditAnywhere, Category = "Enemy|Stagger")
	float StaggerDuration = 0.5f;

	// 경직이 끝난 뒤 다시 경직될 수 없는 시간(초). 여럿이 연타해도 영구 경직이 되지 않게 한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Stagger")
	float StaggerCooldown = 0.2f;

	// 경직 중에 다시 맞으면 경직이 처음부터 다시 걸린다. 다만 첫 경직부터 이 시간(초)을 넘겨서는 이어지지 않는다.
	// 0 이하면 경직 중에는 다시 경직되지 않는다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Stagger")
	float MaxStaggerChainTime = 0.f;

	// 0보다 크면 평소 타격으로는 경직되지 않는다. 체력이 이 비율 이하로 처음 내려간 타격에만 슈퍼아머를 무시하고 한 번 경직된다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Stagger", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StaggerOnceHealthRatio = 0.f;

	// 0 이하면 넉백을 하지 않는다. 플레이어 쪽에서 넉백을 넣을 때 겹치지 않게 끌 수 있다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Stagger")
	float KnockbackDistance = 60.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Stagger")
	float KnockbackDuration = 0.12f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Stagger")
	TObjectPtr<UAnimMontage> HitReactMontage;

	// 피해를 입을 때마다 맞은 쪽 몸통에 터뜨리는 이펙트. 경직되지 않는 타격과 죽는 타격에도 나온다. 모든 머신에서 보인다.
	UPROPERTY(EditAnywhere, Category = "Enemy|HitEffect")
	TObjectPtr<UNiagaraSystem> HitEffect;

	// 예비동작 동안 메시에 덮어 그린다. 애니메이션이 없어도 공격 신호가 보이게 한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Telegraph")
	TObjectPtr<UMaterialInterface> TelegraphOverlayMaterial;

	UPROPERTY(EditAnywhere, Category = "Enemy|Telegraph")
	TObjectPtr<UMaterialInterface> HitFlashMaterial;

	UPROPERTY(EditAnywhere, Category = "Enemy|Telegraph")
	float HitFlashTime = 0.1f;

	// 예비동작 동안 몸에 붙여 트는 이펙트. 공격이 온다는 것을 미리 알린다. 판정 순간이나 공격이 끊기면 사그라든다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Telegraph")
	TObjectPtr<UNiagaraSystem> WindupEffect;

	// 메시에서 이펙트를 붙일 본이나 소켓. 비워두면 발밑(메시 원점)에 붙는다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Telegraph")
	FName WindupEffectSocket;

	// 붙인 자리 기준 위치, 회전, 크기. 메시 스케일을 탄다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Telegraph")
	FTransform WindupEffectTransform;

	// 예비동작 동안 바닥에 판정 모양으로 그리는 머티리얼. CosHalfAngle, Fill, Rect, RectAspect 파라미터를 받는다.
	// 비워두면 범위를 표시하지 않는다. 발밑 원처럼 깊이 테스트를 끈 반투명 머티리얼을 쓴다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Telegraph")
	TObjectPtr<UMaterialInterface> AttackIndicatorMaterial;

	// 발밑 원판에 입히는 머티리얼. 비워두면 그리지 않는다.
	// 풀에 가리지 않게 깊이 테스트를 끈 반투명 머티리얼을 쓴다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Visibility")
	TObjectPtr<UMaterialInterface> FootRingMaterial;

	// 캡슐 반경의 몇 배로 그릴지.
	UPROPERTY(EditAnywhere, Category = "Enemy|Visibility")
	float FootRingRadiusScale = 2.f;

	// 데칼은 풀에 그려지지 않아서 평면 메시로 깐다.
	UPROPERTY(VisibleAnywhere, Category = "Enemy|Visibility")
	TObjectPtr<UStaticMeshComponent> FootRingMesh;

	// 반경은 공격을 시작할 때마다 판정에 맞춰 바꾼다.
	UPROPERTY(VisibleAnywhere, Category = "Enemy|Telegraph")
	TObjectPtr<UStaticMeshComponent> AttackIndicatorMesh;

	// 비워두면 래그돌로 쓰러진다.
	// 몽타주의 Enable Auto Blend Out을 꺼야 끝난 뒤 쓰러진 자세로 남는다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Death")
	TObjectPtr<UAnimMontage> DeathMontage;

	// 죽은 뒤 사라질 때까지(초).
	UPROPERTY(EditAnywhere, Category = "Enemy|Death")
	float CorpseLifeSpan = 5.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Debug")
	bool bDrawDebug = false;

private:
	void Die();
	void LockAttackFacing();
	void HandleDashEnd();
	void ApplyHitReaction(AController* EventInstigator, AActor* DamageCauser, float Damage);
	void RestoreOverlay();

	// 공격마다 몽타주가 다른 적이 있어서 몽타주를 같이 보낸다.
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayAttackMontage(UAnimMontage* Montage);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_StopAttackMontage(UAnimMontage* Montage);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Die();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayDash(EEnemyDashKind Kind, FVector_NetQuantizeNormal Direction);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayHitReact(bool bStaggered);

	// 죽는 타격에도 보여야 해서 Multicast_PlayHitReact와 따로 보낸다.
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayHitEffect(FVector_NetQuantizeNormal ToAttacker);

	// 끄는 쪽은 Multicast_SetTelegraph(false)가 같이 한다.
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_ShowAttackIndicator(float Radius, float HalfAngle, float HalfWidth, float Duration);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayAttackHitEffect();

	// 대비하라는 신호라서 유실되지 않게 Reliable로 보낸다. 끄는 쪽은 Multicast_SetTelegraph(false)가 같이 한다.
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_PlayWindupEffect(uint8 Variant);

	void StopWindupEffect();

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> AttackIndicatorDynamicMaterial;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> WindupEffectComponent;

	double IndicatorStartTime = 0.0;
	float IndicatorDuration = 0.f;

	FTimerHandle AttackLockTimer;
	FTimerHandle DashEndTimer;
	FTimerHandle HitFlashTimer;

	double NextEngageTime = 0.0;
	double NextRetreatTime = 0.0;
	double NextEvadeTime = 0.0;
	double NextStaggerTime = 0.0;
	double StaggerEndTime = 0.0;
	double StaggerChainStartTime = 0.0;
	bool bHealthStaggerUsed = false;
	double LastPoiseHitTime = -1.0e9;
	float Poise = 0.f;

	// BP에서 정한 MaxWalkSpeed를 달리기 속도로 쓴다.
	float RunSpeed = 400.f;

	uint16 DashSourceId = 0;
	EEnemyDashKind CurrentDashKind = EEnemyDashKind::None;

	bool bAttacking = false;
	bool bDead = false;

	// 각 머신이 멀티캐스트로 직접 켜고 끈다. 서버에서도 바로 실행되므로 서버 판단에도 쓴다.
	bool bTelegraphVisible = false;
};
