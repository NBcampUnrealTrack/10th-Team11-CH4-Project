
#include "BTT_CheonmaGanggi.h"

// AI / Behavior Tree
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

// 천마 페이즈
#include "CheonmaHealthComponent.h"

// 캐릭터 / 메시
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

// 애니메이션
#include "Animation/AnimMontage.h"

// 월드 / 충돌
#include "Engine/World.h"
#include "Engine/EngineTypes.h"
#include "Engine/OverlapResult.h"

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

	// 보스별로 실행 상태를 독립적으로 유지
	bCreateNodeInstance = true;

	// 확대 / 축소 / 이펙트 타이밍을 Tick에서 처리
	bNotifyTick = true;
}

// =====================================================
// BT 실행
// =====================================================

EBTNodeResult::Type UBTT_CheonmaGanggi::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	// 이전 실행 상태 정리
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

	// ========================================
	// 1. 필수 설정 검사
	// ========================================

	if (!IsValid(GanggiMontage.Get()) ||
		MontagePlayRate <= 0.f)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Ganggi] Invalid montage settings")
		);

		return EBTNodeResult::Failed;
	}

	const float GrowEndTime =
		SphereStartTime + SphereGrowDuration;

	if (TotalDuration <= 0.f ||
		SphereStartTime < 0.f ||
		SphereGrowDuration <= 0.f ||
		SphereShrinkStartTime < GrowEndTime ||
		SphereHideTime <= SphereShrinkStartTime ||
		SphereHideTime > TotalDuration ||
		EnergySphereEndTime < 0.f ||
		EnergySphereEndTime > TotalDuration ||
		ChargeStartTime < 0.f ||
		ChargeStartTime >= TotalDuration ||
		ExplosionTime <= ChargeStartTime ||
		ExplosionTime >= TotalDuration)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT(
				"[Ganggi] Invalid timing | "
				"GrowEnd=%.2f ShrinkStart=%.2f Hide=%.2f"
			),
			GrowEndTime,
			SphereShrinkStartTime,
			SphereHideTime
		);

		return EBTNodeResult::Failed;
	}

	// ========================================
	// 2. 실행 상태 초기화
	// ========================================

	BossCharacter = Boss;
	StartWorldTime = World->GetTimeSeconds();

	bSphereStarted = false;
	bSphereHidden = false;
	bSphereFinishedGrowing = false;

	bEnergySphereStopped = false;
	bChargeStarted = false;
	bExplosionTriggered = false;

	// Static Mesh 구체를 pelvis에 부착
	SetupSphere();

	// 강기 중 일반 이동 중단
	AI->StopMovement();

	// ========================================
	// 3. 애니메이션 시작
	// ========================================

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

	if (PlayedDuration + 0.05f < TotalDuration)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT(
				"[Ganggi] Montage shorter than task: %.2f / %.2f"
			),
			PlayedDuration,
			TotalDuration
		);
	}

	// 기존 에너지 Niagara 구체 생성
	SpawnEnergySphere();

	UE_LOG(
		LogTemp,
		Log,
		TEXT(
			"[Ganggi] Started | "
			"Grow=%.2f~%.2f Shrink=%.2f~%.2f "
			"Charge=%.2f Explosion=%.2f End=%.2f"
		),
		SphereStartTime,
		GrowEndTime,
		SphereShrinkStartTime,
		SphereHideTime,
		ChargeStartTime,
		ExplosionTime,
		TotalDuration
	);

	return EBTNodeResult::InProgress;
}

