
#include "BTT_CheonmaGanggi.h"

// 천마 HP / 페이즈
#include "CheonmaHealthComponent.h"

// AI / BT
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

// 캐릭터 / 컴포넌트
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"

// 애니메이션
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

// 월드 / 플레이어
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

	// 각 보스별 태스크 실행 상태 분리
	bCreateNodeInstance = true;

	// 강기 차징 시간 계산
	bNotifyTick = true;
}

// =====================================================
// 강기 시작
// =====================================================

EBTNodeResult::Type UBTT_CheonmaGanggi::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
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

	// =========================================
	// 강기 시작 조건
	// =========================================

	// ShouldPhaseTransition 조건은 BT에서 검사한다.
	// 여기서는 중복 IsTransitionPending 검사를 제거한다.
	//
	// 이미 2페이즈이거나 사망한 경우에만 실행 차단.

	if (Health->GetCurrentPhase() != 1 ||
		Health->IsDead())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Ganggi] Invalid Phase=%d Dead=%d"),
			Health->GetCurrentPhase(),
			Health->IsDead() ? 1 : 0
		);

		return EBTNodeResult::Failed;
	}

	// 실행 참조 저장
	BossRef = Boss;
	HealthRef = Health;
	ElapsedTime = 0.0f;

	// 강기 사용 중 이동 중지
	AI->StopMovement();

	// =========================================
	// 강기 몽타주 시작
	// =========================================

	if (UAnimMontage* Montage = GanggiMontage.Get())
	{
		USkeletalMeshComponent* Mesh = Boss->GetMesh();

		if (IsValid(Mesh))
		{
			UAnimInstance* Anim =
				Mesh->GetAnimInstance();

			if (IsValid(Anim))
			{
				const float MontageLength =
					Montage->GetPlayLength();

				if (MontageLength > KINDA_SMALL_NUMBER)
				{
					const float PlayRate =
						MontageLength /
						FMath::Max(ChargeDuration, 0.1f);

					if (Anim->Montage_Play(
						Montage, PlayRate) > 0.0f)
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

	// 5초 차징
	if (ElapsedTime < ChargeDuration)
	{
		return;
	}

	// =========================================
	// 1. 충격파 / 넉백
	// =========================================

	ExecuteShockwave();

	// =========================================
	// 2. 실제 페이즈 전환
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
			TEXT(
				"[Ganggi] CompletePhaseTransition Failed "
				"| Phase=%d | Pending=%d"
			),
			IsValid(Health) ?
			Health->GetCurrentPhase() : -1,
			IsValid(Health) &&
			Health->IsTransitionPending() ? 1 : 0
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

	ShowPhase2Weapon();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Ganggi] Phase 2 Activated")
	);

	// =========================================
	// 4. 강기 성공 종료
	// =========================================

	Cleanup();

	FinishLatentTask(
		OwnerComp,
		EBTNodeResult::Succeeded
	);
}

// =====================================================
// 충격파 / 플레이어 넉백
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
	// 충격파 Niagara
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
	// 주변 플레이어 검색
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

		// 플레이어만 밀어냄
		if (!Target->IsPlayerControlled())
		{
			continue;
		}

		FVector Direction =
			Target->GetActorLocation() - Origin;

		Direction.Z = 0.0f;

		const float Distance = Direction.Size();

		if (Distance > ShockwaveRadius)
		{
			continue;
		}

		// 보스와 같은 위치인 경우 전방으로 밀기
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
	// 디버그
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
// 2페이즈 오른손 무기 표시
// =====================================================

void UBTT_CheonmaGanggi::ShowPhase2Weapon()
{
	ACharacter* Boss = BossRef.Get();

	if (!IsValid(Boss))
	{
		return;
	}

	// BP_Cheonma에 Component Tag가
	// Phase2Weapon으로 설정된 무기 검색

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
			TEXT("[Ganggi] Weapon Not Found | Tag=%s"),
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

		// 2페이즈부터 검을 계속 표시
		Weapon->SetVisibility(true, true);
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
		TEXT("[Ganggi] Visible Weapons=%d"),
		VisibleCount
	);
}

// =====================================================
// BT 강제 중단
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

	// 중단 시 몽타주 / 참조만 정리
	// 무기는 숨기지 않는다.
	Cleanup();

	return EBTNodeResult::Aborted;
}

// =====================================================
// 상태 정리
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

	// 페이즈 전환 후 무기는 계속 유지
	// SetVisibility(false)를 호출하지 않는다.

	ElapsedTime = 0.0f;

	BossRef.Reset();
	AnimRef.Reset();
	HealthRef.Reset();
}
