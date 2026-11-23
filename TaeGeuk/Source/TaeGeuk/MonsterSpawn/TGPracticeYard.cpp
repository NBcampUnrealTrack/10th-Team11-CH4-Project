#include "MonsterSpawn/TGPracticeYard.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/DamageEvents.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "TGPlayerCharacter.h"
#include "UI/TGHUD.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"

namespace Practice
{
	const FName Talk(TEXT("PracticeTalk"));
	const FName Combo(TEXT("PracticeCombo"));
	const FName Parry(TEXT("PracticeParry"));
	const FName Dodge(TEXT("PracticeDodge"));
	const FName Gourd(TEXT("PracticeGourd"));

	// 촌장 대화
	const TCHAR* const ElderPortrait = TEXT("/Game/Taegeuk/UI/Textures/Extra/T_portrait_chief.T_portrait_chief");

	// 마을에 따로 세운 촌장이 있으면 대화 거리와 표시를 그 촌장 기준으로
	AActor* FindVillageChief(UWorld* World, const FVector& Near)
	{
		static TSoftClassPtr<AActor> ChiefClass(FSoftObjectPath(TEXT("/Game/Taegeuk/Characters/NPC/Blueprint/Common/BP_VillageChief.BP_VillageChief_C")));
		UClass* Class = ChiefClass.LoadSynchronous();
		AActor* Best = nullptr;
		float BestDistance = FMath::Square(500.f);
		if (World && Class)
		{
			for (TActorIterator<AActor> It(World, Class); It; ++It)
			{
				const float Distance = FVector::DistSquared(It->GetActorLocation(), Near);
				if (Distance < BestDistance)
				{
					BestDistance = Distance;
					Best = *It;
				}
			}
		}
		return Best;
	}

	TArray<FTGDialoguePage> ElderPages()
	{
		TArray<FTGDialoguePage> Pages;
		FTGDialoguePage& First = Pages.AddDefaulted_GetRef();
		First.Text = NSLOCTEXT("TGPracticeYard", "ElderLine1", "마교(魔敎)의 잔당이 다시 마을 뒷편에 똬리를 틀었소.\n무림맹(武林盟)은 감감무소식이니… 소협이 검을 들어 주겠소?");
		First.SubText = NSLOCTEXT("TGPracticeYard", "ElderSub1", "마을 뒷편 초입의 마졸부터 베어 준다면, 이 은혜는 반드시 갚으리다.");
		FTGDialoguePage& Second = Pages.AddDefaulted_GetRef();
		Second.Text = NSLOCTEXT("TGPracticeYard", "ElderLine2", "허나 그 전에 검부터 깨우고 가시오.\n저 허수아비에 삼연격을 꽂아 보시오.");
		Second.SubText = NSLOCTEXT("TGPracticeYard", "ElderSub2", "연무장을 벗어나면 수련은 언제든 건너뛸 수 있소.");
		return Pages;
	}
}

