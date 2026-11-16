
#include "BTT_CheonmaGanggi.h"

// AI / BT
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

// 천마 페이즈
#include "CheonmaHealthComponent.h"

// 캐릭터 / 컴포넌트
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

// 애니메이션
#include "Animation/AnimMontage.h"

// 월드 / 충돌
#include "Engine/World.h"
#include "Engine/EngineTypes.h"

// Niagara
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

// =====================================================
// 생성자
// =====================================================

UBTT_CheonmaGanggi::UBTT_CheonmaGanggi()
{
	NodeName = TEXT("Cheonma Ganggi");

	// 보스마다 별도의 Task 인스턴스 사용
	bCreateNodeInstance = true;
	bNotifyTick = true;
}

// =====================================================
// 강기 실행
// =====================================================

EBTNodeResult::Type UBTT_CheonmaGanggi::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	// 이전 실행의 잔여 상태 정리
	Cleanup(true);

	AAIController* AI = OwnerComp.GetAIOwner();

	ACharacter* Boss = IsValid(AI)
		? Cast<ACharacter>(AI->GetPawn())
		: nullptr;

	if (!IsValid(Boss) || !Boss->HasAuthority())
	{
		return EBTNodeResult::Failed;
	}

	UWorld* World = Boss->GetWorld();

	UCheonmaHealthComponent* Health =
		Boss->FindComponentByClass<UCheonmaHealthComponent>();

	if (!IsValid(World) ||
		!IsValid(Health) ||
		Health->IsDead() ||
		Health->GetCurrentPhase() != 1)
	{
		return EBTNodeResult::Failed;
	}

	// 필수 몽타주 검사
	if (!IsValid(GanggiMontage.Get()) ||
		MontagePlayRate <= 0.f)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Ganggi] Invalid montage settings"));

		return EBTNodeResult::Failed;
	}

	// 타이밍 검사
	if (TotalDuration <= 0.f ||
		SphereStartTime < 0.f ||
		SphereGrowDuration <= 0.f ||
		SphereHideTime <= SphereStartTime ||
		SphereHideTime > TotalDuration ||
		EnergySphereEndTime < 0.f ||
		EnergySphereEndTime > TotalDuration ||
		ChargeStartTime < 0.f ||
		ChargeStartTime >= TotalDuration ||
		ExplosionTime <= ChargeStartTime ||
		ExplosionTime >= TotalDuration)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Ganggi] Invalid timing settings"));

		return EBTNodeResult::Failed;
	}

	// 실행 상태 초기화
	BossCharacter = Boss;
	StartWorldTime = World->GetTimeSeconds();

	bSphereStarted = false;
	bSphereHidden = false;
	bSphereFinishedGrowing = false;

	bChargeStarted = false;
	bExplosionTriggered = false;
	bEnergySphereStopped = false;

	// SM_Sphere 검색 및 pelvis 본 부착
	SetupSphere();

	// 강기 중 이동 중단
	AI->StopMovement();

	// 기존 몽타주 재생
	const float PlayedDuration =
		Boss->PlayAnimMontage(
			GanggiMontage.Get(),
			MontagePlayRate
		);

	if (PlayedDuration <= 0.f)
	{
		Cleanup(true);
		return EBTNodeResult::Failed;
	}

	// 몽타주 길이와 Task 시간이 다르면 경고
	if (PlayedDuration + 0.05f < TotalDuration)
	{
		UE_LOG(LogTemp, Warning,
			TEXT(
				"[Ganggi] Montage %.2fs / Task %.2fs"
			),
			PlayedDuration,
			TotalDuration
		);
	}

	// 기존 Niagara 구체 시작
	SpawnEnergySphere();

	UE_LOG(LogTemp, Warning,
		TEXT(
			"[Ganggi] Started | "
			"Sphere %.2f~%.2f | "
			"Explosion %.2f | End %.2f"
		),
		SphereStartTime,
		SphereHideTime,
		ExplosionTime,
		TotalDuration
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
	ACharacter* Boss = BossCharacter.Get();

	if (!IsValid(Boss))
	{
		Cleanup(true);

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		Cleanup(true);

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);
		return;
	}

	const float ElapsedTime =
		World->GetTimeSeconds() - StartWorldTime;

	// SM_Sphere 연출
	// 확대가 완료된 이후에는 Transform 갱신하지 않음
	if (!bSphereHidden)
	{
		UpdateSphere(ElapsedTime);
	}

	// 6초: Niagara 구체 소멸
	if (!bEnergySphereStopped &&
		ElapsedTime >= EnergySphereEndTime)
	{
		bEnergySphereStopped = true;
		StopEnergySphere();
	}

	// 7.3초: 기 충전
	if (!bChargeStarted &&
		ElapsedTime >= ChargeStartTime)
	{
		bChargeStarted = true;
		StartCharging();
	}

	// 8.9초: 충격파
	if (!bExplosionTriggered &&
		ElapsedTime >= ExplosionTime)
	{
		bExplosionTriggered = true;

		StopCharging();
		ExecuteShockwave();
	}

	// 강기 진행 중
	if (ElapsedTime < TotalDuration)
	{
		return;
	}

	// 10.33초: 페이즈 전환 완료
	UCheonmaHealthComponent* Health =
		Boss->FindComponentByClass<UCheonmaHealthComponent>();

	if (!IsValid(Health) || Health->IsDead())
	{
		Cleanup(true);

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);
		return;
	}

	Health->CompletePhaseTransition();

	const bool bSuccess =
		Health->GetCurrentPhase() >= 2;

	UE_LOG(LogTemp, Warning,
		TEXT("[Ganggi] Finished | Phase=%d"),
		Health->GetCurrentPhase()
	);

	// 성공 시 몽타주는 자연 종료
	Cleanup(!bSuccess);

	FinishLatentTask(
		OwnerComp,
		bSuccess
		? EBTNodeResult::Succeeded
		: EBTNodeResult::Failed
	);
}

