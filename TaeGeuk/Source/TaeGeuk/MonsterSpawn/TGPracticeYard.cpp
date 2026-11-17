#include "MonsterSpawn/TGPracticeYard.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/DamageEvents.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "TGPlayerCharacter.h"
#include "UI/TGHUD.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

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
		First.Text = NSLOCTEXT("TGPracticeYard", "ElderLine1", "마교 잔당이 다시 계곡에 모여들고 있소.\n무림맹은 소식조차 없으니… 자네가 길을 열어 주겠나?");
		First.SubText = NSLOCTEXT("TGPracticeYard", "ElderSub1", "계곡 앞쪽부터 잔당을 쓸어 주면 사례는 꼭 하리다.");
		FTGDialoguePage& Second = Pages.AddDefaulted_GetRef();
		Second.Text = NSLOCTEXT("TGPracticeYard", "ElderLine2", "그 전에 몸부터 풀고 가게.\n저 연습목에서 세 번 이어 베어 보게.");
		Second.SubText = NSLOCTEXT("TGPracticeYard", "ElderSub2", "마당을 벗어나면 연습은 언제든 건너뛰어도 좋네.");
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

	Elder = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("PracticeElder"));
	Elder->SetupAttachment(GetRootComponent());
	Elder->SetRelativeLocation(FVector(320.f, 120.f, -100.f));
	Elder->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Monk(TEXT("/Game/Taegeuk/Characters/NPC/Assets/CivilianMonk/SK_CivilianMonk.SK_CivilianMonk"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> Idle(TEXT("/Game/Taegeuk/Characters/NPC/Animation/CivilianMonk/ABP_CivilianMonk"));
	Elder->SetSkeletalMeshAsset(Monk.Object);
	Elder->SetAnimInstanceClass(Idle.Class);
	QuestTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Taegeuk/Quest/DT_HuntQuests.DT_HuntQuests")));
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

void ATGPracticeYard::ShowBoard(const FString&)
{
	if (!bCue)
	{
		HideBoard();
		return;
	}
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport || Board)
	{
		return;
	}
	Board = SNew(SVerticalBox)
		.Visibility(EVisibility::HitTestInvisible)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor::White)
			.Padding(FMargin(12.f, 2.f))
		];
	Viewport->AddViewportWidgetContent(Board.ToSharedRef(), 12);
}

void ATGPracticeYard::HideBoard()
{
	if (Board && GetWorld()->GetGameViewport())
	{
		GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Board.ToSharedRef());
	}
	Board.Reset();
	BoardText.Reset();
	LastText.Reset();
}

void ATGPracticeYard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ATGPlayerCharacter* Player = PC ? Cast<ATGPlayerCharacter>(PC->GetPawn()) : nullptr;
	if (!History || !Player || Player->bIsDead || !PC->IsLocalController() || History->WasPracticeSkipped())
	{
		HideBoard();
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
				bEntered = bInside;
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
			HideBoard();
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
	if (!bInside)
	{
		if (bEntered && (IsActive(Practice::Combo) || IsActive(Practice::Parry) || IsActive(Practice::Dodge) || IsActive(Practice::Gourd)))
		{
			History->SkipPractice();
		}
		HideBoard();
		return;
	}
	bEntered = true;
	if (IsActive(Practice::Combo))
	{
		ShowBoard(TEXT("연습 1/4  ·  이동·공격    [좌클릭] 연습목에 3단 콤보를 적중시키세요."));
	}
	else if (IsActive(Practice::Parry) || IsActive(Practice::Dodge))
	{
		TrainDefense(*Player, IsActive(Practice::Parry) ? Practice::Parry : Practice::Dodge, DeltaSeconds);
	}
	else if (IsActive(Practice::Gourd))
	{
		ShowBoard(TEXT("연습 4/4  ·  [V] 연습용 호리병을 한 번 마시세요."));
		if (PC->WasInputKeyJustPressed(EKeys::V) && History->RecordPracticeAction(Practice::Gourd))
		{
			Player->CurrentHealth = FMath::Min(Player->MaxHealth, Player->CurrentHealth + Player->MaxHealth * 0.1f);
			Player->OnHealthChanged.Broadcast(Player->CurrentHealth, Player->MaxHealth);
			HideBoard();
		}
	}
	else
	{
		HideBoard();
	}
}

