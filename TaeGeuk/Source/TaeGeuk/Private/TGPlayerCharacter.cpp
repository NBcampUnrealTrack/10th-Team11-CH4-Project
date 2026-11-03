#include "TGPlayerCharacter.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Controller.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Animation/AnimMontage.h"
#include "Sound/SoundBase.h"
#include "Animation/AnimInstance.h" 
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/SkeletalMeshComponent.h"
// Sets default values
ATGPlayerCharacter::ATGPlayerCharacter()
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;



}

// Called when the game starts or when spawned
void ATGPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	// 최대 스테미나 계산 (기본 최대치 + 반지 보너스)
	MaxStamina = BaseMaxStamina + RingStaminaBonus;

	// 시작 스테미나를 최대치로 설정
	CurrentStamina = MaxStamina;

	// 플레이어 컨트롤러 가져오기
	APlayerController* PlayerController = Cast<APlayerController>(Controller);

	if (PlayerController)
	{
		// 로컬 플레이어의 입력 서브시스템 가져오기
		UEnhancedInputLocalPlayerSubsystem* Subsystem =
			PlayerController->GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();

		if (Subsystem)
		{
			// 플레이어 입력 매핑 등록
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}
	}
	//몽타주 노티파이 신호 받을 수 있게 등록
	if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		AnimInstance->OnPlayMontageNotifyBegin.AddUniqueDynamic(this, &ATGPlayerCharacter::OnMontageNotifyBegin);
	}
}

// Called every frame
void ATGPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 회피 시간 관리
	if (DodgeRemainingTime > 0.f)
	{
		DodgeRemainingTime -= DeltaTime;

		// 회피 종료
		if (DodgeRemainingTime <= 0.f)
		{
			DodgeRemainingTime = 0.f;
			GetCharacterMovement()->StopMovementImmediately();
		}
	}
	// 회피 무적 시간 관리
	if (DodgeInvincibleRemainingTime > 0.f)
	{
		DodgeInvincibleRemainingTime -= DeltaTime;

		if (DodgeInvincibleRemainingTime <= 0.f)
		{
			DodgeInvincibleRemainingTime = 0.f;
		}
	}
	// 패링 시간 관리
	if (ParryRemainingTime > 0.f)
	{
		ParryRemainingTime -= DeltaTime;

		// 패링 종료
		if (ParryRemainingTime <= 0.f)
		{
			ParryRemainingTime = 0.f;
			UE_LOG(LogTemp, Warning, TEXT("패링 종료!"));
		}
	}
	// 기본 공격 쿨타임 관리
	if (BasicAttackCooldownRemainingTime > 0.f)
	{
		BasicAttackCooldownRemainingTime -= DeltaTime;

		if (BasicAttackCooldownRemainingTime <= 0.f)
		{
			BasicAttackCooldownRemainingTime = 0.f;
		}
	}

	// 스테미나 자연 회복
	if (CurrentStamina < MaxStamina)
	{
		CurrentStamina += StaminaRecoveryRate * DeltaTime;

		// 최대 스테미나를 초과하지 않도록 제한
		CurrentStamina = FMath::Min(CurrentStamina, MaxStamina);
	}
}

// Called to bind functionality to input
void ATGPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// Enhanced Input 컴포넌트로 변환
	UEnhancedInputComponent* EnhancedInputComponent =
		Cast<UEnhancedInputComponent>(PlayerInputComponent);

	if (EnhancedInputComponent)
	{
		// IA_Move 입력 연결
		EnhancedInputComponent->BindAction(
			MoveAction,
			ETriggerEvent::Triggered,
			this,
			&ATGPlayerCharacter::Move
		);

		// 카메라 시점 회전 입력 연결
		EnhancedInputComponent->BindAction(
			LookAction,
			ETriggerEvent::Triggered,
			this,
			&ATGPlayerCharacter::Look
		);
		// 회피 입력 연결
		EnhancedInputComponent->BindAction(
			DodgeAction,
			ETriggerEvent::Started,
			this,
			&ATGPlayerCharacter::Dodge
		);

		// 패링 입력 연결
		EnhancedInputComponent->BindAction(
			ParryAction,
			ETriggerEvent::Started,
			this,
			&ATGPlayerCharacter::Parry
		);

		// 기본 공격 연결
		EnhancedInputComponent->BindAction(
			BasicAttackAction,
			ETriggerEvent::Started,
			this,
			&ATGPlayerCharacter::TryBasicAttack
		);
	}


}

// 플레이어 이동 처리
void ATGPlayerCharacter::Move(const FInputActionValue& Value)
{
	// 입력받은 WASD 방향값
	const FVector2D MovementVector = Value.Get<FVector2D>();

	// 컨트롤러가 바라보는 방향 기준으로 이동
	if (Controller != nullptr)
	{
		const FRotator ControlRotation = Controller->GetControlRotation();

		// 좌우 회전만 사용
		const FRotator YawRotation(0.f, ControlRotation.Yaw, 0.f);

		// 전방 및 오른쪽 방향 계산
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// 실제 이동 입력 전달
		AddMovementInput(ForwardDirection, MovementVector.X);
		AddMovementInput(RightDirection, MovementVector.Y);
	}
}

