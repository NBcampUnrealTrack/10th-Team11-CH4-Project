#include "MonsterSpawn/TGQuestHUDSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "UI/TGHUD.h"
#include "UI/TGHUDWidget.h"
#include "TimerManager.h"

void UTGQuestHUDSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_DedicatedServer || !InWorld.GetGameInstance())
	{
		return;
	}

	History = InWorld.GetGameInstance()->GetSubsystem<UTGSpawnHistory>();
	Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Taegeuk/Quest/DT_HuntQuests.DT_HuntQuests"));
	if (!History.IsValid() || !Table || Table->GetRowStruct() != FTGHuntQuestRow::StaticStruct())
	{
		return;
	}
	History->RegisterQuests(*Table);
	History->OnQuestChanged.AddUniqueDynamic(this, &UTGQuestHUDSubsystem::QuestChanged);
	InWorld.GetTimerManager().SetTimer(WidgetTimer, this, &UTGQuestHUDSubsystem::FindWidget, 0.2f, true);
	FindWidget();
}

void UTGQuestHUDSubsystem::FindWidget()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const ATGHUD* HUD = PC ? Cast<ATGHUD>(PC->GetHUD()) : nullptr;
	UTGHUDWidget* Current = HUD ? HUD->GetHUDWidget() : nullptr;
	if (Widget.Get() != Current)
	{
		Widget = Current;
		Refresh();
	}
}

void UTGQuestHUDSubsystem::QuestChanged(FName QuestId, FTGHuntQuestProgress Progress)
{
	Refresh();
}

void UTGQuestHUDSubsystem::Refresh()
{
	if (!Widget.IsValid() || !History.IsValid())
	{
		return;
	}

	// 연습과 사냥이 동시에 활성화되면 연습을 먼저 표시한다.
	const FTGHuntQuestRow* Selected = nullptr;
	FTGHuntQuestProgress Active;
	const bool bMonsterField = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_VillageWorldone");
	for (const FName Id : Table->GetRowNames())
	{
		const FTGHuntQuestRow* Row = Table->FindRow<FTGHuntQuestRow>(Id, TEXT("QuestHUD"));
		FTGHuntQuestProgress Progress;
		if (Row && !(bMonsterField && Row->bPracticeAction) && History->GetQuestProgress(Id, Progress) && Progress.State == ETGHuntQuestState::Active
			&& (!Selected || (Row->bPracticeAction && !Selected->bPracticeAction)))
		{
			Selected = Row;
			Active = Progress;
		}
	}

	if (!Selected)
	{
		Widget->SetZone(FText::GetEmpty());
		Widget->SetQuest(FText::GetEmpty(), FText::GetEmpty());
		return;
	}

	Widget->SetZone(Selected->bPracticeAction
		? NSLOCTEXT("TGQuestHUD", "VillageField", "마을 필드")
		: NSLOCTEXT("TGQuestHUD", "MonsterField", "몬스터 필드"));
	const FText Format = Selected->bPracticeAction
		? NSLOCTEXT("TGQuestHUD", "Practice", "진행 {0} / {1}")
		: NSLOCTEXT("TGQuestHUD", "HuntKills", "처치 {0} / {1}");
	Widget->SetQuest(Active.Title, FText::Format(Format, FText::AsNumber(Active.CurrentKills), FText::AsNumber(Active.RequiredKills)));
}

void UTGQuestHUDSubsystem::Deinitialize()
{
	if (History.IsValid())
	{
		History->OnQuestChanged.RemoveDynamic(this, &UTGQuestHUDSubsystem::QuestChanged);
	}
	GetWorld()->GetTimerManager().ClearTimer(WidgetTimer);
	Super::Deinitialize();
}
