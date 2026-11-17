#include "MonsterSpawn/TGPortalVisual.h"

#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "NiagaraComponent.h"

ATGPortalVisual::ATGPortalVisual()
{
	PrimaryActorTick.bCanEverTick = false;
	SetActorEnableCollision(false);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PortalVisualRoot"));
	VisualRoot->SetupAttachment(GetRootComponent());
	Effect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("PortalEffect"));
	Effect->SetupAttachment(VisualRoot);
	Effect->SetAutoActivate(false);
	Effect->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Effect->SetCanEverAffectNavigation(false);
	// 기본 에셋을 지정하지 않는다. 디자이너가 선택한 연출만 표시한다.
}

void ATGPortalVisual::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer) { return; }
	History = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSpawnHistory>() : nullptr;
	if (History && !RequiredQuest.IsNone())
	{
		History->OnQuestChanged.AddUniqueDynamic(this, &ThisClass::QuestChanged);
	}
	RefreshAvailability();
}

void ATGPortalVisual::RefreshAvailability()
{
	if (RequiredQuest.IsNone())
	{
		SetPortalAvailable(bInitiallyAvailable);
		return;
	}
	FTGHuntQuestProgress Progress;
	const bool bKnown = History && History->GetQuestProgress(RequiredQuest, Progress);
	SetPortalAvailable(bKnown && (Progress.State == ETGHuntQuestState::Completed
		|| (bAllowSkippedQuest && Progress.State == ETGHuntQuestState::Skipped)));
}

void ATGPortalVisual::QuestChanged(FName Id, FTGHuntQuestProgress Progress)
{
	if (Id == RequiredQuest) { RefreshAvailability(); }
}

void ATGPortalVisual::SetPortalAvailable(bool bAvailable)
{
	if (bVisualInitialized && bPortalAvailable == bAvailable) { return; }
	bVisualInitialized = true;
	bPortalAvailable = bAvailable;
	VisualRoot->SetVisibility(bAvailable, true);
	VisualRoot->SetHiddenInGame(!bAvailable, true);
	if (bAvailable) { Effect->Activate(true); }
	else { Effect->DeactivateImmediate(); }
	OnPortalAvailabilityChanged(bAvailable);
}

void ATGPortalVisual::EndPlay(const EEndPlayReason::Type Reason)
{
	if (History) { History->OnQuestChanged.RemoveDynamic(this, &ThisClass::QuestChanged); }
	Super::EndPlay(Reason);
}