ATGPracticeYard::ATGPracticeYard()
{
	PrimaryActorTick.bCanEverTick = true;
	// 적 기본 클래스는 공격 범위 표시 때만 틱을 켜므로(11/15) 촌장 대화 · 연습 진행을 틱에서 처리하는 마당은 켜고 시작 (11/17 퀘스트 연계 멈춤)
	PrimaryActorTick.bStartWithTickEnabled = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetCapsuleComponent()->InitCapsuleSize(72.f, 106.f);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	GetCharacterMovement()->DefaultLandMovementMode = MOVE_None;
	GetCharacterMovement()->SetComponentTickEnabled(false);

	TrainingArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("TrainingArmPivot"));
	TrainingArmPivot->SetupAttachment(GetRootComponent());
	TrainingArm = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TrainingArm"));
	TrainingArm->SetupAttachment(TrainingArmPivot);
	TrainingArm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TrainingArm->SetCanEverAffectNavigation(false);
	TrainingArm->SetCastShadow(false);
	TrainingArm->SetHiddenInGame(true);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ArmMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	TrainingArm->SetStaticMesh(ArmMesh.Object);

	Elder = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("PracticeElder"));
	Elder->SetupAttachment(GetRootComponent());
	Elder->SetRelativeLocation(FVector(320.f, 120.f, -100.f));
	Elder->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Monk(TEXT("/Game/Taegeuk/Characters/NPC/Assets/CivilianMonk/SK_CivilianMonk.SK_CivilianMonk"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> Idle(TEXT("/Game/Taegeuk/Characters/NPC/Animation/CivilianMonk/ABP_CivilianMonk"));
	Elder->SetSkeletalMeshAsset(Monk.Object);
	Elder->SetAnimInstanceClass(Idle.Class);
	QuestTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Taegeuk/Quest/DT_HuntQuests.DT_HuntQuests")));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AttackAnimation(TEXT("/Game/_ThirdParty/Maps/Village/Meshes/Scarecrow/SkeletalMeshes/AS_Scarecrow_Attack180.AS_Scarecrow_Attack180"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HitAnimation(TEXT("/Game/_ThirdParty/Maps/Village/Meshes/Scarecrow/SkeletalMeshes/AS_Scarecrow_HitReact.AS_Scarecrow_HitReact"));
	TrainingAttackAnimation = AttackAnimation.Object;
	TrainingHitAnimation = HitAnimation.Object;
}

void ATGPracticeYard::BeginPlay()
{
	Super::BeginPlay();
	GetCharacterMovement()->DisableMovement();
	GetCharacterMovement()->SetComponentTickEnabled(false);
	if (GetGameInstance() && GetNetMode() != NM_Client)
	{
		History = GetGameInstance()->GetSubsystem<UTGSpawnHistory>();
		if (ActorHasTag(TEXT("PracticeTargetOnly")))
		{
			Elder->SetVisibility(false);
			SetActorTickEnabled(false);
			return;
		}
		if (const UDataTable* Table = QuestTable.LoadSynchronous())
		{
			History->RegisterQuests(*Table);
		}
		SetActorTickEnabled(true);
	}
}

bool ATGPracticeYard::IsActive(FName Id) const
{
	FTGHuntQuestProgress P;
	return History && History->GetQuestProgress(Id, P) && P.State == ETGHuntQuestState::Active;
}

void ATGPracticeYard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ATGPlayerCharacter* Player = PC ? Cast<ATGPlayerCharacter>(PC->GetPawn()) : nullptr;
	if (!History || !Player || Player->bIsDead || !PC->IsLocalController() || History->WasPracticeSkipped())
	{
		ResetDefenseAttack();
		return;
	}

	const FVector Position = Player->GetActorLocation();
	const bool bInside = FVector::DistSquared(Position, GetActorLocation()) <= FMath::Square(YardRadius);
	if (IsActive(Practice::Talk))
	{
		ATGHUD* HUD = Cast<ATGHUD>(PC->GetHUD());
		// 대화창이 닫히면 대화 완료
		if (bTalking)
		{
			if (!HUD || !HUD->IsInDialogue())
			{
				bTalking = false;
				History->RecordPracticeAction(Practice::Talk);
			}
			return;
		}
		AActor* Chief = Practice::FindVillageChief(GetWorld(), Elder->GetComponentLocation());
		const FVector TalkPoint = Chief ? Chief->GetActorLocation() : Elder->GetComponentLocation();
		if (FVector::DistSquared(Position, TalkPoint) > FMath::Square(350.f))
		{
			if (HUD)
			{
				HUD->HideInteractPromptFor(Chief ? static_cast<UObject*>(Chief) : Elder.Get());
			}
			ResetDefenseAttack();
			return;
		}
		if (HUD)
		{
			const FText ElderName = NSLOCTEXT("TGPracticeYard", "ElderName", "촌장");
			const FText TalkAction = NSLOCTEXT("TGPracticeYard", "ElderTalk", "대화");
			if (Chief)
			{
				HUD->ShowInteractPrompt(Chief, ElderName, TalkAction);
			}
			else
			{
				HUD->ShowInteractPromptAt(Elder, ElderName, TalkAction);
			}
			// F는 HUD가 한곳에서 받아 넘김 (보상 창 · 마을 사람 대화와 겹치지 않게)
			if (HUD->ConsumeInteractPress(Chief ? static_cast<UObject*>(Chief) : Elder.Get()))
			{
				HUD->StartDialogue(ElderName, LoadObject<UTexture2D>(nullptr, Practice::ElderPortrait), Practice::ElderPages());
				bTalking = HUD->IsInDialogue();
			}
		}
		return;
	}
	// 호리병은 실제로 마시는 동작이 시작될 때 셈. 마당 밖에서 마셔도 됨
	if (IsActive(Practice::Gourd))
	{
		UAnimInstance* Anim = Player->GetMesh()->GetAnimInstance();
		if (Anim && Player->HealMontage && Anim->Montage_IsPlaying(Player->HealMontage))
		{
			History->RecordPracticeAction(Practice::Gourd);
		}
	}
	// 마당 밖으로 나가도 연습은 이어지고, 건너뛰기는 마을 어귀 막 앞에서 F로만 받음(TGVillageTutorialExit)
	// 촌장이 마당 반경 경계에 서 있어 거리로 판정하면 몇 걸음 만에 연습이 건너뛰어지기 때문
	if (!bInside)
	{
		ResetDefenseAttack();
		return;
	}
	if (IsActive(Practice::Parry) || IsActive(Practice::Dodge))
	{
		TrainDefense(*Player, IsActive(Practice::Parry) ? Practice::Parry : Practice::Dodge, DeltaSeconds);
	}
	else
	{
		ResetDefenseAttack();
	}
}

