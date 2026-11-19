#include "MonsterSpawn/TGQuestHUDSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "UI/TGHUD.h"
#include "UI/TGHUDWidget.h"
#include "UI/TGTravelSubsystem.h"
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
	FName SelectedId;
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
			SelectedId = Id;
			Active = Progress;
		}
	}

	if (!Selected)
	{
		Widget->SetZone(FText::GetEmpty());
		Widget->SetQuest(FText::GetEmpty(), FText::GetEmpty());
		return;
	}

	// 지역 이름은 로딩 화면의 장소 이름, 진행 문구는 알림 띠 문구와 맞춤
	Widget->SetZone(UTGTravelSubsystem::GetPlaceName(UGameplayStatics::GetCurrentLevelName(this)));
	Widget->SetQuest(Active.Title, ATGHUD::FormatQuestProgress(SelectedId, Selected->bPracticeAction, Active.CurrentKills, Active.RequiredKills));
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
