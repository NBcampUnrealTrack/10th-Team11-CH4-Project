
#include "BTT_CheonmaGanggi.h"

// 신규 HP 컴포넌트
// 현재 프로젝트의 Public 폴더 기준 경로
#include "CheonmaHealthComponent.h"

// AI / BT
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

// 캐릭터
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"

// 애니메이션
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

// 월드 및 캐릭터 검색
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

	// 보스별 실행 상태를 분리한다.
	bCreateNodeInstance = true;

	// 충전 시간 확인을 위해 Tick 사용
	bNotifyTick = true;
}

// =====================================================
// 강기 시작
// =====================================================

EBTNodeResult::Type UBTT_CheonmaGanggi::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	// 이전 실행의 남은 참조 정리
	Cleanup();

	AAIController* AI = OwnerComp.GetAIOwner();

	if (!IsValid(AI))
	{
		return EBTNodeResult::Failed;
	}

	ACharacter* Boss =
		Cast<ACharacter>(AI->GetPawn());

	if (!IsValid(Boss))
	{
		return EBTNodeResult::Failed;
	}

	// HealthComponent에서 전환 가능 상태 검사
	UCheonmaHealthComponent* Health =
		Boss->FindComponentByClass<UCheonmaHealthComponent>();

	if (!IsValid(Health))
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Ganggi] CheonmaHealthComponent Missing"));

		return EBTNodeResult::Failed;
	}

	if (Health->GetCurrentPhase() != 1 ||
		!Health->IsTransitionPending() ||
		Health->IsDead())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Ganggi] Invalid State Phase=%d Pending=%d"),
			Health->GetCurrentPhase(),
			Health->IsTransitionPending() ? 1 : 0);

		return EBTNodeResult::Failed;
	}

	BossRef = Boss;
	HealthRef = Health;
	ElapsedTime = 0.0f;

	// 추격 중단
	AI->StopMovement();

	// =========================================
	// 몽타주 재생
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
					// 몽타주 길이를 준비 시간에 맞춘다.
					const float PlayRate =
						MontageLength / ChargeDuration;

					const float Result =
						Anim->Montage_Play(Montage, PlayRate);

					if (Result > 0.0f)
					{
						AnimRef = Anim;
					}
					else
					{
						UE_LOG(LogTemp, Warning,
							TEXT("[Ganggi] Montage Play Failed"));
					}
				}
			}
		}
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[Ganggi] Phase Transition Started"));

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

	// 아직 충전 중이면 기다린다.
	if (ElapsedTime < ChargeDuration)
	{
		return;
	}

	// =========================================
	// 파동 및 넉백
	// =========================================

	ExecuteShockwave();

	// =========================================
	// HP 컴포넌트에 전환 완료 요청
	// =========================================

	UCheonmaHealthComponent* Health = HealthRef.Get();

	const bool bSucceeded =
		IsValid(Health) &&
		Health->CompletePhaseTransition();

	if (!bSucceeded)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Ganggi] CompletePhaseTransition Failed"));

		Cleanup();

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);

		return;
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[Ganggi] Phase 2 Activated"));

	Cleanup();

	FinishLatentTask(
		OwnerComp,
		EBTNodeResult::Succeeded
	);
}

// =====================================================
// 파동과 밀치기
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

	// 파동 Niagara 출력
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

	// 월드의 캐릭터 탐색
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

		// 플레이어만 파동 대상
		if (!Target->IsPlayerControlled())
		{
			continue;
		}

		FVector Direction =
			Target->GetActorLocation() - Origin;

		// 수평 방향만 계산
		Direction.Z = 0.0f;

		const float Distance = Direction.Size();

		if (Distance > ShockwaveRadius)
		{
			continue;
		}

		// 같은 위치에 있다면 전방으로 밀어냄
		if (Distance <= KINDA_SMALL_NUMBER)
		{
			Direction = Boss->GetActorForwardVector();
			Direction.Z = 0.0f;
		}

		Direction = Direction.GetSafeNormal();

		const FVector LaunchVelocity =
			Direction * KnockbackStrength +
			FVector(0.0f, 0.0f, KnockbackUpward);

		// 수평/수직 기존 속도를 덮어쓴다.
		Target->LaunchCharacter(
			LaunchVelocity,
			true,
			true
		);

		++KnockbackCount;
	}

	// 디버그 파동 범위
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

	UE_LOG(LogTemp, Warning,
		TEXT("[Ganggi] Shockwave KnockbackCount=%d"),
		KnockbackCount);
}

// =====================================================
// BT 중단
// =====================================================

EBTNodeResult::Type UBTT_CheonmaGanggi::AbortTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	UE_LOG(LogTemp, Warning,
		TEXT("[Ganggi] Task Aborted"));

	// 중단되더라도 HealthComponent의 전환 요청은
	// 유지하므로 BT가 재진입하면 다시 시도할 수 있다.
	Cleanup();

	return EBTNodeResult::Aborted;
}

// =====================================================
// 정리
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

	ElapsedTime = 0.0f;

	BossRef.Reset();
	AnimRef.Reset();
	HealthRef.Reset();
}