void ATGPracticeYard::UpdateTrainingArm(float Yaw)
{
	TrainingArmPivot->SetWorldRotation(FRotator(0.f, Yaw, 0.f));
	TrainingArm->SetRelativeLocation(FVector(ArmLength * 0.5f, 0.f, 0.f));
	TrainingArm->SetRelativeScale3D(FVector(ArmLength / 100.f, ArmRadius * 0.02f, ArmRadius * 0.02f));
	TrainingArm->SetHiddenInGame(!bUseRotatingArm);
}

void ATGPracticeYard::OnTrainingAttackStarted_Implementation(bool bParryLesson)
{
	if (TrainingAttackAnimation)
	{
		GetMesh()->PlayAnimation(TrainingAttackAnimation, false);
		return;
	}
	if (TrainingAttackMontage) { PlayAnimMontage(TrainingAttackMontage); }
}

void ATGPracticeYard::OnTrainingAttackEnded_Implementation()
{
	TrainingArm->SetHiddenInGame(true);
	if (TrainingAttackMontage) { StopAnimMontage(TrainingAttackMontage); }
}

void ATGPracticeYard::OnTrainingHit_Implementation()
{
	if (IsActive(Practice::Parry) || IsActive(Practice::Dodge)) { return; }
	if (TrainingHitAnimation)
	{
		GetMesh()->PlayAnimation(TrainingHitAnimation, false);
		return;
	}
	if (TrainingHitMontage) { PlayAnimMontage(TrainingHitMontage); }
}

void ATGPracticeYard::ResetDefenseAttack()
{
	if (ATGPracticeYard* Target = DefenseTarget.Get()) { Target->OnTrainingAttackEnded(); }
	DefenseTarget.Reset();
	DefenseQuest = NAME_None;
	StrikeTimer = 0.f;
	SwingElapsed = 0.f;
	bSwinging = false;
	bContactResolved = false;
}

