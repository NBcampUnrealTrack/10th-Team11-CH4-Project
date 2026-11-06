
#include "CheonmaHealthComponent.h"

// AI와 Blackboard
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BrainComponent.h"

// 액터 및 데미지
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"

// 월드 및 타이머
#include "Engine/World.h"
#include "TimerManager.h"

// =====================================================
// 생성자
// =====================================================

UCheonmaHealthComponent::UCheonmaHealthComponent()
{
	// 피해 이벤트 기반으로 동작하므로 Tick 불필요
	PrimaryComponentTick.bCanEverTick = false;
}

// =====================================================
// BeginPlay
// =====================================================

void UCheonmaHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();

	if (!IsValid(Owner) || !Owner->HasAuthority())
	{
		return;
	}

	// BP BeginPlay에서 HP를 초기화할 필요가 없다.
	CurrentHP = FMath::Max(1.0f, MaxHP);
	CurrentPhase = 1;
	bIsDead = false;
	bPhaseTransitionPending = false;

	// Unreal의 일반 피해 이벤트를 구독한다.
	// ApplyDamage가 천마를 대상으로 호출되면 실행된다.
	Owner->OnTakeAnyDamage.AddUniqueDynamic(
		this,
		&UCheonmaHealthComponent::HandleOwnerDamaged
	);

	// Blackboard가 이미 준비됐다면 즉시 동기화한다.
	// 아직 없다면 준비될 때까지 짧게 재시도한다.
	InitializeBlackboard();

	UE_LOG(LogTemp, Warning,
		TEXT("[CheonmaHealth] BeginPlay HP=%.1f Phase=%d"),
		CurrentHP, CurrentPhase);
}

// =====================================================
// EndPlay
// =====================================================

void UCheonmaHealthComponent::EndPlay(
	const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(
			BlackboardInitTimerHandle
		);
	}

	if (AActor* Owner = GetOwner())
	{
		Owner->OnTakeAnyDamage.RemoveDynamic(
			this,
			&UCheonmaHealthComponent::HandleOwnerDamaged
		);
	}

	Super::EndPlay(EndPlayReason);
}

// =====================================================
// Blackboard 가져오기
// =====================================================

UBlackboardComponent*
UCheonmaHealthComponent::GetBossBlackboard() const
{
	// const APawn*으로 선언하면 이후 const 반환형과
	// 충돌할 수 있으므로 수정 가능한 참조로 가져온다.
	APawn* BossPawn = Cast<APawn>(GetOwner());

	if (!IsValid(BossPawn))
	{
		return nullptr;
	}

	AAIController* AI =
		Cast<AAIController>(BossPawn->GetController());

	if (!IsValid(AI))
	{
		return nullptr;
	}

	return AI->GetBlackboardComponent();
}

// =====================================================
// Blackboard 초기화
// =====================================================

void UCheonmaHealthComponent::InitializeBlackboard()
{
	AActor* Owner = GetOwner();

	if (!IsValid(Owner) || !Owner->HasAuthority())
	{
		return;
	}

	UBlackboardComponent* BB = GetBossBlackboard();

	if (!IsValid(BB) || !BB->GetBlackboardAsset())
	{
		// AIController가 아직 Blackboard를 시작하지 않았다면
		// 초기화가 끝날 때까지 0.2초 간격으로 확인한다.
		if (UWorld* World = GetWorld())
		{
			FTimerManager& Timers =
				World->GetTimerManager();

			if (!Timers.IsTimerActive(BlackboardInitTimerHandle))
			{
				Timers.SetTimer(
					BlackboardInitTimerHandle,
					this,
					&UCheonmaHealthComponent::InitializeBlackboard,
					0.2f,
					true
				);
			}
		}
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(
			BlackboardInitTimerHandle
		);
	}

	// 컴포넌트의 현재 상태를 BB로 전달
	BB->SetValueAsInt(
		TEXT("Phase"), CurrentPhase);

	BB->SetValueAsBool(
		TEXT("ShouldPhaseTransition"),
		bPhaseTransitionPending);

	BB->SetValueAsBool(
		TEXT("IsDead"), bIsDead);

	UE_LOG(LogTemp, Warning,
		TEXT("[CheonmaHealth] Blackboard Initialized Phase=%d"),
		CurrentPhase);
}

// =====================================================
// 데미지 처리
// =====================================================