// 회피 처리
void ATGPlayerCharacter::Dodge()
{
	// 회피 중이거나 패링 중이거나 회피 시간이 잘못 설정된 경우 무시
	if (DodgeRemainingTime > 0.f || ParryRemainingTime > 0.f || DodgeDuration <= 0.f)
	{
		return;
	}

	// 현재 시각과 마지막 회피 시각 비교
	const float CurrentTime = GetWorld()->GetTimeSeconds();

	// 직전 회피로부터 2초 이내라면 재회피 비용 적용
	const bool bIsRepeatedDodge =
		(CurrentTime - LastDodgeTime) <= DodgeRepeatInterval;

	const float RequiredStamina = bIsRepeatedDodge
		? RepeatedDodgeStaminaCost
		: DodgeStaminaCost;

	// 스테미나가 부족하면 회피 불가
	if (CurrentStamina < RequiredStamina)
	{
		return;
	}

	// 회피 스테미나 소모
	CurrentStamina -= RequiredStamina;

	// 마지막 회피 시각 갱신
	LastDodgeTime = CurrentTime;

	// 현재 이동 입력 방향 가져오기
	DodgeDirection = GetLastMovementInputVector();

	// 입력이 없으면 캐릭터 정면으로 회피
	if (DodgeDirection.IsNearlyZero())
	{
		DodgeDirection = GetActorForwardVector();
	}

	// 수평 방향으로 정규화
	DodgeDirection.Z = 0.f;
	DodgeDirection.Normalize();

	// 회피 시간 설정
	DodgeRemainingTime = DodgeDuration;

	// 회피 시작 시 무적 시간 설정
	DodgeInvincibleRemainingTime = DodgeInvincibleDuration;

	// 회피 시작 속도 적용
	LaunchCharacter(
		DodgeDirection * (DodgeDistance / DodgeDuration),
		true,
		false
	);
	bJustDodgeHandled = false;
	//회피 이펙트 재생

	PlayEffects(DodgeMontage, DodgeSound);
}

// 패링 처리
void ATGPlayerCharacter::Parry()
{
	// 이미 패링 중이거나 회피 중이면 패링 불가
	if (ParryRemainingTime > 0.f || DodgeRemainingTime > 0.f)
	{
		return;
	}

	// 스테미나가 부족하면 패링 불가
	if (CurrentStamina < ParryStaminaCost)
	{
		return;
	}

	// 패링 스테미나 소모
	CurrentStamina -= ParryStaminaCost;

	// 새로운 패링 시도이므로 성공 처리 상태 초기화
	bParrySuccessHandled = false;

	// 패링 판정 시간 시작
	ParryRemainingTime = ParryDuration;
	// 패링 이펙트 재생
	PlayEffects(ParryMontage, ParrySound);

	UE_LOG(LogTemp, Warning, TEXT("패링 시작!"));
}

// 현재 패링 중인지 확인
bool ATGPlayerCharacter::IsParrying() const
{
	return ParryRemainingTime > 0.f;
}

// 패링 성공 처리
void ATGPlayerCharacter::OnParrySuccess()
{
	// 패링 중이 아니거나 이미 환급했다면 무시
	if (!IsParrying() || bParrySuccessHandled)
	{
		return;
	}

	// 성공 환급은 한 번만 처리
	bParrySuccessHandled = true;

	CurrentStamina = FMath::Min(
		CurrentStamina + ParryStaminaCost,
		MaxStamina
	);
	//패링 성공 재생
	PlayEffects(SuccessParryMontage, SuccessParrySound);
}


// 현재 회피 무적 상태인지 확인
bool ATGPlayerCharacter::IsInvincible() const
{
	return DodgeInvincibleRemainingTime > 0.f;
}