void ATGPracticeYard::TrainDefense(ATGPlayerCharacter& Player, FName Id, float DeltaSeconds)
{
	ATGPracticeYard* Target = nullptr;
	float Distance = FMath::Square(400.f);
	for (TActorIterator<ATGPracticeYard> It(GetWorld()); It; ++It)
	{
		const float Candidate = FVector::DistSquared2D(Player.GetActorLocation(), It->GetActorLocation());
		if (Candidate < Distance) { Target = *It; Distance = Candidate; }
	}
	if (!Target || DefenseQuest != Id || (DefenseTarget.IsValid() && DefenseTarget.Get() != Target))
	{
		ResetDefenseAttack();
	}
	if (!Target) { return; }
	DefenseTarget = Target;
	DefenseQuest = Id;
	const bool bParry = Id == Practice::Parry;
	if (!bSwinging)
	{
		StrikeTimer += DeltaSeconds;
		if (StrikeTimer < FMath::Max(0.1f, Target->AttackInterval)) { return; }
		// 회피 중인 플레이어를 추적하지 않고 시작 방향을 고정한다.
		SwingYaw = (Player.GetActorLocation() - Target->GetActorLocation()).Rotation().Yaw - 100.f;
		SwingElapsed = 0.f;
		bSwinging = true;
		bContactResolved = false;
		Target->UpdateTrainingArm(SwingYaw);
		Target->OnTrainingAttackStarted(bParry);
		PreviousTip = Target->GetMesh()->DoesSocketExist(Target->AttackTipSocket)
			? Target->GetMesh()->GetSocketLocation(Target->AttackTipSocket)
			: Target->TrainingArmPivot->GetComponentLocation() + FRotator(0.f, SwingYaw, 0.f).Vector() * Target->ArmLength;
		return;
	}
	const float Windup = FMath::Max(0.1f, Target->WindupDuration);
	const float Duration = FMath::Max(0.1f, Target->SwingDuration);
	const float Before = FMath::Clamp((SwingElapsed - Windup) / Duration, 0.f, 1.f);
	SwingElapsed += DeltaSeconds;
	const float After = FMath::Clamp((SwingElapsed - Windup) / Duration, 0.f, 1.f);
	Target->UpdateTrainingArm(SwingYaw + 200.f * After);
	if (SwingElapsed < Windup) { return; }

	const UCapsuleComponent* Capsule = Player.GetCapsuleComponent();
	const FVector Center = Capsule->GetComponentLocation();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfSegment = FMath::Max(0.f, Capsule->GetScaledCapsuleHalfHeight() - Radius);
	const FVector Bottom = Center - FVector(0.f, 0.f, HalfSegment);
	const FVector Top = Center + FVector(0.f, 0.f, HalfSegment);
	const FVector Pivot = Target->TrainingArmPivot->GetComponentLocation();
	bool bTouching = false;
	auto Touches = [&](const FVector& Start, const FVector& End)
	{
		FVector OnArm, OnCapsule;
		FMath::SegmentDistToSegmentSafe(Start, End, Bottom, Top, OnArm, OnCapsule);
		return FVector::DistSquared(OnArm, OnCapsule) <= FMath::Square(Radius + Target->ArmRadius);
	};
	if (!Target->AttackTipSocket.IsNone() && Target->GetMesh()->DoesSocketExist(Target->AttackTipSocket))
	{
		const FVector Tip = Target->GetMesh()->GetSocketLocation(Target->AttackTipSocket);
		bTouching = Touches(PreviousTip, Tip) || Touches(Pivot, Tip);
		PreviousTip = Tip;
	}
	else
	{
		// 저프레임에서도 팔이 캡슐을 통과하지 않도록 회전 구간을 나눠 검사한다.
		const int32 Steps = FMath::Max(1, FMath::CeilToInt((After - Before) * 200.f / 3.f));
		for (int32 Index = 0; Index <= Steps && !bTouching; ++Index)
		{
			const float Alpha = FMath::Lerp(Before, After, static_cast<float>(Index) / Steps);
			const FVector Tip = Pivot + FRotator(0.f, SwingYaw + 200.f * Alpha, 0.f).Vector() * Target->ArmLength;
			bTouching = Touches(Pivot, Tip);
		}
	}
	if (bTouching && !bContactResolved)
	{
		bContactResolved = true;
		bool bSuccess = false;
		if (bParry && Player.IsParrying() && !Player.bParrySuccessHandled)
		{
			Player.OnParrySuccess();
			bSuccess = Player.bParrySuccessHandled;
		}
		else if (!bParry && Player.DodgeInvincibleRemainingTime > 0.f && !Player.bJustDodgeHandled)
		{
			// 무적 분기에서만 기존 회피 연출을 실행한다. 실패에는 피해 함수를 호출하지 않는다.
			Player.TakeDamage(0.f, FDamageEvent(), nullptr, Target);
			bSuccess = Player.bJustDodgeHandled;
		}
		Target->OnTrainingDefenseResolved(&Player, bSuccess, bParry);
		if (bSuccess)
		{
			History->RecordPracticeAction(Id);
			ResetDefenseAttack();
			return;
		}
	}
	if (After >= 1.f) { ResetDefenseAttack(); }
}