// =====================================================
// SM_Sphere 검색 및 pelvis 본 부착
// =====================================================

void UBTT_CheonmaGanggi::SetupSphere()
{
	SphereRef.Reset();

	ACharacter* Boss = BossCharacter.Get();

	if (!IsValid(Boss))
	{
		return;
	}

	USkeletalMeshComponent* Mesh = Boss->GetMesh();

	if (!IsValid(Mesh))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Ganggi] Boss Mesh missing"));

		return;
	}

	// BP_Cheonma에 배치한 Static Mesh 검색
	TArray<UStaticMeshComponent*> Components;
	Boss->GetComponents<UStaticMeshComponent>(Components);

	UStaticMeshComponent* Sphere = nullptr;

	for (UStaticMeshComponent* Component : Components)
	{
		if (IsValid(Component) &&
			Component->GetFName() == SphereComponentName)
		{
			Sphere = Component;
			break;
		}
	}

	if (!IsValid(Sphere))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Ganggi] Cannot find sphere: %s"),
			*SphereComponentName.ToString());

		return;
	}

	SphereRef = Sphere;

	// =========================================
	// 1. 최종 월드 크기 보관
	// =========================================

	// 본 부착 전 실제 월드 크기를 보관한다.
	// BP에서 스케일 상속 때문에 이미 크게 보인다면
	// bOverrideSphereWorldScale을 사용하면 된다.
	SphereTargetWorldScale =
		bOverrideSphereWorldScale
		? SphereWorldScaleOverride.GetAbs()
		: Sphere->GetComponentScale().GetAbs();

	SphereTargetWorldScale.X =
		FMath::Max(0.001f, SphereTargetWorldScale.X);

	SphereTargetWorldScale.Y =
		FMath::Max(0.001f, SphereTargetWorldScale.Y);

	SphereTargetWorldScale.Z =
		FMath::Max(0.001f, SphereTargetWorldScale.Z);

	// =========================================
	// 2. 부착할 본 확인
	// =========================================

	const bool bHasBone =
		!SphereAttachBone.IsNone() &&
		Mesh->GetBoneIndex(SphereAttachBone) != INDEX_NONE;

	const bool bHasSocket =
		!SphereAttachBone.IsNone() &&
		Mesh->DoesSocketExist(SphereAttachBone);

	const bool bUseBone = bHasBone || bHasSocket;

	const FName AttachPoint =
		bUseBone ? SphereAttachBone : NAME_None;

	// 본이 없으면 Mesh 자체를 따라가도록 대체
	const FVector AttachOffset =
		bUseBone ? SphereBoneOffset : SphereMeshOffset;

	// =========================================
	// 3. 런타임 본 부착
	// =========================================

	const bool bAttached = Sphere->AttachToComponent(
		Mesh,
		FAttachmentTransformRules::SnapToTargetNotIncludingScale,
		AttachPoint
	);

	if (!bAttached)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Ganggi] SM_Sphere attachment failed"));

		SphereRef.Reset();
		return;
	}

	// 위치는 본을 따라가되
	// 회전 및 크기는 본으로부터 독립시킨다.
	//
	// 특히 천마 본의 비정상적인 Scale을
	// 상속받지 않도록 설정한다.
	Sphere->SetAbsolute(
		false,  // Location: 부모 추적
		true,   // Rotation: 월드 회전 유지
		true    // Scale: 월드 크기 유지
	);

	// 부착 기준 상대 위치 설정
	Sphere->SetRelativeLocation(AttachOffset);

	// 구체 자체는 회전할 필요 없음
	Sphere->SetWorldRotation(FRotator::ZeroRotator);

	// 최종 월드 크기 보정
	Sphere->SetWorldScale3D(SphereTargetWorldScale);

	// 물리 충돌 및 그림자 비활성화
	Sphere->SetCollisionEnabled(
		ECollisionEnabled::NoCollision
	);

	Sphere->SetCastShadow(false);

	// 평소에는 숨김
	Sphere->SetVisibility(true);
	Sphere->SetHiddenInGame(true);

	bSphereStarted = false;
	bSphereHidden = false;
	bSphereFinishedGrowing = false;

	UE_LOG(LogTemp, Warning,
		TEXT(
			"[Ganggi] Sphere attached | "
			"Parent=%s | Socket=%s | "
			"WorldScale=%s"
		),
		*GetNameSafe(Sphere->GetAttachParent()),
		*Sphere->GetAttachSocketName().ToString(),
		*SphereTargetWorldScale.ToString()
	);

	if (!bUseBone)
	{
		UE_LOG(LogTemp, Warning,
			TEXT(
				"[Ganggi] Bone '%s' not found. "
				"Fallback to Mesh."
			),
			*SphereAttachBone.ToString()
		);
	}
}