void UCheonmaHealthComponent::HandleOwnerDamaged(
	AActor* DamagedActor,
	float Damage,
	const UDamageType* DamageType,
	AController* InstigatedBy,
	AActor* DamageCauser)
{
	AActor* Owner = GetOwner();

	// 다른 액터의 피해 이벤트는 무시
	if (!IsValid(Owner) ||
		DamagedActor != Owner ||
		!Owner->HasAuthority())
	{
		return;
	}

	// 사망 또는 페이즈 전환 중에는 피해 무시
	if (bIsDead || bPhaseTransitionPending)
	{
		return;
	}

	if (Damage <= 0.0f)
	{
		return;
	}

	// =========================================
	// 1페이즈
	// =========================================

	if (CurrentPhase == 1)
	{
		// 어떤 피해가 들어와도 HP 최소 1
		CurrentHP = FMath::Max(
			1.0f,
			CurrentHP - Damage
		);

		UE_LOG(LogTemp, Warning,
			TEXT("[CheonmaHealth] Phase1 HP=%.1f"),
			CurrentHP);

		// 1페이즈 HP 1 → 사망 대신 천마강기 요청
		if (CurrentHP <= 1.0f)
		{
			RequestPhaseTransition();
		}

		return;
	}

	// =========================================
	// 2페이즈
	// =========================================

	if (CurrentPhase == 2)
	{
		CurrentHP = FMath::Max(
			0.0f,
			CurrentHP - Damage
		);

		UE_LOG(LogTemp, Warning,
			TEXT("[CheonmaHealth] Phase2 HP=%.1f"),
			CurrentHP);

		if (CurrentHP <= 0.0f)
		{
			HandleDeath();
		}
	}
}

// =====================================================
// 페이즈 전환 요청
// =====================================================

void UCheonmaHealthComponent::RequestPhaseTransition()
{
	if (bIsDead ||
		bPhaseTransitionPending ||
		CurrentPhase != 1)
	{
		return;
	}

	// 여기서부터 천마강기 완료 전까지 무적
	bPhaseTransitionPending = true;

	UBlackboardComponent* BB = GetBossBlackboard();

	if (IsValid(BB) && BB->GetBlackboardAsset())
	{
		BB->SetValueAsBool(
			TEXT("ShouldPhaseTransition"), true);
	}
	else
	{
		InitializeBlackboard();
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[CheonmaHealth] Phase Transition Requested"));
}

// =====================================================
// 천마강기 완료 → 2페이즈 시작
// =====================================================

bool UCheonmaHealthComponent::CompletePhaseTransition()
{
	AActor* Owner = GetOwner();

	if (!IsValid(Owner) || !Owner->HasAuthority())
	{
		return false;
	}

	// 전환 중인 1페이즈에서만 실행
	if (bIsDead ||
		CurrentPhase != 1 ||
		!bPhaseTransitionPending)
	{
		return false;
	}

	// 2페이즈로 전환
	CurrentPhase = 2;

	// 2페이즈 체력 자동 초기화
	CurrentHP = FMath::Max(1.0f, Phase2HP);

	// 전환 중 무적 해제
	bPhaseTransitionPending = false;

	UBlackboardComponent* BB = GetBossBlackboard();

	if (IsValid(BB) && BB->GetBlackboardAsset())
	{
		// 페이즈 전용 스킬들의 조건도 즉시 변경
		BB->SetValueAsInt(
			TEXT("Phase"), 2);

		// 강기 요청 해제
		BB->SetValueAsBool(
			TEXT("ShouldPhaseTransition"), false);

		BB->SetValueAsBool(
			TEXT("IsDead"), false);
	}
	else
	{
		InitializeBlackboard();
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[CheonmaHealth] Phase2 Started HP=%.1f"),
		CurrentHP);

	return true;
}

// =====================================================
// 사망 처리
// =====================================================

void UCheonmaHealthComponent::HandleDeath()
{
	if (bIsDead)
	{
		return;
	}

	bIsDead = true;
	bPhaseTransitionPending = false;
	CurrentHP = 0.0f;

	if (UBlackboardComponent* BB = GetBossBlackboard())
	{
		BB->SetValueAsBool(
			TEXT("IsDead"), true);

		BB->SetValueAsBool(
			TEXT("ShouldPhaseTransition"), false);
	}

	// 이동과 BT 실행을 중단한다.
	APawn* BossPawn = Cast<APawn>(GetOwner());

	if (IsValid(BossPawn))
	{
		AAIController* AI =
			Cast<AAIController>(BossPawn->GetController());

		if (IsValid(AI))
		{
			AI->StopMovement();

			// 단순 StopMovement만으로는 공격 Task가
			// 계속 실행될 수 있으므로 BT도 중단한다.
			if (UBrainComponent* Brain = AI->GetBrainComponent())
			{
				Brain->StopLogic(TEXT("Cheonma Died"));
			}
		}
	}

	// BP에서는 사망 연출이 필요한 경우에만
	// 이 이벤트에 연결하면 된다.
	OnCheonmaDied.Broadcast();

	UE_LOG(LogTemp, Warning,
		TEXT("[CheonmaHealth] Boss Died"));
}