// =====================================================
// BT Tick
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
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		Cleanup(true);
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	// 강기 시작 후 경과 시간
	const float ElapsedTime = static_cast<float>(
		World->GetTimeSeconds() - StartWorldTime
		);

	// ========================================
	// 1. Static Mesh 구체 확대 / 유지 / 축소
	// ========================================

	if (!bSphereHidden)
	{
		UpdateSphere(ElapsedTime);
	}

	// ========================================
	// 2. 기존 에너지 Niagara 종료
	// ========================================

	if (!bEnergySphereStopped &&
		ElapsedTime >= EnergySphereEndTime)
	{
		bEnergySphereStopped = true;
		StopEnergySphere();
	}

	// ========================================
	// 3. spine_01 기 충전
	// ========================================

	if (!bChargeStarted &&
		ElapsedTime >= ChargeStartTime)
	{
		bChargeStarted = true;
		StartCharging();
	}

	// ========================================
	// 4. spine_01 폭발 + 기존 충격파
	// ========================================

	if (!bExplosionTriggered &&
		ElapsedTime >= ExplosionTime)
	{
		bExplosionTriggered = true;

		StopCharging();
		ExecuteShockwave();
	}

	// ========================================
	// 5. 페이즈 전환 완료
	// ========================================

	if (ElapsedTime < TotalDuration)
	{
		return;
	}

	UCheonmaHealthComponent* Health =
		Boss->FindComponentByClass<UCheonmaHealthComponent>();

	if (!IsValid(Health) || Health->IsDead())
	{
		Cleanup(true);
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	Health->CompletePhaseTransition();

	const bool bSuccess =
		Health->GetCurrentPhase() >= 2;

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[Ganggi] Finished | Phase=%d"),
		Health->GetCurrentPhase()
	);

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
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Ganggi] Boss mesh missing")
		);
		return;
	}

	// ========================================
	// 1. 구체 컴포넌트 검색
	// ========================================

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
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Ganggi] SM_Sphere not found: %s"),
			*SphereComponentName.ToString()
		);
		return;
	}

	SphereRef = Sphere;

	// ========================================
	// 2. 최종 월드 크기 보관
	// ========================================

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

	// ========================================
	// 3. pelvis 본 존재 여부 확인
	// ========================================

	const bool bHasAttachPoint =
		!SphereAttachBone.IsNone() &&
		(
			Mesh->GetBoneIndex(SphereAttachBone) != INDEX_NONE ||
			Mesh->DoesSocketExist(SphereAttachBone)
			);

	const FName AttachPoint =
		bHasAttachPoint
		? SphereAttachBone
		: NAME_None;

	const FVector AttachOffset =
		bHasAttachPoint
		? SphereBoneOffset
		: SphereMeshOffset;

	// ========================================
	// 4. 메시 본에 부착
	// ========================================

	const bool bAttached = Sphere->AttachToComponent(
		Mesh,
		FAttachmentTransformRules::SnapToTargetNotIncludingScale,
		AttachPoint
	);

	if (!bAttached)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[Ganggi] SM_Sphere attachment failed")
		);

		SphereRef.Reset();
		return;
	}

	// 본 위치만 따라가고 월드 회전 / 크기는 독립
	Sphere->SetAbsolute(
		false,  // 위치는 부모 추적
		true,   // 회전 독립
		true    // 스케일 독립
	);

	Sphere->SetRelativeLocation(AttachOffset);
	Sphere->SetWorldRotation(FRotator::ZeroRotator);

	Sphere->SetWorldScale3D(SphereTargetWorldScale);

	// 이펙트용 컴포넌트이므로 충돌 / 그림자 제거
	Sphere->SetCollisionEnabled(
		ECollisionEnabled::NoCollision
	);

	Sphere->SetCastShadow(false);
	Sphere->SetVisibility(true);
	Sphere->SetHiddenInGame(true);

	bSphereStarted = false;
	bSphereHidden = false;
	bSphereFinishedGrowing = false;

	UE_LOG(
		LogTemp,
		Log,
		TEXT(
			"[Ganggi] SM_Sphere attached | "
			"Parent=%s | Bone=%s | Scale=%s"
		),
		*GetNameSafe(Sphere->GetAttachParent()),
		*Sphere->GetAttachSocketName().ToString(),
		*SphereTargetWorldScale.ToString()
	);

	if (!bHasAttachPoint)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT(
				"[Ganggi] Sphere bone '%s' missing. "
				"Using Mesh origin."
			),
			*SphereAttachBone.ToString()
		);
	}
}

// =====================================================
// SM_Sphere 확대 / 유지 / 축소
// =====================================================

