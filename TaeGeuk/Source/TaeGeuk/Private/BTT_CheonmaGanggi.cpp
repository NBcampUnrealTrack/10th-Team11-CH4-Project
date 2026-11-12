
#include "BTT_CheonmaGanggi.h"

// 천마 체력 및 페이즈
#include "CheonmaHealthComponent.h"

// AI / BT
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

// 캐릭터 및 컴포넌트
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"

// 애니메이션
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

// 월드 및 액터 검색
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

// 디버그
#include "DrawDebugHelpers.h"

// Niagara
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"

// =====================================================
// 생성자
// =====================================================

UBTT_CheonmaGanggi::UBTT_CheonmaGanggi()
{
	NodeName = TEXT("Cheonma Ganggi");

	// 보스별 실행 상태 분리
	bCreateNodeInstance = true;

	// 차징 시간 확인
	bNotifyTick = true;
}

// =====================================================
// 강기 시작
// =====================================================

EBTNodeResult::Type UBTT_CheonmaGanggi::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	// 이전 실행 상태 정리
	Cleanup();

	AAIController* AI = OwnerComp.GetAIOwner();

	if (!IsValid(AI))
	{
		return EBTNodeResult::Failed;
	}

	ACharacter* Boss = Cast<ACharacter>(AI->GetPawn());

	if (!IsValid(Boss))
	{
		return EBTNodeResult::Failed;
	}

	// 천마 체력 컴포넌트 확인
	UCheonmaHealthComponent* Health =
		Boss->FindComponentByClass<UCheonmaHealthComponent>();

	if (!IsValid(Health))
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[Ganggi] CheonmaHealthComponent Missing")
		);

		return EBTNodeResult::Failed;
	}

	// 1페이즈에서 전환 대기 중일 때만 실행
	if (Health->GetCurrentPhase() != 1 ||
		!Health->IsTransitionPending() ||
		Health->IsDead())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Ganggi] Invalid State Phase=%d Pending=%d"),
			Health->GetCurrentPhase(),
			Health->IsTransitionPending() ? 1 : 0
		);

		return EBTNodeResult::Failed;
	}

	BossRef = Boss;
	HealthRef = Health;
	ElapsedTime = 0.0f;

	// 강기 중 이동 중단
	AI->StopMovement();

	// =========================================
	// 강기 몽타주 재생
	// =========================================

	if (UAnimMontage* Montage = GanggiMontage.Get())
	{
		USkeletalMeshComponent* Mesh = Boss->GetMesh();

		if (IsValid(Mesh))
		{
			UAnimInstance* Anim = Mesh->GetAnimInstance();

			if (IsValid(Anim))
			{
				const float MontageLength =
					Montage->GetPlayLength();

				if (MontageLength > KINDA_SMALL_NUMBER)
				{
					// 몽타주를 차징 시간에 맞춰 재생
					const float PlayRate =
						MontageLength /
						FMath::Max(ChargeDuration, 0.1f);

					const float Result =
						Anim->Montage_Play(
							Montage,
							PlayRate
						);

					if (Result > 0.0f)
					{
						AnimRef = Anim;
					}
					else
					{
						UE_LOG(
							LogTemp,
							Warning,
							TEXT("[Ganggi] Montage Play Failed")
						);
					}
				}
			}
		}
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Ganggi] Phase Transition Started")
	);

	return EBTNodeResult::InProgress;
}

// =====================================================
// 강기 진행
// =====================================================

void UBTT_CheonmaGanggi::TickTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory,
	float DeltaSeconds)
{
	if (!BossRef.IsValid() || !HealthRef.IsValid())
	{
		Cleanup();

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);

		return;
	}

	ElapsedTime += DeltaSeconds;

	// 아직 차징 중
	if (ElapsedTime < ChargeDuration)
	{
		return;
	}

	// =========================================
	// 1. 충격파 및 넉백
	// =========================================

	ExecuteShockwave();

	// =========================================
	// 2. 페이즈 전환 확정
	// =========================================

	UCheonmaHealthComponent* Health = HealthRef.Get();

	const bool bSucceeded =
		IsValid(Health) &&
		Health->CompletePhaseTransition();

	if (!bSucceeded)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[Ganggi] CompletePhaseTransition Failed")
		);

		Cleanup();

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);

		return;
	}

	// =========================================
	// 3. 2페이즈 무기 표시
	// =========================================

	// HP 컴포넌트가 페이즈 전환에 성공한 후
	// 오른손 검을 표시한다.
	//
	// 한 번 표시한 무기는 Cleanup이나
	// AbortTask에서 다시 숨기지 않는다.
	ShowPhase2Weapon();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Ganggi] Phase 2 Activated")
	);

	// =========================================
	// 4. 태스크 종료
	// =========================================

	Cleanup();

	FinishLatentTask(
		OwnerComp,
		EBTNodeResult::Succeeded
	);
}