void ATGPracticeYard::TrainDefense(ATGPlayerCharacter& Player, FName Id, float DeltaSeconds)
{
	FTGHuntQuestProgress P;
	History->GetQuestProgress(Id, P);
	const bool bParry = Id == Practice::Parry;
	bool bNearTarget = false;
	for (TActorIterator<ATGPracticeYard> Target(GetWorld()); Target; ++Target)
	{
		if (FVector::DistSquared2D(Player.GetActorLocation(), Target->GetActorLocation()) <= FMath::Square(400.f))
		{
			bNearTarget = true;
			break;
		}
	}
	if (!bNearTarget)
	{
		StrikeTimer = 0.f;
		bCue = false;
		HideBoard();
		return;
	}

	StrikeTimer += DeltaSeconds;
	if (!bCue && StrikeTimer >= 1.2f)
	{
		bCue = true;
		StrikeTimer = 0.f;
	}
	ShowBoard(FString::Printf(TEXT("%s    %d/2    %s"), bParry ? TEXT("연습 2/4 · [우클릭] 패링") : TEXT("연습 3/4 · [Shift] 회피"),
		P.CurrentKills, bCue ? TEXT("┄ ┄ ┄   지금 방어하세요!") : TEXT("흰 점선을 기다리세요.")));
	if (!bCue)
	{
		return;
	}

	bool bSuccess = false;
	if (bParry && Player.GetController<APlayerController>()->WasInputKeyJustPressed(EKeys::RightMouseButton) && Player.IsParrying() && !Player.bParrySuccessHandled)
	{
		Player.OnParrySuccess();
		bSuccess = Player.bParrySuccessHandled;
	}
	else if (!bParry && (Player.GetController<APlayerController>()->WasInputKeyJustPressed(EKeys::LeftShift) || Player.GetController<APlayerController>()->WasInputKeyJustPressed(EKeys::RightShift)) && Player.DodgeInvincibleRemainingTime > 0.f && !Player.bJustDodgeHandled)
	{
		Player.TakeDamage(0.f, FDamageEvent(), nullptr, this);
		bSuccess = Player.bJustDodgeHandled;
	}
	if (bSuccess || StrikeTimer >= 0.8f)
	{
		bCue = false;
		StrikeTimer = 0.f;
	}
	if (bSuccess)
	{
		History->RecordPracticeAction(Id);
	}
}

float ATGPracticeYard::TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
	ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(Causer);
	if (!IsActive(Practice::Combo) || !Player || Player->GetController() != InstigatorController || !Player->bIsAttacking || Damage <= 0.f)
	{
		return 0.f;
	}
	UAnimInstance* Anim = Player->GetMesh()->GetAnimInstance();
	FAnimMontageInstance* Attack = Anim ? Anim->GetActiveInstanceForMontage(Player->BasicAttackMontage) : nullptr;
	if (!Attack)
	{
		return 0.f;
	}
	const int32 Index = Player->GetBasicAttackIndex();
	if (ComboInstance != Attack->GetInstanceID() || Index == 0)
	{
		ComboInstance = Attack->GetInstanceID();
		NextHit = 0;
	}
	if (Index == NextHit)
	{
		++NextHit;
		if (NextHit == 3)
		{
			History->RecordPracticeAction(Practice::Combo);
		}
	}
	return Damage;
}

void ATGPracticeYard::EndPlay(const EEndPlayReason::Type Reason)
{
	HideBoard();
	Super::EndPlay(Reason);
}

FVector ATGPracticeYard::GetElderGuideLocation() const
{
	AActor* Chief = Practice::FindVillageChief(GetWorld(), Elder->GetComponentLocation());
	return Chief ? Chief->GetActorLocation() : Elder->GetComponentLocation();
}