void UBTT_CheonmaGanggi::UpdateSphere(float ElapsedTime)
{
	UStaticMeshComponent* Sphere = SphereRef.Get();

	if (!IsValid(Sphere))
	{
		return;
	}

	// 구체 등장 이전
	if (ElapsedTime < SphereStartTime)
	{
		return;
	}

	// ========================================
	// 1. 구체 완전 소멸
	// ========================================

	if (ElapsedTime >= SphereHideTime)
	{
		Sphere->SetHiddenInGame(true);

		// 다음 실행에 대비해 크기 복원
		Sphere->SetWorldScale3D(SphereTargetWorldScale);

		bSphereHidden = true;

		UE_LOG(
			LogTemp,
			Log,
			TEXT("[Ganggi] SM_Sphere hidden")
		);
		return;
	}

	// ========================================
	// 2. 구체 최초 표시
	// ========================================

	if (!bSphereStarted)
	{
		bSphereStarted = true;

		Sphere->SetWorldScale3D(
			SphereTargetWorldScale * 0.001f
		);

		Sphere->SetHiddenInGame(false);
		Sphere->SetVisibility(true);
	}

	float ScaleAlpha = 1.0f;

	const float GrowEndTime =
		SphereStartTime + SphereGrowDuration;

	// ========================================
	// 3. 확대 구간
	// ========================================

	if (ElapsedTime < GrowEndTime)
	{
		const float Alpha = FMath::Clamp(
			(ElapsedTime - SphereStartTime) /
			SphereGrowDuration,
			0.0f,
			1.0f
		);

		ScaleAlpha = FMath::InterpEaseOut(
			0.0f,
			1.0f,
			Alpha,
			FMath::Max(1.0f, SphereGrowExponent)
		);
	}
	// ========================================
	// 4. 축소 구간
	// ========================================

	else if (ElapsedTime >= SphereShrinkStartTime)
	{
		const float Alpha = FMath::Clamp(
			(ElapsedTime - SphereShrinkStartTime) /
			(SphereHideTime - SphereShrinkStartTime),
			0.0f,
			1.0f
		);

		// 점점 빠르게 작아지도록 Ease In 사용
		ScaleAlpha = FMath::InterpEaseIn(
			1.0f,
			0.0f,
			Alpha,
			FMath::Max(1.0f, SphereShrinkExponent)
		);
	}
	// ========================================
	// 5. 크기 유지 구간
	// ========================================

	else
	{
		// 최종 크기를 한 번만 적용
		if (!bSphereFinishedGrowing)
		{
			Sphere->SetWorldScale3D(
				SphereTargetWorldScale
			);

			bSphereFinishedGrowing = true;
		}

		return;
	}

	// ========================================
	// 6. 현재 크기 반영
	// ========================================

	Sphere->SetWorldScale3D(
		SphereTargetWorldScale *
		FMath::Max(0.001f, ScaleAlpha)
	);
}

// =====================================================
// SM_Sphere 초기화
// =====================================================

void UBTT_CheonmaGanggi::ResetSphere()
{
	if (UStaticMeshComponent* Sphere = SphereRef.Get())
	{
		// BT 중단 / 정상 종료 시 구체 숨김
		Sphere->SetHiddenInGame(true);

		// 크기를 원래 값으로 복구
		Sphere->SetWorldScale3D(
			SphereTargetWorldScale
		);
	}

	SphereRef.Reset();

	SphereTargetWorldScale = FVector::OneVector;

	bSphereStarted = false;
	bSphereHidden = false;
	bSphereFinishedGrowing = false;
}

// =====================================================
// 기존 EnergySphere Niagara 생성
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
			Mesh->GetBoneIndex(EnergySphereAttachBone) != INDEX_NONE ||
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

	if (IsValid(Effect))
	{
		// 본의 큰 스케일 상속 차단
		Effect->SetAbsolute(false, false, true);

		Effect->SetWorldScale3D(
			FVector(FMath::Max(0.01f, EnergySphereScale))
		);

		EnergySphereComponent = Effect;
	}
}

// =====================================================
// 기존 EnergySphere Niagara 종료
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
// spine_01 기 충전 Niagara 시작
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

	// ========================================
	// 1. 본 / 소켓 확인
	// ========================================

	const bool bHasAttachPoint =
		!EffectAttachBone.IsNone() &&
		(
			Mesh->GetBoneIndex(EffectAttachBone) != INDEX_NONE ||
			Mesh->DoesSocketExist(EffectAttachBone)
			);

	const FName AttachPoint =
		bHasAttachPoint
		? EffectAttachBone
		: NAME_None;

	if (!bHasAttachPoint)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT(
				"[Ganggi] Charge bone '%s' missing. "
				"Using Mesh origin."
			),
			*EffectAttachBone.ToString()
		);
	}

	// ========================================
	// 2. spine_01에 Niagara 부착
	// ========================================

	UNiagaraComponent* Effect =
		UNiagaraFunctionLibrary::SpawnSystemAttached(
			ChargeEffect.Get(),
			Mesh,
			AttachPoint,
			EffectOffset,
			FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset,
			true,  // 자동 제거
			true,  // 자동 활성화
			ENCPoolMethod::None,
			false
		);

	if (!IsValid(Effect))
	{
		return;
	}

	// 위치 및 회전은 본을 따라가고
	// 크기만 독립적으로 유지
	Effect->SetAbsolute(false, false, true);

	Effect->SetWorldScale3D(
		FVector(FMath::Max(0.01f, ChargeEffectWorldScale))
	);

	ChargeEffectComponent = Effect;

	UE_LOG(
		LogTemp,
		Log,
		TEXT(
			"[Ganggi] Charge started | "
			"Bone=%s | Location=%s"
		),
		*AttachPoint.ToString(),
		*Effect->GetComponentLocation().ToString()
	);
}

// =====================================================
// 기 충전 Niagara 종료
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
// spine_01 기준 폭발 월드 위치 계산
// =====================================================