// =====================================================
// 충격파 생성 및 플레이어 넉백
// =====================================================

void UBTT_CheonmaGanggi::ExecuteShockwave()
{
	ACharacter* Boss = BossRef.Get();

	if (!IsValid(Boss))
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!World)
	{
		return;
	}

	const FVector Origin = Boss->GetActorLocation();

	// =========================================
	// Niagara 충격파
	// =========================================

	if (ShockwaveEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			ShockwaveEffect.Get(),
			Origin,
			FRotator::ZeroRotator,
			FVector(1.0f),
			true,
			true,
			ENCPoolMethod::None,
			false
		);
	}

	// =========================================
	// 플레이어 검색
	// =========================================

	TArray<AActor*> Characters;

	UGameplayStatics::GetAllActorsOfClass(
		World,
		ACharacter::StaticClass(),
		Characters
	);

	int32 KnockbackCount = 0;

	for (AActor* Actor : Characters)
	{
		ACharacter* Target = Cast<ACharacter>(Actor);

		if (!IsValid(Target) || Target == Boss)
		{
			continue;
		}

		// 플레이어만 충격파 적용
		if (!Target->IsPlayerControlled())
		{
			continue;
		}

		FVector Direction =
			Target->GetActorLocation() - Origin;

		// 수평 방향 계산
		Direction.Z = 0.0f;

		const float Distance = Direction.Size();

		if (Distance > ShockwaveRadius)
		{
			continue;
		}

		// 같은 위치에 있으면 보스 전방으로 밀침
		if (Distance <= KINDA_SMALL_NUMBER)
		{
			Direction = Boss->GetActorForwardVector();
			Direction.Z = 0.0f;
		}

		Direction = Direction.GetSafeNormal();

		const FVector LaunchVelocity =
			Direction * KnockbackStrength +
			FVector(
				0.0f,
				0.0f,
				KnockbackUpward
			);

		Target->LaunchCharacter(
			LaunchVelocity,
			true,
			true
		);

		++KnockbackCount;
	}

	// =========================================
	// 디버그 범위 표시
	// =========================================

	if (bShowDebugRadius)
	{
		DrawDebugSphere(
			World,
			Origin,
			ShockwaveRadius,
			32,
			FColor(160, 50, 200),
			false,
			2.0f,
			0,
			3.0f
		);
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Ganggi] Shockwave KnockbackCount=%d"),
		KnockbackCount
	);
}

// =====================================================
// 2페이즈 무기 표시
// =====================================================

void UBTT_CheonmaGanggi::ShowPhase2Weapon()
{
	ACharacter* Boss = BossRef.Get();

	if (!IsValid(Boss))
	{
		return;
	}

	// BP_Cheonma의 Component Tags에서
	// Phase2Weapon으로 지정한 컴포넌트를 검색
	const TArray<UActorComponent*> Weapons =
		Boss->GetComponentsByTag(
			UPrimitiveComponent::StaticClass(),
			Phase2WeaponTag
		);

	if (Weapons.IsEmpty())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Ganggi] Weapon Component Not Found | Tag=%s"),
			*Phase2WeaponTag.ToString()
		);

		return;
	}

	int32 VisibleCount = 0;

	for (UActorComponent* Component : Weapons)
	{
		UPrimitiveComponent* Weapon =
			Cast<UPrimitiveComponent>(Component);

		if (!IsValid(Weapon))
		{
			continue;
		}

		// 컴포넌트 자체의 표시 상태 활성화
		Weapon->SetVisibility(true, true);

		// Hidden In Game이 설정되어 있어도 표시
		Weapon->SetHiddenInGame(false, true);

		++VisibleCount;

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Ganggi] Phase2 Weapon Equipped: %s"),
			*GetNameSafe(Weapon)
		);
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Ganggi] Visible Weapon Components=%d"),
		VisibleCount
	);
}

// =====================================================
// BT 태스크 중단
// =====================================================

EBTNodeResult::Type UBTT_CheonmaGanggi::AbortTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Ganggi] Task Aborted")
	);

	// 강기가 중단되면 실행 상태만 정리
	// 기존 전환 요청은 HealthComponent에서 유지
	Cleanup();

	return EBTNodeResult::Aborted;
}

// =====================================================
// 태스크 정리
// =====================================================

void UBTT_CheonmaGanggi::Cleanup()
{
	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = GanggiMontage.Get();

	if (IsValid(Anim) &&
		IsValid(Montage) &&
		Anim->Montage_IsActive(Montage))
	{
		Anim->Montage_Stop(
			0.2f,
			Montage
		);
	}

	// 무기는 여기서 숨기지 않는다.
	// 강기 완료 후 2페이즈 동안 계속 유지.

	ElapsedTime = 0.0f;

	BossRef.Reset();
	AnimRef.Reset();
	HealthRef.Reset();
}