// =====================================================
// SM_Sphere 표시 및 확대
// =====================================================

void UBTT_CheonmaGanggi::UpdateSphere(
	float ElapsedTime)
{
	UStaticMeshComponent* Sphere = SphereRef.Get();

	if (!IsValid(Sphere))
	{
		return;
	}

	// 2초 이전에는 숨김
	if (ElapsedTime < SphereStartTime)
	{
		return;
	}

	// 8초: 즉시 숨김 및 크기 복구
	if (ElapsedTime >= SphereHideTime)
	{
		Sphere->SetHiddenInGame(true);
		Sphere->SetWorldScale3D(SphereTargetWorldScale);

		bSphereHidden = true;
		return;
	}

	// 2초: 처음 한 번만 표시
	if (!bSphereStarted)
	{
		bSphereStarted = true;

		Sphere->SetWorldScale3D(
			SphereTargetWorldScale * 0.001f
		);

		Sphere->SetHiddenInGame(false);

		UE_LOG(LogTemp, Log,
			TEXT("[Ganggi] SM_Sphere shown"));
	}

	// 이미 최종 크기에 도달했다면
	// 매 프레임 크기를 다시 설정할 필요가 없다.
	if (bSphereFinishedGrowing)
	{
		return;
	}

	// 2~2.3초: 확대 진행도
	const float Alpha = FMath::Clamp(
		(ElapsedTime - SphereStartTime) /
		SphereGrowDuration,
		0.f,
		1.f
	);

	// 처음 빠르게 확대하고 마지막에 감속
	const float SmoothAlpha =
		FMath::InterpEaseOut(
			0.f,
			1.f,
			Alpha,
			FMath::Max(1.f, SphereGrowExponent)
		);

	Sphere->SetWorldScale3D(
		SphereTargetWorldScale *
		FMath::Max(0.001f, SmoothAlpha)
	);

	// 확대 완료 후 추가 Transform 갱신 방지
	if (Alpha >= 1.f)
	{
		Sphere->SetWorldScale3D(SphereTargetWorldScale);
		bSphereFinishedGrowing = true;

		UE_LOG(LogTemp, Log,
			TEXT("[Ganggi] SM_Sphere fully grown"));
	}
}