bool FTGPracticeComboProgress::RecordHit(int32 Index, int32 Instance, double Now, double ExpiresAt)
{
	if (Index < 0 || Index > 2 || Instance == INDEX_NONE) { return false; }
	// 한 타의 다중 피해 이벤트는 한 번만 센다. 몽타주 교체는 연격을 끊지 않는다.
	if (LastInstance == Instance && LastIndex == Index) { return false; }
	if (Now > Expiration || Index == 0) { NextHit = 0; }
	LastInstance = Instance;
	LastIndex = Index;
	Expiration = ExpiresAt;
	if (Index != NextHit)
	{
		NextHit = 0;
		return false;
	}
	return ++NextHit == 3;
}

float ATGPracticeYard::TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
	ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(Causer);
	if (!HasAuthority() || !Player || Player->GetController() != InstigatorController || Damage <= 0.f)
	{
		return 0.f;
	}
	// 몬스터의 체력/사망 처리는 건너뛰고 기존 HUD와 타격 효과의 피해 이벤트를 재사용한다.
	const float ActualDamage = AActor::TakeDamage(Damage, Event, InstigatorController, Causer);
	if (ActualDamage <= 0.f) { return 0.f; }
	if (IsActive(Practice::Parry) || IsActive(Practice::Dodge)) { return ActualDamage; }
	OnTrainingHit();
	if (!IsActive(Practice::Combo) || !Player->bIsAttacking) { return ActualDamage; }
	UAnimInstance* Anim = Player->GetMesh()->GetAnimInstance();
	UAnimMontage* Montage = Player->GetActiveSpecialAttackMontage();
	int32 Index = Player->GetBasicAttackIndex();
	if (Montage == Player->ForwardAttackMontage && Montage)
	{
		Index = 0;
	}
	else if (Montage == Player->DodgeAttackMontage && Montage)
	{
		Index = Player->BasicAttackComboIndex;
	}
	else if (Montage)
	{
		// 반격과 스킬은 기본 3연격의 적중으로 세지 않는다.
		return ActualDamage;
	}
	else
	{
		Montage = Player->BasicAttackMontage;
	}
	FAnimMontageInstance* Attack = Anim && Montage ? Anim->GetActiveInstanceForMontage(Montage) : nullptr;
	if (!Attack)
	{
		return ActualDamage;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const double Remaining = FMath::Max(0.f, Montage->GetPlayLength() - Attack->GetPosition()) / FMath::Max(0.1f, FMath::Abs(Attack->GetPlayRate()));
	if (ComboProgress.RecordHit(Index, Attack->GetInstanceID(), Now, Now + Remaining + FMath::Max(0.1f, Player->ComboResetTime)))
	{
		History->RecordPracticeAction(Practice::Combo);
	}
	return ActualDamage;
}

void ATGPracticeYard::EndPlay(const EEndPlayReason::Type Reason)
{
	ResetDefenseAttack();
	Super::EndPlay(Reason);
}

FVector ATGPracticeYard::GetElderGuideLocation() const
{
	AActor* Chief = Practice::FindVillageChief(GetWorld(), Elder->GetComponentLocation());
	return Chief ? Chief->GetActorLocation() : Elder->GetComponentLocation();
}