FVector UBTT_CheonmaGanggi::GetEffectWorldLocation(
	const ACharacter* Boss) const
{
	if (!IsValid(Boss))
	{
		return FVector::ZeroVector;
	}

	USkeletalMeshComponent* Mesh = Boss->GetMesh();

	if (!IsValid(Mesh))
	{
		return Boss->GetActorLocation();
	}

	const bool bHasAttachPoint =
		!EffectAttachBone.IsNone() &&
		(
			Mesh->GetBoneIndex(EffectAttachBone) != INDEX_NONE ||
			Mesh->DoesSocketExist(EffectAttachBone)
			);

	if (bHasAttachPoint)
	{
		// 본의 위치와 회전 기준으로
		// 로컬 오프셋을 월드 좌표로 변환
		const FTransform BoneTransform =
			Mesh->GetSocketTransform(
				EffectAttachBone,
				RTS_World
			);

		return BoneTransform.TransformPosition(EffectOffset);
	}

	// 본이 없으면 Mesh 원점 기준으로 오프셋 적용
	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[Ganggi] Explosion bone '%s' missing. "
			"Using Mesh transform."
		),
		*EffectAttachBone.ToString()
	);

	return Mesh->GetComponentTransform().TransformPosition(
		EffectOffset
	);
}

// =====================================================
// spine_01 폭발 및 광역 충격파
// =====================================================

void UBTT_CheonmaGanggi::ExecuteShockwave()
{
	ACharacter* Boss = BossCharacter.Get();

	// 공격 판정은 서버에서만 실행
	if (!IsValid(Boss) || !Boss->HasAuthority())
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		return;
	}

	// ========================================
	// 1. 폭발 이펙트와 판정 위치 분리
	// ========================================

	// 기존 공격 판정은 천마 Actor 중심 사용
	const FVector ShockwaveOrigin =
		Boss->GetActorLocation();

	// 이펙트만 spine_01 기준으로 생성
	const FVector ExplosionLocation =
		GetEffectWorldLocation(Boss);

	// ========================================
	// 2. spine_01 폭발 Niagara
	// ========================================

	if (IsValid(ExplosionEffect.Get()))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			ExplosionEffect.Get(),
			ExplosionLocation,
			FRotator::ZeroRotator,
			FVector(
				FMath::Max(0.01f, ExplosionEffectWorldScale)
			),
			true,   // 자동 제거
			true,   // 자동 활성화
			ENCPoolMethod::None,
			false
		);
	}

	// 충격파 범위가 0이면 공격 판정 생략
	if (KnockbackRadius <= 0.f)
	{
		return;
	}

	// ========================================
	// 3. 범위 내 Pawn 검색
	// ========================================

	TArray<FOverlapResult> Overlaps;

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Boss);

	World->OverlapMultiByObjectType(
		Overlaps,
		ShockwaveOrigin,
		FQuat::Identity,
		ObjectParams,
		FCollisionShape::MakeSphere(KnockbackRadius),
		QueryParams
	);

	// 동일 캐릭터에 중복 적용하지 않도록 처리
	TSet<AActor*> ProcessedActors;

	// ========================================
	// 4. 플레이어 넉백
	// ========================================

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

		// 플레이어 방향으로 넉백
		FVector Direction =
			HitCharacter->GetActorLocation() - ShockwaveOrigin;

		Direction.Z = 0.f;
		Direction = Direction.GetSafeNormal();

		// 위치가 겹쳐 있다면 천마 정면으로 밀기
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
	}

	UE_LOG(
		LogTemp,
		Log,
		TEXT(
			"[Ganggi] Shockwave | "
			"EffectLocation=%s | HitCount=%d"
		),
		*ExplosionLocation.ToString(),
		ProcessedActors.Num()
	);
}

// =====================================================
// 강기 몽타주 정지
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
// 강기 상태 정리
// =====================================================

void UBTT_CheonmaGanggi::Cleanup(bool bStopMontage)
{
	// Static Mesh 구체 숨김 및 크기 복원
	ResetSphere();

	// Niagara 정리
	StopEnergySphere();
	StopCharging();

	// 중단 또는 실패 시 몽타주 정지
	if (bStopMontage)
	{
		StopGanggiMontage();
	}

	BossCharacter.Reset();

	StartWorldTime = 0.0;

	bEnergySphereStopped = false;
	bChargeStarted = false;
	bExplosionTriggered = false;
}

// =====================================================
// BT 강제 중단
// =====================================================

EBTNodeResult::Type UBTT_CheonmaGanggi::AbortTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	Cleanup(true);

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[Ganggi] Task Aborted")
	);

	return EBTNodeResult::Aborted;
}