// =====================================================
// SM_Sphere 숨김 및 복구
// =====================================================

void UBTT_CheonmaGanggi::ResetSphere()
{
	if (UStaticMeshComponent* Sphere = SphereRef.Get())
	{
		Sphere->SetHiddenInGame(true);

		// 월드 크기 원상복구
		Sphere->SetWorldScale3D(SphereTargetWorldScale);
	}

	SphereRef.Reset();

	SphereTargetWorldScale = FVector::OneVector;

	bSphereStarted = false;
	bSphereHidden = false;
	bSphereFinishedGrowing = false;
}

// =====================================================
// Niagara 구체 생성
// =====================================================

void UBTT_CheonmaGanggi::SpawnEnergySphere()
{
	ACharacter* Boss = BossCharacter.Get();

	if (!IsValid(Boss) ||
		!IsValid(EnergySphereEffect.Get()))
	{
		return;
	}

	USkeletalMeshComponent* Mesh = Boss->GetMesh();

	if (!IsValid(Mesh))
	{
		return;
	}

	StopEnergySphere();

	const bool bHasAttachPoint =
		!EnergySphereAttachBone.IsNone() &&
		(
			Mesh->GetBoneIndex(EnergySphereAttachBone)
			!= INDEX_NONE ||
			Mesh->DoesSocketExist(EnergySphereAttachBone)
			);

	const FName AttachPoint =
		bHasAttachPoint
		? EnergySphereAttachBone
		: NAME_None;

	const FVector Offset =
		bHasAttachPoint
		? EnergySphereBoneOffset
		: EnergySphereOffset;

	UNiagaraComponent* Effect =
		UNiagaraFunctionLibrary::SpawnSystemAttached(
			EnergySphereEffect.Get(),
			Mesh,
			AttachPoint,
			Offset,
			FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset,
			true,
			true,
			ENCPoolMethod::None,
			false
		);

	if (!IsValid(Effect))
	{
		return;
	}

	// 부모 본의 Scale을 상속하지 않음
	Effect->SetAbsolute(false, false, true);

	Effect->SetWorldScale3D(
		FVector(FMath::Max(0.01f, EnergySphereScale))
	);

	EnergySphereComponent = Effect;
}

// =====================================================
// Niagara 구체 종료
// =====================================================

void UBTT_CheonmaGanggi::StopEnergySphere()
{
	if (UNiagaraComponent* Effect =
		EnergySphereComponent.Get())
	{
		Effect->Deactivate();
	}

	EnergySphereComponent.Reset();
}

// =====================================================
// 기 충전 시작
// =====================================================

void UBTT_CheonmaGanggi::StartCharging()
{
	ACharacter* Boss = BossCharacter.Get();

	if (!IsValid(Boss) ||
		!IsValid(ChargeEffect.Get()))
	{
		return;
	}

	USkeletalMeshComponent* Mesh = Boss->GetMesh();

	if (!IsValid(Mesh))
	{
		return;
	}

	StopCharging();

	UNiagaraComponent* Effect =
		UNiagaraFunctionLibrary::SpawnSystemAttached(
			ChargeEffect.Get(),
			Mesh,
			NAME_None,
			FVector::ZeroVector,
			FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset,
			true,
			true,
			ENCPoolMethod::None,
			false
		);

	if (IsValid(Effect))
	{
		ChargeEffectComponent = Effect;
	}
}

