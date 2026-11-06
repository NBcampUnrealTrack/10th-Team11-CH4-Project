
#include "BTT_CheonmaGanggi.h"

// AI / BT
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"

// 캐릭터
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"

// 애니메이션
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

// 월드 / 캐릭터 목록 / 디버깅
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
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

	// 보스별 독립 Task 인스턴스
	bCreateNodeInstance = true;

	// 5초 경과 시간 확인
	bNotifyTick = true;
}

// =====================================================
// 페이즈 전환 패턴 시작
// =====================================================

EBTNodeResult::Type UBTT_CheonmaGanggi::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	Cleanup();

	AAIController* AI = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB =
		OwnerComp.GetBlackboardComponent();

	if (!AI || !BB)
	{
		return EBTNodeResult::Failed;
	}

	ACharacter* Boss = Cast<ACharacter>(AI->GetPawn());

	if (!IsValid(Boss))
	{
		return EBTNodeResult::Failed;
	}

	// ========================================
	// 블랙보드 발동 조건 재확인
	// ========================================

	const int32 CurrentPhase =
		BB->GetValueAsInt(PhaseKeyName);

	const bool bTransitionRequested =
		BB->GetValueAsBool(TransitionKeyName);

	// 1페이즈가 아니거나 전환 요청이 없다면 실행 X
	if (CurrentPhase != 1 || !bTransitionRequested)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT(
				"[Ganggi] Condition Not Met "
				"Phase=%d Transition=%d"
			),
			CurrentPhase,
			bTransitionRequested ? 1 : 0
		);

		return EBTNodeResult::Failed;
	}

	BossRef = Boss;
	ElapsedTime = 0.0f;

	// 강기 준비 동안 이동 중단
	AI->StopMovement();

	// ========================================
	// 일어나는 애니메이션 재생
	// ========================================

	if (GanggiMontage)
	{
		if (USkeletalMeshComponent* Mesh = Boss->GetMesh())
		{
			UAnimInstance* Anim = Mesh->GetAnimInstance();

			if (Anim)
			{
				AnimRef = Anim;

				// 애니메이션 길이를 ChargeDuration에 맞춤
				const float MontageLength =
					GanggiMontage->GetPlayLength();

				if (MontageLength > KINDA_SMALL_NUMBER)
				{
					const float PlayRate =
						MontageLength /
						FMath::Max(0.1f, ChargeDuration);

					const float Result = Anim->Montage_Play(
						GanggiMontage.Get(),
						PlayRate
					);

					if (Result <= 0.0f)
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
// 5초 대기 후 파동 생성 및 페이즈 전환
// =====================================================

void UBTT_CheonmaGanggi::TickTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory,
	float DeltaSeconds)
{
	if (!BossRef.IsValid())
	{
		Cleanup();

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);
		return;
	}

	ElapsedTime += DeltaSeconds;

	// 일어나는 애니메이션이 진행되는 동안 대기
	if (ElapsedTime < ChargeDuration)
	{
		return;
	}

	UBlackboardComponent* BB =
		OwnerComp.GetBlackboardComponent();

	if (!BB)
	{
		Cleanup();

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);
		return;
	}

	// ========================================
	// 강기 파동 발생
	// ========================================

	ExecuteShockwave();

	// ========================================
	// 2페이즈로 변경
	// ========================================

	BB->SetValueAsInt(
		PhaseKeyName,
		NextPhase
	);

	// 다시 이 패턴이 실행되지 않도록 요청 해제
	BB->SetValueAsBool(
		TransitionKeyName,
		false
	);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Ganggi] Phase Changed: 1 -> %d"),
		NextPhase
	);

	Cleanup();

	FinishLatentTask(
		OwnerComp,
		EBTNodeResult::Succeeded
	);
}

// =====================================================
// 강기 파동
// =====================================================

void UBTT_CheonmaGanggi::ExecuteShockwave()
{
	ACharacter* Boss = BossRef.Get();

	if (!Boss)
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!World)
	{
		return;
	}

	const FVector Origin = Boss->GetActorLocation();

	// ========================================
	// 파동 Niagara 생성
	// ========================================

	if (ShockwaveEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			ShockwaveEffect.Get(),
			Origin,
			FRotator::ZeroRotator,
			FVector(1.0f),
			true, // AutoDestroy
			true, // AutoActivate
			ENCPoolMethod::None,
			false
		);
	}

	// ========================================
	// 반경 내 캐릭터 확인
	// ========================================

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

		// 플레이어만 밀어낸다.
		if (!Target->IsPlayerControlled())
		{
			continue;
		}

		FVector AwayDirection =
			Target->GetActorLocation() - Origin;

		// 바닥 기준 수평 거리
		AwayDirection.Z = 0.0f;

		const float Distance = AwayDirection.Size();

		// 파동 반경 밖이면 무시
		if (Distance > ShockwaveRadius)
		{
			continue;
		}

		// 천마와 완전히 같은 위치일 경우
		// 방향이 0이 되지 않도록 보정
		if (Distance <= KINDA_SMALL_NUMBER)
		{
			AwayDirection = Boss->GetActorForwardVector();
			AwayDirection.Z = 0.0f;
		}

		AwayDirection = AwayDirection.GetSafeNormal();

		// ========================================
		// 캐릭터를 바깥으로 밀어냄
		// ========================================

		const FVector LaunchVelocity =
			AwayDirection * KnockbackStrength
			+ FVector(
				0.0f,
				0.0f,
				KnockbackUpward
			);

		// 현재 XY/Z 속도를 새 넉백 속도로 덮어쓴다.
		Target->LaunchCharacter(
			LaunchVelocity,
			true,
			true
		);

		++KnockbackCount;

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Ganggi] Knockback Player: %s"),
			*Target->GetName()
		);
	}

	// ========================================
	// 디버그 파동 범위
	// ========================================

	if (bShowDebugRadius)
	{
		DrawDebugSphere(
			World,
			Origin,
			ShockwaveRadius,
			32,
			FColor::Purple,
			false,
			2.0f,
			0,
			3.0f
		);
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[Ganggi] Shockwave Executed "
			"Radius=%.1f KnockbackCount=%d"
		),
		ShockwaveRadius,
		KnockbackCount
	);
}

// =====================================================
// BT가 강제 중단했을 때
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

	Cleanup();

	return EBTNodeResult::Aborted;
}

// =====================================================
// 몽타주 및 상태 정리
// =====================================================

void UBTT_CheonmaGanggi::Cleanup()
{
	if (UAnimInstance* Anim = AnimRef.Get())
	{
		UAnimMontage* Montage = GanggiMontage.Get();

		if (Montage && Anim->Montage_IsActive(Montage))
		{
			Anim->Montage_Stop(0.2f, Montage);
		}
	}

	ElapsedTime = 0.0f;

	BossRef.Reset();
	AnimRef.Reset();
}
