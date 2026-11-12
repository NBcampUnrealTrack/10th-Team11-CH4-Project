#include "MonsterSpawn/TGPracticeYard.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/DamageEvents.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "TGPlayerCharacter.h"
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
}

ATGPracticeYard::ATGPracticeYard()
{
	PrimaryActorTick.bCanEverTick = true;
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
		if (const UDataTable* Table = QuestTable.LoadSynchronous())
		{
			History->RegisterQuests(*Table);
		}
	}
}

bool ATGPracticeYard::IsActive(FName Id) const
{
	FTGHuntQuestProgress P;
	return History && History->GetQuestProgress(Id, P) && P.State == ETGHuntQuestState::Active;
}

void ATGPracticeYard::ShowBoard(const FString& Text)
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport || (Board && LastText == Text))
	{
		return;
	}
	if (!Board)
	{
		Board = SNew(SVerticalBox)
			.Visibility(EVisibility::HitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SBorder).Padding(FMargin(12.f, 2.f))
				.Visibility_Lambda([this]() { return bCue ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor::Black)
				[SNew(STextBlock).Text(FText::FromString(TEXT("┄  ┄  ┄  ┄  ┄"))).ColorAndOpacity(FLinearColor::White)]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 42.f)
			[
				SNew(SBorder).Padding(FMargin(22.f, 12.f))
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.93f, 0.84f, 0.64f))
				[
					SAssignNew(BoardText, STextBlock).ColorAndOpacity(FLinearColor(0.09f, 0.06f, 0.035f))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 18))
				]
			];
		Viewport->AddViewportWidgetContent(Board.ToSharedRef(), 12);
	}
	BoardText->SetText(FText::FromString(Text));
	LastText = Text;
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
		if (FVector::DistSquared(Position, Elder->GetComponentLocation()) > FMath::Square(350.f))
		{
			bTalking = false;
			HideBoard();
			return;
		}
		ShowBoard(bTalking ? TEXT("촌장  “저 연습목에서 세 번 이어 베어 보게.”   [E] 대화 마치기") : TEXT("연습 마당  ·  [E] 촌장과 대화"));
		if (PC->WasInputKeyJustPressed(EKeys::E))
		{
			if (bTalking)
			{
				History->RecordPracticeAction(Practice::Talk);
				bEntered = bInside;
			}
			bTalking = !bTalking;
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
	if (FVector::DistSquared2D(Player.GetActorLocation(), GetActorLocation()) > FMath::Square(400.f) && !bCue)
	{
		StrikeTimer = 0.f;
		ShowBoard(TEXT("연습목 가까이 다가가세요."));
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