// =====================================================
// 기 충전 종료
// =====================================================

void UBTT_CheonmaGanggi::StopCharging()
{
	if (UNiagaraComponent* Effect =
		ChargeEffectComponent.Get())
	{
		Effect->Deactivate();
	}

	ChargeEffectComponent.Reset();
}

// =====================================================
// 광역 충격파
// =====================================================

void UBTT_CheonmaGanggi::ExecuteShockwave()
{
	ACharacter* Boss = BossCharacter.Get();

	// 공격 판정은 서버에서만 수행
	if (!IsValid(Boss) || !Boss->HasAuthority())
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		return;
	}

	const FVector Origin = Boss->GetActorLocation();

	// =========================================
	// 1. 폭발 Niagara
	// =========================================

	if (IsValid(ExplosionEffect.Get()))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			ExplosionEffect.Get(),
			Origin,
			FRotator::ZeroRotator,
			FVector::OneVector,
			true,
			true,
			ENCPoolMethod::None,
			false
		);
	}

	if (KnockbackRadius <= 0.f)
	{
		return;
	}

	// =========================================
	// 2. 충격파 범위 탐색
	// =========================================

	TArray<FOverlapResult> Overlaps;

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Boss);

	World->OverlapMultiByObjectType(
		Overlaps,
		Origin,
		FQuat::Identity,
		ObjectParams,
		FCollisionShape::MakeSphere(KnockbackRadius),
		QueryParams
	);

	// 중복 타격 방지
	TSet<AActor*> ProcessedActors;

	int32 HitCount = 0;

	// =========================================
	// 3. 플레이어 넉백
	// =========================================

	for (const FOverlapResult& Overlap : Overlaps)
	{
		ACharacter* HitCharacter =
			Cast<ACharacter>(Overlap.GetActor());

		if (!IsValid(HitCharacter) ||
			HitCharacter == Boss ||
			!HitCharacter->IsPlayerControlled() ||
			ProcessedActors.Contains(HitCharacter))
		{
			continue;
		}

		ProcessedActors.Add(HitCharacter);

		FVector Direction =
			HitCharacter->GetActorLocation() - Origin;

		// 수평으로만 밀어내기
		Direction.Z = 0.f;
		Direction = Direction.GetSafeNormal();

		if (Direction.IsNearlyZero())
		{
			Direction =
				Boss->GetActorForwardVector().GetSafeNormal2D();
		}

		const FVector LaunchVelocity =
			Direction * KnockbackStrength +
			FVector::UpVector * UpwardStrength;

		HitCharacter->LaunchCharacter(
			LaunchVelocity,
			true,
			true
		);

		++HitCount;
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[Ganggi] Shockwave HitCount=%d"),
		HitCount);
}

// =====================================================
// 강기 몽타주 중지
// =====================================================

void UBTT_CheonmaGanggi::StopGanggiMontage()
{
	ACharacter* Boss = BossCharacter.Get();

	if (!IsValid(Boss) ||
		!IsValid(GanggiMontage.Get()))
	{
		return;
	}

	Boss->StopAnimMontage(GanggiMontage.Get());
}

// =====================================================
// 상태 정리
// =====================================================

void UBTT_CheonmaGanggi::Cleanup(bool bStopMontage)
{
	// SM_Sphere 숨김 및 크기 복구
	ResetSphere();

	// Niagara 종료
	StopEnergySphere();
	StopCharging();

	// 중단 / 실패 시 몽타주 중지
	if (bStopMontage)
	{
		StopGanggiMontage();
	}

	BossCharacter.Reset();

	StartWorldTime = 0.f;

	bChargeStarted = false;
	bExplosionTriggered = false;
	bEnergySphereStopped = false;
}

// =====================================================
// BT 강제 중단
// =====================================================

EBTNodeResult::Type UBTT_CheonmaGanggi::AbortTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	Cleanup(true);

	UE_LOG(LogTemp, Warning,
		TEXT("[Ganggi] Task Aborted"));

	return EBTNodeResult::Aborted;
}