// 카메라 시점 회전 처리
void ATGPlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookVector = Value.Get<FVector2D>();

	if (!Controller)
	{
		return;
	}

	FRotator ControlRotation = Controller->GetControlRotation();

	// 좌우 회전
	ControlRotation.Yaw += LookVector.X;

	// 상하 회전 (Pitch 제한)
	ControlRotation.Pitch = FMath::Clamp(
		ControlRotation.Pitch - LookVector.Y,
		-60.0f,
		60.0f
	);

	// Roll 고정
	ControlRotation.Roll = 0.0f;

	Controller->SetControlRotation(ControlRotation);
}
// 기본 공격 처리
void ATGPlayerCharacter::TryBasicAttack()
{
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance || !BasicAttackMontage || BasicAttackMontages.Num() == 0) return;

	// 회피/패링 중에는 공격 불가
	if (DodgeRemainingTime > 0.f || ParryRemainingTime > 0.f)
	{
		return;
	}

	// 공격 중 입력들어오면 다음 몽타주 색션 예약
	if (bIsAttacking)
	{
		const int32 CurrentIndex = GetBasicAttackIndex();
		const bool bHasNextSection =
			CurrentIndex != INDEX_NONE && BasicAttackMontages.IsValidIndex(CurrentIndex + 1);

		// 같은 섹션에서 중복 예약 방지
		if (bHasNextSection && QueuedComboIndex != CurrentIndex)
		{
			AnimInstance->Montage_SetNextSection(BasicAttackMontages[CurrentIndex],	BasicAttackMontages[CurrentIndex + 1], BasicAttackMontage);
			QueuedComboIndex = CurrentIndex;
		}
		return;
	}

	// 공격 쿨타임 있으면 반려
	if (BasicAttackCooldownRemainingTime > 0.f) return;

	// 1타부터 콤보 시작
	bIsAttacking = true;
	BasicAttackComboIndex = 0;
	QueuedComboIndex = INDEX_NONE;
	if (BasicAttackSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BasicAttackSound, GetActorLocation());
	}
	const float MontageLength = PlayAnimMontage(BasicAttackMontage, 1.f, BasicAttackMontages[0]);

	if (MontageLength <= 0.f)
	{
		bIsAttacking = false;
		return;
	}

	// 몽타주가 끝나거나 끊기면 콤보 초기화
	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &ATGPlayerCharacter::OnBasicAttackEnd);
	AnimInstance->Montage_SetEndDelegate(EndDelegate, BasicAttackMontage);

	// 공격 판정 종료는 몽타주 노티파이에서 같이 처리
	//bIsAttacking = false;
}
int32 ATGPlayerCharacter::ApplyBasicAttack()
{
	// 캐릭터 전방의 공격 판정 위치 계산
	const FVector AttackLocation =
		GetActorLocation() + GetActorForwardVector() * BasicAttackRange * 0.5f;

	// 공격 범위 설정
	const float AttackRadius = BasicAttackRange * 0.5f;

	// 공격 범위에 들어온 액터 검색
	TArray<FOverlapResult> OverlapResults;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	GetWorld()->OverlapMultiByChannel(
		OverlapResults,
		AttackLocation,
		FQuat::Identity,
		ECC_Pawn,
		FCollisionShape::MakeSphere(AttackRadius),
		QueryParams
	);

	// 이미 데미지를 적용한 대상 목록
	TSet<AActor*> DamagedActors;

	// 검색된 대상에게 데미지 적용
	for (const FOverlapResult& OverlapResult : OverlapResults)
	{
		AActor* HitActor = OverlapResult.GetActor();

		// 대상이 없거나 이미 공격한 대상이면 건너뛰기
		if (!HitActor || DamagedActors.Contains(HitActor))
		{
			continue;
		}

		// 데미지 적용 대상 등록
		DamagedActors.Add(HitActor);

		// 대상에게 데미지 전달
		UGameplayStatics::ApplyDamage(
			HitActor,
			BasicAttackDamage,
			GetController(),
			this,
			nullptr
		);
	}
	return DamagedActors.Num();
}
#pragma region MontageAndSFX
void ATGPlayerCharacter::PlayEffects(UAnimMontage* Montage, USoundBase* Sound, float PlayRate) //몽타주 및 이펙트 재생
{
	if (Montage)
	{
		PlayAnimMontage(Montage, PlayRate);
	}
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
}
int32 ATGPlayerCharacter::GetBasicAttackIndex() const
{
	const UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;

	if (!AnimInstance || !BasicAttackMontage) return INDEX_NONE;

	const FName CurrentSection = AnimInstance->Montage_GetCurrentSection(BasicAttackMontage);
	return BasicAttackMontages.IndexOfByKey(CurrentSection);
}

// 기본 공격 몽타주 종료 처리
void ATGPlayerCharacter::OnBasicAttackEnd(UAnimMontage* Montage, bool bInterrupted)
{
	// 회피/패링 시 콤보 초기화
	bIsAttacking = false;
	BasicAttackComboIndex = 0;
	QueuedComboIndex = INDEX_NONE;

	// 콤보가 끝난 뒤부터 쿨타임 시작
	BasicAttackCooldownRemainingTime = BasicAttackCooldown;
}

// 몽타주 노티파이 수신
void ATGPlayerCharacter::OnMontageNotifyBegin(FName NotifyName, const FBranchingPointNotifyPayload& BranchingPointPayload)
{
	// 다른 몽타주에 Hit 노티파이 들어가는거 방지용
	if (!bIsAttacking || NotifyName != BasicAttackNotify || BranchingPointPayload.SequenceAsset != BasicAttackMontage) return;

	BasicAttackComboIndex = FMath::Max(0, GetBasicAttackIndex());

	// 타격 사운드 하나 이상 타격 성공시 사운드 재생
	const int32 bHitCount = ApplyBasicAttack();
	if (bHitCount > 0 && BasicAttackHitSound)
	{
		for (int i = 0; i < bHitCount; i++) {
			UGameplayStatics::PlaySoundAtLocation(this, BasicAttackHitSound, GetActorLocation());
		}
	}
	ApplyBasicAttack();
}
#pragma endregion
