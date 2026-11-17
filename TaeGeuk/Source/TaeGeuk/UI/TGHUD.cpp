#include "UI/TGHUD.h"
#include "UI/TGHUDWidget.h"
#include "UI/TGNoticeWidget.h"
#include "UI/TGMenuWidget.h"
#include "UI/TGDamageNumberWidget.h"
#include "UI/TGEquipWidget.h"
#include "UI/TGRewardWidget.h"
#include "UI/TGPromptWidget.h"
#include "UI/TGVictoryWidget.h"
#include "UI/TGScreenInkWidget.h"
#include "UI/TGHurtWidget.h"
#include "UI/TGWaypointWidget.h"
#include "UI/TGItemUI.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "UI/TGSessionSubsystem.h"
#include "TGPlayerCharacter.h"
#include "UI/TGSoundSubsystem.h"
#include "UI/TGCameraSmoothModifier.h"
#include "Camera/PlayerCameraManager.h"
#include "CheonmaHealthComponent.h"
#include "Component/TGEquipmentComponent.h"
#include "Enemy/EnemyCharacter.h"
#include "Enemy/MidBoss/MidBossCharacter.h"
#include "MonsterSpawn/TGMonsterSpawnPool.h"
#include "MonsterSpawn/TGPracticeYard.h"
#include "MonsterSpawn/TGVillageTutorialExit.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "Civilian/CivilianCharacter.h"
#include "UI/TGDialogueWidget.h"
#include "Engine/Texture2D.h"
#include "Engine/BlockingVolume.h"
#include "Engine/DataTable.h"
#include "Components/InputComponent.h"
#include "Components/PostProcessComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "TGHUD"

namespace TGHUDBind
{
	// 레이더 점 최대 개수
	constexpr int32 MaxRadarFoes = 16;
}

namespace TGHUDTalk
{
	// 마을에 세운 촌장과 대화 창 얼굴
	const TCHAR* const ChiefClassPath = TEXT("/Game/Taegeuk/Characters/NPC/Blueprint/Common/BP_VillageChief.BP_VillageChief_C");
	const TCHAR* const ChiefPortrait = TEXT("/Game/Taegeuk/UI/Textures/Extra/T_portrait_chief.T_portrait_chief");

	// HUD 밖(연습 마당 퀘스트 대화)에서 표시를 띄우면 이 시간 동안 평소 대화가 끼어들지 않음
	constexpr double ExternalPromptHold = 0.3;

	FTGDialoguePage Page(const FText& Text, const FText& SubText = FText::GetEmpty())
	{
		FTGDialoguePage Result;
		Result.Text = Text;
		Result.SubText = SubText;
		return Result;
	}
}

ATGHUD::ATGHUD()
{
	// 매 프레임 캐릭터 값을 읽어 위젯에 넘김
	PrimaryActorTick.bCanEverTick = true;

	CheonmaName = LOCTEXT("CheonmaName", "천마");
	MidBossName = LOCTEXT("MidBossName", "호법");
	MidBossSubtitle = LOCTEXT("MidBossSubtitle", "마교 호법");
	BossPhaseFormat = LOCTEXT("BossPhase", "{0}단계");
	// 알림 띠 문구
	NoticeWidgetClass = UTGNoticeWidget::StaticClass();
	// 11/17: 배치는 위젯 블루프린트(WBP_TGNotice), 없으면 C++이 직접 만든 화면
	static ConstructorHelpers::FClassFinder<UTGNoticeWidget> NoticeFinder(TEXT("/Game/Taegeuk/UI/Widgets/WBP_TGNotice.WBP_TGNotice_C"));
	if (NoticeFinder.Succeeded())
	{
		NoticeWidgetClass = NoticeFinder.Class;
	}
	LevelUpNoticeFormat = LOCTEXT("LevelUpNotice", "레벨 업 · {0}");
	LevelUpNoticeDetail = LOCTEXT("LevelUpDetail", "체력 +10 · 공격력 +2 · 스태미나 +5");
	SkillUnlockTitles = {
		LOCTEXT("UnlockQ", "새 기술 · 발도"),
		LOCTEXT("UnlockE", "새 기술 · 먹 쿠나이"),
		LOCTEXT("UnlockR", "각성 해금")
	};
	SkillUnlockDetails = {
		LOCTEXT("UnlockQDetail", "Q · 바라보는 쪽으로 돌진하며 벤다"),
		LOCTEXT("UnlockEDetail", "E · 줄 달린 쿠나이를 세 번 연달아 던진다"),
		LOCTEXT("UnlockRDetail", "R · 기가 가득 차면 화면의 색이 빠진다")
	};
	// 일시정지 · 사망 · 클리어
	MenuWidgetClass = UTGMenuWidget::StaticClass();
	DamageNumberClass = UTGDamageNumberWidget::StaticClass();
	EquipWidgetClass = UTGEquipWidget::StaticClass();
	RewardWidgetClass = UTGRewardWidget::StaticClass();
	DialogueWidgetClass = UTGDialogueWidget::StaticClass();
	// 11/17: 배치는 위젯 블루프린트(WBP_TGDialogue), 없으면 C++이 직접 만든 화면
	static ConstructorHelpers::FClassFinder<UTGDialogueWidget> DialogueFinder(TEXT("/Game/Taegeuk/UI/Widgets/WBP_TGDialogue.WBP_TGDialogue_C"));
	if (DialogueFinder.Succeeded())
	{
		DialogueWidgetClass = DialogueFinder.Class;
	}
	PromptWidgetClass = UTGPromptWidget::StaticClass();
	VictoryWidgetClass = UTGVictoryWidget::StaticClass();
	ScreenInkWidgetClass = UTGScreenInkWidget::StaticClass();
	HurtWidgetClass = UTGHurtWidget::StaticClass();
	ClearBannerText = LOCTEXT("ClearBanner", "교주 토벌");

	// 퀘스트 보상 (필드 1 · 2는 보상 창, 호법은 보스 처치 창)
	QuestRewardSets = {
		{ FName(TEXT("VillageStart")), ETGEquipSet::DawnMist },
		{ FName(TEXT("VillageQuest02")), ETGEquipSet::MoonHalo },
		{ FName(TEXT("NewRow")), ETGEquipSet::DarkCloud },
		{ FName(TEXT("VillageQuest03")), ETGEquipSet::DarkCloud }
	};
	BossQuests = { FName(TEXT("NewRow")), FName(TEXT("VillageQuest03")) };
	GuardianDefeatedText = LOCTEXT("GuardianDefeated", "호법 처치");
	QuestTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Taegeuk/Quest/DT_HuntQuests.DT_HuntQuests")));

	// 기본 HUD 위젯 지정
	static ConstructorHelpers::FClassFinder<UTGHUDWidget>
		WidgetFinder(TEXT("/Game/Taegeuk/UI/Widgets/WBP_TGHUD.WBP_TGHUD_C"));
	HUDWidgetClass = WidgetFinder.Class;

	// 화면 톤 후처리: 화면 전체, 레벨 후처리 볼륨보다 나중에 섞이게
	InkTonePostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("InkTonePostProcess"));
	InkTonePostProcess->bUnbound = true;
	InkTonePostProcess->Priority = 10.f;
	RootComponent = InkTonePostProcess;

	// AHUD는 기본이 숨김이라 숨김을 풀어야 후처리가 켜짐
	SetHidden(false);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface>
		ToneFinder(TEXT("/Game/Taegeuk/UI/Materials/Instances/MI_PP_InkTone.MI_PP_InkTone"));
	InkToneMaterial = ToneFinder.Object;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface>
		SkyFinder(TEXT("/Game/Taegeuk/UI/Materials/Instances/MI_PP_InkSky.MI_PP_InkSky"));
	InkSkyMaterial = SkyFinder.Object;
}

UTGHUDWidget* ATGHUD::GetHUDWidget() const
{
	return HUDWidget;
}

void ATGHUD::PushNotice(const FText& Title, const FText& Detail, float Duration, bool bStamp)
{
	if (NoticeWidget)
	{
		NoticeWidget->PushNotice(Title, Detail, Duration, bStamp);
	}
}

UTGNoticeWidget* ATGHUD::GetNoticeWidget() const
{
	return NoticeWidget;
}

UTGMenuWidget* ATGHUD::GetMenuWidget() const
{
	return MenuWidget;
}

UTGEquipWidget* ATGHUD::GetEquipWidget() const
{
	return EquipWidget;
}

UTGRewardWidget* ATGHUD::GetRewardWidget() const
{
	return RewardWidget;
}

UTGDialogueWidget* ATGHUD::GetDialogueWidget() const
{
	return DialogueWidget;
}

bool ATGHUD::IsInDialogue() const
{
	return DialogueWidget && DialogueWidget->IsOpen();
}

void ATGHUD::StartDialogue(const FText& Speaker, UTexture2D* Portrait, const TArray<FTGDialoguePage>& Pages)
{
	if (!DialogueWidget || Pages.Num() == 0 || IsWindowOpen() || (MenuWidget && MenuWidget->GetScreen() != ETGMenuScreen::None))
	{
		return;
	}
	const bool bWasOpen = DialogueWidget->IsOpen();
	DialogueWidget->StartDialogue(Speaker, Portrait, Pages);
	if (bWasOpen)
	{
		return;
	}
	HideInteractPrompt();
	SetHUDHidden(true);
	// 대화 동안 캐릭터 입력만 막음
	APawn* Pawn = BoundPawn.Get();
	if (APlayerController* PlayerController = GetOwningPlayerController(); Pawn && PlayerController)
	{
		Pawn->DisableInput(PlayerController);
		DialogueBlockedPawn = Pawn;
	}
	if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
	{
		Sound->SetDuckState(ETGDuckEvent::Dialogue, true);
	}
}

void ATGHUD::EndDialogue()
{
	if (!IsInDialogue())
	{
		return;
	}
	DialogueWidget->Finish();
	SetHUDHidden(false);
	if (APawn* Pawn = DialogueBlockedPawn.Get())
	{
		Pawn->EnableInput(GetOwningPlayerController());
	}
	DialogueBlockedPawn.Reset();
	if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
	{
		Sound->SetDuckState(ETGDuckEvent::Dialogue, false);
	}
	OnDialogueFinished.Broadcast();
}

void ATGHUD::ShowInteractPrompt(AActor* Target, const FText& Name, const FText& Action, float HeightOffset)
{
	if (PromptWidget && !IsInDialogue())
	{
		ExternalPromptTime = GetWorld()->GetRealTimeSeconds();
		TalkTarget.Reset();
		PromptWidget->ShowPrompt(Target, Name, Action, HeightOffset);
	}
}

void ATGHUD::ShowInteractPromptAt(USceneComponent* Target, const FText& Name, const FText& Action, float HeightOffset)
{
	if (PromptWidget && !IsInDialogue())
	{
		ExternalPromptTime = GetWorld()->GetRealTimeSeconds();
		TalkTarget.Reset();
		PromptWidget->ShowPromptAt(Target, Name, Action, HeightOffset);
	}
}

void ATGHUD::HideInteractPrompt()
{
	if (PromptWidget)
	{
		PromptWidget->HidePrompt();
	}
}

void ATGHUD::HideInteractPromptFor(const UObject* Target)
{
	if (PromptWidget && PromptWidget->IsShowingFor(Target))
	{
		PromptWidget->HidePrompt();
	}
}

bool ATGHUD::ConsumeInteractPress(const UObject* Target)
{
	// F 처리 순서와 액터 틱 순서가 어긋나도 받게 누른 프레임과 다음 프레임까지 인정
	if (InteractPressFrame == 0 || GFrameCounter - InteractPressFrame > 1 || !PromptWidget || !PromptWidget->IsShowingFor(Target))
	{
		return false;
	}
	InteractPressFrame = 0;
	return true;
}

void ATGHUD::UpdateTalkTarget()
{
	using namespace TGHUDTalk;
	UWorld* World = GetWorld();
	const APawn* Pawn = BoundPawn.Get();
	if (!World || !PromptWidget)
	{
		return;
	}
	// 퀘스트 대화가 표시를 쓰는 중이면 손대지 않음
	if (ExternalPromptTime >= 0.0 && World->GetRealTimeSeconds() - ExternalPromptTime < ExternalPromptHold)
	{
		TalkTarget.Reset();
		return;
	}
	AActor* Best = nullptr;
	const ATGPlayerCharacter* Player = BoundPlayer.Get();
	const bool bBlocked = !Pawn || (Player && Player->bIsDead) || IsInDialogue() || IsWindowOpen()
		|| (MenuWidget && MenuWidget->GetScreen() != ETGMenuScreen::None);
	if (!bBlocked)
	{
		const FVector From = Pawn->GetActorLocation();
		float BestDistance = FMath::Square(TalkRange);
		auto Consider = [&](AActor* Actor)
		{
			if (!Actor || Actor->IsHidden())
			{
				return;
			}
			const float Distance = FVector::DistSquared(From, Actor->GetActorLocation());
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				Best = Actor;
			}
		};
		for (TActorIterator<ACivilianCharacter> It(World); It; ++It)
		{
			Consider(*It);
		}
		// 촌장 블루프린트는 그 맵에 놓여 있을 때만 이미 불려 있음 (다른 맵에서 일부러 불러오지 않음)
		if (UClass* ChiefClass = TSoftClassPtr<AActor>(FSoftObjectPath(ChiefClassPath)).Get())
		{
			for (TActorIterator<AActor> It(World, ChiefClass); It; ++It)
			{
				Consider(*It);
			}
		}
	}
	AActor* Old = TalkTarget.Get();
	if (Best == Old)
	{
		return;
	}
	if (Old && PromptWidget->IsShowingFor(Old))
	{
		PromptWidget->HidePrompt();
	}
	TalkTarget = Best;
	if (Best)
	{
		const bool bChief = !Best->IsA<ACivilianCharacter>();
		PromptWidget->ShowPrompt(Best, bChief ? LOCTEXT("TalkChief", "촌장") : LOCTEXT("TalkCivilian", "마을 사람"), LOCTEXT("TalkAction", "대화"));
	}
}

bool ATGHUD::TryTalk()
{
	using namespace TGHUDTalk;
	AActor* Target = TalkTarget.Get();
	if (!Target || !PromptWidget || !PromptWidget->IsShowingFor(Target))
	{
		return false;
	}
	TArray<FTGDialoguePage> Pages;
	if (Target->IsA<ACivilianCharacter>())
	{
		// 마을 사람마다 다른 말로 시작하고, 다시 걸면 다음 말
		const TArray<FText> Lines = {
			LOCTEXT("CivilianLine1", "마교 놈들이 또 계곡에 나타났대요!\n문단속부터 해야겠어요…"),
			LOCTEXT("CivilianLine2", "밤마다 계곡 쪽에서 쇠 부딪는 소리가 들려요.\n무사님도 조심하세요."),
			LOCTEXT("CivilianLine3", "무림맹은 대체 뭘 하는 건지…\n이러다 마을이 다 비겠어요."),
			LOCTEXT("CivilianLine4", "아이고, 깜짝이야!\n무사님이셨군요. 촌장님이 기다리세요."),
			LOCTEXT("CivilianLine5", "호리병은 꼭 챙기세요.\n계곡에선 한 모금이 목숨을 살린대요.")
		};
		const int32 Index = static_cast<int32>((GetTypeHash(Target->GetFName()) + static_cast<uint32>(TalkCount)) % static_cast<uint32>(Lines.Num()));
		Pages.Add(Page(Lines[Index]));
		StartDialogue(LOCTEXT("TalkCivilian", "마을 사람"), nullptr, Pages);
	}
	else
	{
		// 촌장: 연습 마당 단계면 연습 이야기, 아니면 계곡 이야기
		bool bPracticing = false;
		if (const UTGSpawnHistory* History = BoundHistory.Get(); History && !History->WasPracticeSkipped())
		{
			for (const TCHAR* Id : { TEXT("PracticeCombo"), TEXT("PracticeParry"), TEXT("PracticeDodge"), TEXT("PracticeGourd") })
			{
				FTGHuntQuestProgress Progress;
				if (History->GetQuestProgress(FName(Id), Progress) && Progress.State == ETGHuntQuestState::Active)
				{
					bPracticing = true;
					break;
				}
			}
		}
		if (bPracticing)
		{
			Pages.Add(Page(LOCTEXT("ChiefIdlePractice", "연습목은 마당 한가운데 있네.\n몸이 풀리면 계곡으로 나가게."),
				LOCTEXT("ChiefIdlePracticeSub", "마당을 벗어나면 연습은 언제든 건너뛰어도 좋네.")));
		}
		else
		{
			Pages.Add(Page(LOCTEXT("ChiefIdleField", "계곡 앞쪽부터 잔당을 쓸어 주게.\n마을 어귀를 나서면 길이 이어지네."),
				LOCTEXT("ChiefIdleFieldSub", "다치거든 무리하지 말고 호리병을 마시게.")));
		}
		StartDialogue(LOCTEXT("TalkChief", "촌장"), LoadObject<UTexture2D>(nullptr, ChiefPortrait), Pages);
	}
	++TalkCount;
	return IsInDialogue();
}

void ATGHUD::ShowReward(ETGEquipSet Set, const FText& QuestName)
{
	ShowQuestReward(Set, QuestName, FText::GetEmpty(), FText::GetEmpty());
}

void ATGHUD::ShowQuestReward(ETGEquipSet Set, const FText& QuestName, const FText& NextQuestTitle, const FText& NextQuestProgress)
{
	if (!RewardWidget || Set == ETGEquipSet::None)
	{
		return;
	}
	// 일시정지 · 사망 · 클리어 화면 위에는 띄우지 않음
	if (MenuWidget && MenuWidget->GetScreen() != ETGMenuScreen::None)
	{
		return;
	}
	if (EquipWidget && EquipWidget->IsOpen())
	{
		EquipWidget->CloseWindow();
	}
	RewardWidget->ShowReward(Set, QuestName);
	PendingRewardSet = Set;
	PendingNextQuestTitle = NextQuestTitle;
	PendingNextQuestProgress = NextQuestProgress;
	// 띄우는 순간 가진 장비로 기록
	if (UTGSessionSubsystem* Session = GetSession())
	{
		Session->AddOwnedItems(RewardWidget->GetRewardItems());
	}
	SetWindowMode(true);
}

void ATGHUD::AcceptReward()
{
	if (!RewardWidget || !RewardWidget->IsOpen())
	{
		return;
	}
	if (ATGPlayerCharacter* Player = BoundPlayer.Get())
	{
		if (UTGEquipmentComponent* Equipment = Player->FindComponentByClass<UTGEquipmentComponent>())
		{
			for (const FName& ItemID : RewardWidget->GetRewardItems())
			{
				Equipment->Equip(ItemID);
			}
		}
	}
	FinishReward(true);
}

void ATGHUD::KeepReward()
{
	if (RewardWidget && RewardWidget->IsOpen())
	{
		FinishReward(false);
	}
}

void ATGHUD::FinishReward(bool bEquipped)
{
	// 창을 먼저 닫아야 숨겨 둔 알림 띠가 다시 보임
	CloseWindows();
	if (!PendingNextQuestTitle.IsEmpty())
	{
		if (HUDWidget)
		{
			HUDWidget->SetQuest(PendingNextQuestTitle, PendingNextQuestProgress);
		}
		PushNotice(LOCTEXT("NewQuest", "새 퀘스트"),
			PendingNextQuestProgress.IsEmpty() ? PendingNextQuestTitle : FText::Format(LOCTEXT("NewQuestDetail", "{0} · {1}"), PendingNextQuestTitle, PendingNextQuestProgress),
			3.f);
	}
	const ETGEquipSet Set = PendingRewardSet;
	PendingRewardSet = ETGEquipSet::None;
	PendingNextQuestTitle = FText::GetEmpty();
	PendingNextQuestProgress = FText::GetEmpty();
	OnRewardFinished.Broadcast(Set, bEquipped);
	// 한꺼번에 마친 퀘스트의 다음 보상
	if (RewardQueue.Num() > 0)
	{
		ShowNextQueuedReward();
	}
}

void ATGHUD::ToggleEquipment()
{
	if (!EquipWidget)
	{
		return;
	}
	if (EquipWidget->IsOpen())
	{
		CloseWindows();
		return;
	}
	if ((MenuWidget && MenuWidget->GetScreen() != ETGMenuScreen::None) || (RewardWidget && RewardWidget->IsOpen()))
	{
		return;
	}
	EquipWidget->OpenWindow();
	SetWindowMode(true);
}

void ATGHUD::CloseWindows()
{
	if (EquipWidget)
	{
		EquipWidget->CloseWindow();
	}
	if (RewardWidget)
	{
		RewardWidget->CloseWindow();
	}
	SetWindowMode(false);
}

bool ATGHUD::IsWindowOpen() const
{
	return (EquipWidget && EquipWidget->IsOpen()) || (RewardWidget && RewardWidget->IsOpen());
}

void ATGHUD::SetWindowMode(bool bOpen)
{
	if (bWindowMode == bOpen)
	{
		return;
	}
	bWindowMode = bOpen;
	UGameplayStatics::SetGamePaused(this, bOpen);
	if (APlayerController* PlayerController = GetOwningPlayerController())
	{
		if (bOpen)
		{
			UWidgetBlueprintLibrary::SetInputMode_GameAndUIEx(PlayerController, nullptr, EMouseLockMode::DoNotLock, false);
		}
		else
		{
			UWidgetBlueprintLibrary::SetInputMode_GameOnly(PlayerController);
		}
		PlayerController->SetShowMouseCursor(bOpen);
	}
	SetHUDHidden(bOpen);
	if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
	{
		Sound->PlayCue(bOpen ? ETGSoundCue::WindowOpen : ETGSoundCue::WindowClose);
	}
}

void ATGHUD::HandleEscapeKey()
{
	if (IsClearShown())
	{
		return;
	}
	// 보스 처치 획득 창은 ESC로 닫음
	if (VictoryWidget && VictoryWidget->IsOpen() && !bVictoryIsClear)
	{
		VictoryWidget->HideVictory();
		return;
	}
	if (IsInDialogue())
	{
		EndDialogue();
		return;
	}
	// 보상 창에서 ESC는 보관
	if (RewardWidget && RewardWidget->IsOpen())
	{
		KeepReward();
		return;
	}
	if (IsWindowOpen())
	{
		CloseWindows();
		return;
	}
	TogglePause();
}

void ATGHUD::HandleEquipKey()
{
	if (IsInDialogue() || IsClearShown())
	{
		return;
	}
	// 보상 창이 떠 있으면 장착 · 보관을 먼저 고름
	if (RewardWidget && RewardWidget->IsOpen())
	{
		return;
	}
	ToggleEquipment();
}

void ATGHUD::HandleFKey()
{
	// 보스 처치 획득 창: 클리어면 마을로, 장비면 바로 장착
	if (VictoryWidget && VictoryWidget->IsPopupShown())
	{
		if (bVictoryIsClear)
		{
			ReturnToVillage();
			return;
		}
		if (ATGPlayerCharacter* Player = BoundPlayer.Get())
		{
			if (UTGEquipmentComponent* Equipment = Player->FindComponentByClass<UTGEquipmentComponent>())
			{
				for (const FName& ItemID : VictoryRewardItems)
				{
					Equipment->Equip(ItemID);
				}
			}
		}
		VictoryWidget->HideVictory();
		return;
	}
	// 대화: 한 걸음 넘기고 장이 바뀌면 종이 넘기는 소리, 마지막 장이면 끝
	if (IsInDialogue())
	{
		const int32 Page = DialogueWidget->GetPageIndex();
		if (DialogueWidget->Advance())
		{
			EndDialogue();
		}
		else if (DialogueWidget->GetPageIndex() != Page)
		{
			if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
			{
				Sound->PlayCue(ETGSoundCue::DialogNext);
			}
		}
		return;
	}
	if (RewardWidget && RewardWidget->IsOpen())
	{
		AcceptReward();
		return;
	}
	// 메뉴 화면이 없으면 상호작용: 마을 사람 · 촌장 한마디, 아니면 퀘스트 대화 쪽이 받아 감
	if (!MenuWidget || MenuWidget->GetScreen() == ETGMenuScreen::None)
	{
		if (!TryTalk())
		{
			InteractPressFrame = GFrameCounter;
		}
		return;
	}
	HandleClearKey();
}

void ATGHUD::HandleRewardEquipRequested()
{
	AcceptReward();
}

void ATGHUD::HandleEquipCloseRequested()
{
	CloseWindows();
}

void ATGHUD::HandleRewardKeepRequested()
{
	KeepReward();
}

void ATGHUD::TogglePause()
{
	if (!MenuWidget || IsInDialogue() || IsClearShown())
	{
		return;
	}
	const ETGMenuScreen Screen = MenuWidget->GetScreen();
	if (Screen == ETGMenuScreen::Pause)
	{
		MenuWidget->CloseScreen();
		SetHUDHidden(false);
	}
	else if (Screen == ETGMenuScreen::None)
	{
		MenuWidget->ShowPause(BuildPauseStatus());
		SetHUDHidden(true);
	}
}

void ATGHUD::ShowClearScreen()
{
	GetWorldTimerManager().ClearTimer(ClearTimer);
	if (!MenuWidget)
	{
		return;
	}

	// 한 판의 기록 3칸 x 2줄
	const UTGSessionSubsystem* Session = GetSession();
	const int32 TotalSeconds = Session ? FMath::FloorToInt(Session->GetPlayTimeSeconds()) : 0;
	const int32 Hours = TotalSeconds / 3600;
	const int32 Minutes = TotalSeconds / 60 % 60;
	const int32 Seconds = TotalSeconds % 60;
	const FString Time = Hours > 0
		? FString::Printf(TEXT("%d:%02d:%02d"), Hours, Minutes, Seconds)
		: FString::Printf(TEXT("%d:%02d"), Minutes, Seconds);
	const UTGGameInstance* GameInstance = BoundGameInstance.Get();

	const TArray<FText> Labels = {
		LOCTEXT("ClearTime", "플레이 시간"),
		LOCTEXT("ClearKills", "처치한 적"),
		LOCTEXT("ClearAwake", "각성"),
		LOCTEXT("ClearDeaths", "사망"),
		LOCTEXT("ClearLevel", "레벨"),
		LOCTEXT("ClearSet", "장착 세트")
	};
	const FText TimesFormat = LOCTEXT("ClearTimes", "{0}번");
	const TArray<FText> Values = {
		FText::FromString(Time),
		FText::AsNumber(Session ? Session->GetKills() : 0),
		FText::Format(TimesFormat, FText::AsNumber(Session ? Session->GetAwakenings() : 0)),
		FText::Format(TimesFormat, FText::AsNumber(Session ? Session->GetDeaths() : 0)),
		FText::Format(LOCTEXT("ClearLv", "Lv.{0}"), FText::AsNumber(GameInstance ? GameInstance->GetLevel() : 1)),
		GetSetName()
	};
	if (!VictoryWidget)
	{
		MenuWidget->ShowClear(Labels, Values);
		SetHUDHidden(true);
		return;
	}

	// 클리어: '교주 토벌' 띠 + 아래 작은 기록 창
	TArray<FTGVictoryLine> Lines;
	for (int32 Index = 0; Index < Labels.Num(); ++Index)
	{
		FTGVictoryLine& Line = Lines.AddDefaulted_GetRef();
		Line.Label = Labels[Index];
		Line.Value = Values.IsValidIndex(Index) ? Values[Index] : FText::GetEmpty();
	}
	CloseWindows();
	EndDialogue();
	VictoryRewardItems.Reset();
	bVictoryIsClear = true;
	VictoryWidget->ShowVictory(ClearBannerText, Lines, LOCTEXT("ClearPrompt", "마을로 돌아가기"));
	SetHUDHidden(true);
	// 끝난 판이라 캐릭터 조작을 막음
	if (APawn* Pawn = BoundPawn.Get())
	{
		Pawn->DisableInput(GetOwningPlayerController());
	}
	if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
	{
		Sound->PlayCue(ETGSoundCue::Clear);
	}
}

void ATGHUD::ShowBossDefeated(const FText& Title, ETGEquipSet RewardSet)
{
	if (!VictoryWidget || IsClearShown())
	{
		return;
	}
	// 받은 세 부위를 획득 창 줄로
	TArray<FTGVictoryLine> Lines;
	VictoryRewardItems.Reset();
	if (RewardSet != ETGEquipSet::None)
	{
		for (const ETGEquipSlot EquipSlot : TGItemUI::Slots)
		{
			FTGPartInfo Part;
			if (TGItemUI::FindPart(RewardSet, EquipSlot, Part))
			{
				FTGVictoryLine& Line = Lines.AddDefaulted_GetRef();
				Line.Label = Part.Name;
				Line.Value = TGItemUI::StatText(EquipSlot, Part.Stat);
				Line.Icon = Part.Icon;
				VictoryRewardItems.Add(Part.ItemID);
			}
		}
		if (UTGSessionSubsystem* Session = GetSession())
		{
			Session->AddOwnedItems(VictoryRewardItems);
		}
	}
	bVictoryIsClear = false;
	VictoryWidget->ShowVictory(Title, Lines, Lines.Num() > 0 ? LOCTEXT("EquipNowPrompt", "바로 장착") : FText::GetEmpty());
	if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
	{
		Sound->PlayCue(ETGSoundCue::QuestDone);
	}
}

UTGVictoryWidget* ATGHUD::GetVictoryWidget() const
{
	return VictoryWidget;
}

bool ATGHUD::IsClearShown() const
{
	return bVictoryIsClear && VictoryWidget && VictoryWidget->IsOpen();
}

void ATGHUD::SetGameStateBinding(bool bEnabled)
{
	if (bBindingEnabled == bEnabled)
	{
		return;
	}
	bBindingEnabled = bEnabled;
	// 다시 켜면 구독을 새로 걸어 지금 값으로 채움
	if (bEnabled)
	{
		BoundPawn.Reset();
		if (HUDWidget && BoundGameInstance.IsValid())
		{
			HUDWidget->SetLevel(BoundGameInstance->GetLevel());
		}
	}
}

void ATGHUD::BeginPlay()
{
	Super::BeginPlay();

	// 화면 톤 머티리얼을 후처리에 올림
	if (InkToneMaterial && InkTonePostProcess)
	{
		InkTonePostProcess->Settings.AddBlendable(InkToneMaterial, 1.f);
	}
	// 수묵 하늘은 톤 매핑 전(반투명 이펙트가 합쳐지기 전)에 하늘만 바꿈
	if (InkSkyMaterial && InkTonePostProcess)
	{
		InkTonePostProcess->Settings.AddBlendable(InkSkyMaterial, 1.f);
	}

	APlayerController* PlayerController = GetOwningPlayerController();

	// 카메라 충돌 보정 (뒤쪽 지형에 걸렸다 풀릴 때 화면이 튀지 않게)
	if (bSmoothCameraCollision && PlayerController && PlayerController->PlayerCameraManager)
	{
		if (UTGCameraSmoothModifier* Smooth = Cast<UTGCameraSmoothModifier>(PlayerController->PlayerCameraManager->AddNewCameraModifier(UTGCameraSmoothModifier::StaticClass())))
		{
			Smooth->PullInSpeed = CameraPullInSpeed;
			Smooth->PullOutSpeed = CameraPullOutSpeed;
		}
	}

	if (!PlayerController || !HUDWidgetClass)
	{
		return;
	}

	HUDWidget = CreateWidget<UTGHUDWidget>(PlayerController, HUDWidgetClass);
	if (!HUDWidget)
	{
		return;
	}
	HUDWidget->AddToViewport();
	// 레이더는 카메라 기준이라 방향 0
	HUDWidget->SetMinimapHeading(0.f, 0.f);

	// 퀘스트 웨이포인트는 HUD 위, 상호작용 표시 아래
	if (bShowQuestWaypoint)
	{
		WaypointWidget = CreateWidget<UTGWaypointWidget>(PlayerController, UTGWaypointWidget::StaticClass());
		if (WaypointWidget)
		{
			WaypointWidget->AddToViewport(3);
		}
	}

	// 천마강기 화면 먹은 HUD 아래
	if (ScreenInkWidgetClass)
	{
		ScreenInkWidget = CreateWidget<UTGScreenInkWidget>(PlayerController, ScreenInkWidgetClass);
		if (ScreenInkWidget)
		{
			ScreenInkWidget->AddToViewport(-1);
		}
	}

	// 피격 화면 먹도 HUD 아래
	if (HurtWidgetClass)
	{
		HurtWidget = CreateWidget<UTGHurtWidget>(PlayerController, HurtWidgetClass);
		if (HurtWidget)
		{
			HurtWidget->AddToViewport(-1);
		}
	}

	// 피해 숫자는 HUD 위, 알림 띠 아래
	if (DamageNumberClass)
	{
		DamageNumberWidget = CreateWidget<UTGDamageNumberWidget>(PlayerController, DamageNumberClass);
		if (DamageNumberWidget)
		{
			DamageNumberWidget->AddToViewport(5);
		}
	}

	// 알림 띠는 HUD 위에 따로 띄움
	if (NoticeWidgetClass)
	{
		NoticeWidget = CreateWidget<UTGNoticeWidget>(PlayerController, NoticeWidgetClass);
		if (NoticeWidget)
		{
			NoticeWidget->AddToViewport(10);
		}
	}

	// 상호작용 표시는 피해 숫자 아래, 대화 창은 알림 띠 위
	if (PromptWidgetClass)
	{
		PromptWidget = CreateWidget<UTGPromptWidget>(PlayerController, PromptWidgetClass);
		if (PromptWidget)
		{
			PromptWidget->AddToViewport(4);
		}
	}
	if (DialogueWidgetClass)
	{
		DialogueWidget = CreateWidget<UTGDialogueWidget>(PlayerController, DialogueWidgetClass);
		if (DialogueWidget)
		{
			DialogueWidget->AddToViewport(12);
		}
	}

	// 보스 처치 연출은 창 위, 메뉴 아래
	if (VictoryWidgetClass)
	{
		VictoryWidget = CreateWidget<UTGVictoryWidget>(PlayerController, VictoryWidgetClass);
		if (VictoryWidget)
		{
			VictoryWidget->AddToViewport(18);
		}
	}

	// 장비 창 · 보상 창은 알림 띠 위, 메뉴 아래
	if (EquipWidgetClass)
	{
		EquipWidget = CreateWidget<UTGEquipWidget>(PlayerController, EquipWidgetClass);
		if (EquipWidget)
		{
			EquipWidget->AddToViewport(15);
			EquipWidget->OnCloseRequested.AddDynamic(this, &ATGHUD::HandleEquipCloseRequested);
		}
	}
	if (RewardWidgetClass)
	{
		RewardWidget = CreateWidget<UTGRewardWidget>(PlayerController, RewardWidgetClass);
		if (RewardWidget)
		{
			RewardWidget->AddToViewport(16);
			RewardWidget->OnEquipRequested.AddDynamic(this, &ATGHUD::HandleRewardEquipRequested);
			RewardWidget->OnKeepRequested.AddDynamic(this, &ATGHUD::HandleRewardKeepRequested);
		}
	}

	// 일시정지 · 사망 · 클리어는 알림 띠보다 위
	if (MenuWidgetClass)
	{
		MenuWidget = CreateWidget<UTGMenuWidget>(PlayerController, MenuWidgetClass);
		if (MenuWidget)
		{
			MenuWidget->AddToViewport(20);
		}
	}

	// ESC 창 닫기 · 일시정지, I 장비 창, F 보상 장착 · 클리어 뒤 마을로 (멈춘 동안에도 받고 키를 먹지 않음)
	EnableInput(PlayerController);
	if (InputComponent)
	{
		auto BindUIKey = [this](const FKey& Key, void (ATGHUD::*Handler)())
		{
			FInputKeyBinding& Binding = InputComponent->BindKey(Key, IE_Pressed, this, Handler);
			Binding.bExecuteWhenPaused = true;
			Binding.bConsumeInput = false;
		};
		BindUIKey(EKeys::Escape, &ATGHUD::HandleEscapeKey);
#if WITH_EDITOR
		// 에디터 플레이에서는 ESC가 플레이를 끝내서 P로도 받음
		BindUIKey(EKeys::P, &ATGHUD::HandleEscapeKey);
#endif
		BindUIKey(EKeys::I, &ATGHUD::HandleEquipKey);
		BindUIKey(EKeys::F, &ATGHUD::HandleFKey);
		BindUIKey(EKeys::SpaceBar, &ATGHUD::HandleReviveKey);
	}

	// 팀 캐릭터의 각성 값은 보호 속성이라 이름으로 읽음
	const UClass* PlayerClass = ATGPlayerCharacter::StaticClass();
	QiProperty = FindFProperty<FFloatProperty>(PlayerClass, TEXT("CurrentQi"));
	MaxQiProperty = FindFProperty<FFloatProperty>(PlayerClass, TEXT("MaxQi"));
	SwordEnergyProperty = FindFProperty<FFloatProperty>(PlayerClass, TEXT("CurrentSwordEnergy"));
	AwakenedProperty = FindFProperty<FBoolProperty>(PlayerClass, TEXT("bIsAwakened"));
	HealCooldownProperty = FindFProperty<FFloatProperty>(PlayerClass, TEXT("HealCooldown"));
	Phase2HPProperty = FindFProperty<FFloatProperty>(UCheonmaHealthComponent::StaticClass(), TEXT("Phase2HP"));

	// 레벨 업·기술 해금은 게임 인스턴스가 알림
	if (UTGGameInstance* GameInstance = GetGameInstance<UTGGameInstance>())
	{
		BoundGameInstance = GameInstance;
		GameInstance->OnLevelUp.AddUniqueDynamic(this, &ATGHUD::HandleLevelUp);
		GameInstance->OnSkillUnlocked.AddUniqueDynamic(this, &ATGHUD::HandleSkillUnlocked);
		HUDWidget->SetLevel(GameInstance->GetLevel());
	}

	// 퀘스트를 마치면 보상 창, 이어 열린 퀘스트는 알림 띠
	if (UTGSpawnHistory* History = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSpawnHistory>() : nullptr)
	{
		BoundHistory = History;
		History->OnQuestChanged.AddUniqueDynamic(this, &ATGHUD::HandleQuestChanged);
	}

	// 앞 맵에서 맡긴 장비 · 기가 있는지
	if (const UTGSessionSubsystem* Session = GetSession())
	{
		bCarriedGearPending = Session->HasCarriedGear();
		bCarriedQiPending = Session->HasCarriedQi();
	}
	BindPlayer(PlayerController->GetPawn());
}

void ATGHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 다른 맵으로 넘어가면 새 캐릭터가 생기니 입던 장비와 기를 맡김
	// (맵을 내릴 때 컨트롤러가 먼저 지워져 HUD는 Destroyed로 끝나므로 월드가 내려가는 중인지로 봄)
	if (EndPlayReason == EEndPlayReason::LevelTransition || (GetWorld() && GetWorld()->bIsTearingDown))
	{
		StashForTravel();
	}
	UnbindPlayer();
	GetWorldTimerManager().ClearTimer(ClearTimer);
	if (UTGGameInstance* GameInstance = BoundGameInstance.Get())
	{
		GameInstance->OnLevelUp.RemoveDynamic(this, &ATGHUD::HandleLevelUp);
		GameInstance->OnSkillUnlocked.RemoveDynamic(this, &ATGHUD::HandleSkillUnlocked);
	}
	BoundGameInstance.Reset();
	if (UTGSpawnHistory* History = BoundHistory.Get())
	{
		History->OnQuestChanged.RemoveDynamic(this, &ATGHUD::HandleQuestChanged);
	}
	BoundHistory.Reset();
	if (UCheonmaHealthComponent* Cheonma = BoundCheonma.Get())
	{
		Cheonma->OnCheonmaDied.RemoveDynamic(this, &ATGHUD::HandleCheonmaDied);
	}
	BoundCheonma.Reset();

	Super::EndPlay(EndPlayReason);
}

void ATGHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!HUDWidget || !bBindingEnabled)
	{
		return;
	}

	// 처음 빙의하거나 조종 대상이 바뀌면 구독을 옮김
	const APlayerController* PlayerController = GetOwningPlayerController();
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (Pawn != BoundPawn.Get())
	{
		BindPlayer(Pawn);
	}
	RestoreCarriedGear();

	PollPlayer();

	ScanTimer += DeltaSeconds;
	if (ScanTimer >= ScanInterval)
	{
		ScanTimer = 0.f;
		ScanFoes();
		UpdateTalkTarget();
	}

	// 웨이포인트: 목표는 가끔 다시 고르고 화면 자리는 매 프레임 (HUD가 숨으면 같이 숨음)
	if (WaypointWidget)
	{
		WaypointTimer += DeltaSeconds;
		if (WaypointTimer >= WaypointInterval)
		{
			WaypointTimer = 0.f;
			RefreshWaypoint();
		}
		const ESlateVisibility HUDVisibility = HUDWidget->GetVisibility();
		WaypointWidget->SetSuppressed(HUDVisibility == ESlateVisibility::Collapsed || HUDVisibility == ESlateVisibility::Hidden || IsInDialogue());
		WaypointWidget->UpdatePlacement();
		// 같은 목표까지 거리를 퀘스트 칸 진행 줄 끝에도
		HUDWidget->SetQuestDistance(WaypointWidget->GetShownMeters());
	}
}

void ATGHUD::BindPlayer(APawn* Pawn)
{
	UnbindPlayer();
	BoundPawn = Pawn;

	ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(Pawn);
	if (!Player)
	{
		return;
	}
	BoundPlayer = Player;
	Player->OnHealthChanged.AddUniqueDynamic(this, &ATGHUD::HandleHealthChanged);
	Player->OnSkillCooldownChanged.AddUniqueDynamic(this, &ATGHUD::HandleSkillCooldownChanged);

	// 새로 붙은 캐릭터는 쿨타임이 없으니 이전 캐릭터의 쿨타임 표시를 지움
	if (HUDWidget && bBindingEnabled)
	{
		HUDWidget->SetSkillCooldown(0, 0.f, 1.f);
		HUDWidget->SetSkillCooldown(1, 0.f, 1.f);
	}

	// 장비 컴포넌트가 붙어 있으면 장비가 바뀔 때 최대치를 다시 읽음
	if (UTGEquipmentComponent* Equipment = Player->FindComponentByClass<UTGEquipmentComponent>())
	{
		BoundEquipment = Equipment;
		Equipment->OnEquipmentChanged.AddUniqueDynamic(this, &ATGHUD::HandleEquipmentChanged);
		LastActiveSet = Equipment->GetActiveSet();
	}

	// 첫 체력 알림을 놓쳤을 수 있어 지금 값을 바로 채움
	bHealthKnown = false;
	HandleHealthChanged(Player->CurrentHealth, Player->MaxHealth);
	// 살아 있는 캐릭터로 다시 빙의하면 사망 때 낮춘 배경음을 되돌림
	if (Player->CurrentHealth > 0.f)
	{
		if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
		{
			Sound->NotifyPlayerDeath(false);
		}
		HandlePlayerRevived();
	}
	LastStamina = -1.f;
	LastMaxStamina = -1.f;
	LastQiFraction = -1.f;
	LastPotion = -1.f;
	HealUsedTime = -1.f;
	bWasHealing = false;
	LastGems = -1;
	LastAwake = -1;
	PollPlayer();
}

void ATGHUD::UnbindPlayer()
{
	if (ATGPlayerCharacter* Player = BoundPlayer.Get())
	{
		Player->OnHealthChanged.RemoveDynamic(this, &ATGHUD::HandleHealthChanged);
		Player->OnSkillCooldownChanged.RemoveDynamic(this, &ATGHUD::HandleSkillCooldownChanged);
	}
	if (UTGEquipmentComponent* Equipment = BoundEquipment.Get())
	{
		Equipment->OnEquipmentChanged.RemoveDynamic(this, &ATGHUD::HandleEquipmentChanged);
	}
	BoundPawn.Reset();
	BoundPlayer.Reset();
	BoundEquipment.Reset();
}

void ATGHUD::PollPlayer()
{
	const ATGPlayerCharacter* Player = BoundPlayer.Get();
	if (!Player || !HUDWidget)
	{
		return;
	}

	// 맵을 옮길 때 맡길 장비와 기
	CachedQi = QiProperty ? QiProperty->GetPropertyValue_InContainer(Player) : -1.f;
	CachedGear.Reset();
	if (const UTGEquipmentComponent* Equipment = BoundEquipment.Get())
	{
		for (const ETGEquipSlot Slot : { ETGEquipSlot::Bracer, ETGEquipSlot::Ring, ETGEquipSlot::Necklace })
		{
			const FName ItemID = Equipment->GetEquipGear(Slot);
			if (!ItemID.IsNone())
			{
				CachedGear.Add(ItemID);
			}
		}
	}

	// 스태미나
	if (Player->CurrentStamina != LastStamina || Player->MaxStamina != LastMaxStamina)
	{
		LastStamina = Player->CurrentStamina;
		LastMaxStamina = Player->MaxStamina;
		HUDWidget->SetStamina(LastStamina, LastMaxStamina);
	}

	UTGSoundSubsystem* Sound = GetSoundSubsystem();

	// 각성은 켜지고 꺼질 때만 넘김
	if (AwakenedProperty)
	{
		const int32 Awake = AwakenedProperty->GetPropertyValue_InContainer(Player) ? 1 : 0;
		if (Awake != LastAwake)
		{
			// 처음 읽은 값은 소리 없음
			if (Sound && LastAwake != -1)
			{
				Sound->NotifyAwakening(Awake == 1);
			}
			// 각성 횟수 기록
			if (LastAwake == 0 && Awake == 1)
			{
				if (UTGSessionSubsystem* Session = GetSession())
				{
					Session->AddAwakening();
				}
			}
			LastAwake = Awake;
			HUDWidget->SetAwakening(Awake == 1, 0.f, 0.f);
			if (NoticeWidget)
			{
				NoticeWidget->SetAwakening(Awake == 1);
			}
			// 각성이 끝나면 기 게이지를 다시 그림
			LastQiFraction = -1.f;
		}
	}

	// 기 게이지
	if (QiProperty && MaxQiProperty)
	{
		const float MaxQi = MaxQiProperty->GetPropertyValue_InContainer(Player);
		const float Fraction = MaxQi > 0.f ? FMath::Clamp(QiProperty->GetPropertyValue_InContainer(Player) / MaxQi, 0.f, 1.f) : 0.f;
		if (Fraction != LastQiFraction)
		{
			// 기가 가득 차는 순간 한 번
			if (Sound && LastQiFraction >= 0.f && LastQiFraction < 1.f && Fraction >= 1.f && LastAwake == 0)
			{
				Sound->PlayCue(ETGSoundCue::QiFull);
			}
			LastQiFraction = Fraction;
			HUDWidget->SetQi(Fraction);
		}
	}

	// 호리병: 팀 쿨타임 값은 이름으로도 못 읽어서, 쿨타임과 같이 시작되는 회복 몽타주로 마신 시각을 잼
	const float Now = GetWorld()->GetTimeSeconds();
	const UAnimInstance* Anim = Player->GetMesh() ? Player->GetMesh()->GetAnimInstance() : nullptr;
	const bool bHealing = Player->HealMontage && Anim && Anim->Montage_IsPlaying(Player->HealMontage);
	if (bHealing && !bWasHealing)
	{
		HealUsedTime = Now;
	}
	bWasHealing = bHealing;
	const float HealCooldown = HealCooldownProperty ? HealCooldownProperty->GetPropertyValue_InContainer(Player) : 15.f;
	const float Potion = HealUsedTime < 0.f ? 1.f : FMath::Clamp((Now - HealUsedTime) / FMath::Max(HealCooldown, 0.01f), 0.f, 1.f);
	if (Potion != LastPotion)
	{
		// 다시 가득 차는 순간 한 번
		if (Sound && LastPotion >= 0.f && LastPotion < 1.f && Potion >= 1.f)
		{
			Sound->PlayCue(ETGSoundCue::PotionReady);
		}
		LastPotion = Potion;
		HUDWidget->SetPotion(Potion);
	}

	// 검기 (옥은 다 찬 칸 수)
	if (SwordEnergyProperty)
	{
		const int32 Gems = FMath::Clamp(FMath::FloorToInt(SwordEnergyProperty->GetPropertyValue_InContainer(Player)), 0, 3);
		if (Gems != LastGems)
		{
			// 각성 중 검기 옥이 늘 때
			if (Sound && LastGems >= 0 && Gems > LastGems && LastAwake == 1)
			{
				Sound->PlayCue(ETGSoundCue::GemUp);
			}
			LastGems = Gems;
			HUDWidget->SetGems(Gems);
		}
	}
}

void ATGHUD::ScanFoes()
{
	const APawn* Pawn = BoundPawn.Get();
	if (!Pawn || !HUDWidget)
	{
		return;
	}

	// 레이더 좌표는 카메라가 보는 방향 기준 (X = 오른쪽, Y = 앞, 미터)
	const APlayerController* PlayerController = GetOwningPlayerController();
	const FRotator View(0.f, PlayerController ? PlayerController->GetControlRotation().Yaw : Pawn->GetActorRotation().Yaw, 0.f);
	const FVector Forward = View.Vector();
	const FVector Right = FRotationMatrix(View).GetUnitAxis(EAxis::Y);
	const FVector Origin = Pawn->GetActorLocation();
	const float RadarRangeSquared = FMath::Square(RadarSearchRange * 100.f);

	struct FFoe
	{
		float DistanceSquared;
		FVector2D Offset;
		int32 Kind;
	};
	TArray<FFoe> Foes;
	UCheonmaHealthComponent* NearestBoss = nullptr;
	float BossDistanceSquared = FMath::Square(BossBarRange * 100.f);
	AEnemyCharacter* NearestMidBoss = nullptr;
	float MidBossDistanceSquared = BossDistanceSquared;

	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		APawn* Other = *It;
		if (Other == Pawn)
		{
			continue;
		}

		// 천마는 보스(마름모), 일반 적은 점
		int32 Kind = 0;
		const FVector Delta = Other->GetActorLocation() - Origin;
		const float DistanceSquared = Delta.SizeSquared2D();
		if (UCheonmaHealthComponent* Cheonma = Other->FindComponentByClass<UCheonmaHealthComponent>())
		{
			if (Cheonma->IsDead())
			{
				continue;
			}
			Kind = 2;
			if (DistanceSquared < BossDistanceSquared)
			{
				BossDistanceSquared = DistanceSquared;
				NearestBoss = Cheonma;
			}
		}
		else if (AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Other))
		{
			if (Enemy->IsDead())
			{
				continue;
			}
			// 처치 기록 구독
			Enemy->OnDied.AddUniqueDynamic(this, &ATGHUD::HandleEnemyDied);
			// 호법(중간 보스)도 보스 마름모와 체력바
			if (Enemy->IsA<AMidBossCharacter>())
			{
				Kind = 2;
				if (DistanceSquared < MidBossDistanceSquared)
				{
					MidBossDistanceSquared = DistanceSquared;
					NearestMidBoss = Enemy;
				}
			}
		}
		else
		{
			continue;
		}

		// 피해 숫자 구독
		Other->OnTakeAnyDamage.AddUniqueDynamic(this, &ATGHUD::HandleFoeDamaged);

		if (DistanceSquared <= RadarRangeSquared)
		{
			Foes.Add({ DistanceSquared, FVector2D(FVector::DotProduct(Delta, Right), FVector::DotProduct(Delta, Forward)) / 100.f, Kind });
		}
	}

	// 가까운 순서로 최대 개수까지
	Foes.Sort([](const FFoe& A, const FFoe& B)
	{
		return A.DistanceSquared < B.DistanceSquared;
	});
	TArray<FVector2D> Offsets;
	TArray<int32> Kinds;
	for (int32 Index = 0; Index < FMath::Min(Foes.Num(), TGHUDBind::MaxRadarFoes); ++Index)
	{
		Offsets.Add(Foes[Index].Offset);
		Kinds.Add(Foes[Index].Kind);
	}
	HUDWidget->SetRadarFoes(Offsets, Kinds);

	// 보스 체력바 (가장 가까운 천마, 없으면 가장 가까운 호법)
	if (!NearestBoss && NearestMidBoss)
	{
		if (BoundCheonma.IsValid())
		{
			HideBoss();
		}
		const float MidBossMaxHealth = NearestMidBoss->GetMaxHealth();
		const float MidBossFraction = MidBossMaxHealth > 0.f ? FMath::Clamp(NearestMidBoss->GetHealth() / MidBossMaxHealth, 0.f, 1.f) : 0.f;
		HUDWidget->SetBoss(true, MidBossName, MidBossSubtitle, MidBossFraction);
		bBossShown = true;
		return;
	}
	if (!NearestBoss)
	{
		if (bBossShown)
		{
			HideBoss();
		}
		return;
	}
	if (NearestBoss != BoundCheonma.Get())
	{
		if (UCheonmaHealthComponent* OldCheonma = BoundCheonma.Get())
		{
			OldCheonma->OnCheonmaDied.RemoveDynamic(this, &ATGHUD::HandleCheonmaDied);
		}
		BoundCheonma = NearestBoss;
		NearestBoss->OnCheonmaDied.AddUniqueDynamic(this, &ATGHUD::HandleCheonmaDied);
	}
	// 2단계는 강기 뒤 Phase2 HP로 다시 차므로 그 값을 최대치로 씀
	const int32 Phase = NearestBoss->GetCurrentPhase();
	float MaxHP = NearestBoss->GetMaxHP();
	if (Phase >= 2 && Phase2HPProperty)
	{
		MaxHP = Phase2HPProperty->GetPropertyValue_InContainer(NearestBoss);
	}
	const float Fraction = MaxHP > 0.f ? FMath::Clamp(NearestBoss->GetCurrentHP() / MaxHP, 0.f, 1.f) : 0.f;
	HUDWidget->SetBoss(true, CheonmaName, FText::Format(BossPhaseFormat, FText::AsNumber(Phase)), Fraction);
	bBossShown = true;
	UpdatePhaseInk(NearestBoss);
}

void ATGHUD::RefreshWaypoint()
{
	float HideMeters = 4.f;
	AActor* Target = FindWaypointTarget(HideMeters);
	WaypointWidget->SetTarget(Target, HideMeters);
}

AActor* ATGHUD::FindWaypointTarget(float& OutHideMeters)
{
	OutHideMeters = 4.f;
	UWorld* World = GetWorld();
	const APawn* Pawn = BoundPawn.Get();
	UTGSpawnHistory* History = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSpawnHistory>() : nullptr;
	if (!World || !Pawn || !History)
	{
		return nullptr;
	}
	if (!WaypointQuestTable)
	{
		WaypointQuestTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Taegeuk/Quest/DT_HuntQuests.DT_HuntQuests"));
	}
	if (!WaypointQuestTable || WaypointQuestTable->GetRowStruct() != FTGHuntQuestRow::StaticStruct())
	{
		return nullptr;
	}
	const FVector From = Pawn->GetActorLocation();

	// 가장 가까운 사물 (조건에 맞는 것만)
	auto Nearest = [&](auto&& Range, auto&& Accept) -> AActor*
	{
		AActor* Best = nullptr;
		float BestDistance = TNumericLimits<float>::Max();
		for (AActor* Actor : Range)
		{
			if (Actor && Accept(Actor))
			{
				const float Distance = FVector::DistSquared(Actor->GetActorLocation(), From);
				if (Distance < BestDistance)
				{
					BestDistance = Distance;
					Best = Actor;
				}
			}
		}
		return Best;
	};

	// 퀘스트 알림판과 같은 퀘스트를 고름 (몬스터 필드가 아니면 연습 먼저)
	const bool bMonsterField = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_VillageWorldone");
	FName SelectedId;
	const FTGHuntQuestRow* Selected = nullptr;
	for (const FName Id : WaypointQuestTable->GetRowNames())
	{
		const FTGHuntQuestRow* Row = WaypointQuestTable->FindRow<FTGHuntQuestRow>(Id, TEXT("Waypoint"));
		FTGHuntQuestProgress Progress;
		if (Row && !(bMonsterField && Row->bPracticeAction) && History->GetQuestProgress(Id, Progress) && Progress.State == ETGHuntQuestState::Active
			&& (!Selected || (Row->bPracticeAction && !Selected->bPracticeAction)))
		{
			Selected = Row;
			SelectedId = Id;
		}
	}

	// 퀘스트를 다 끝낸 몬스터 필드: 열린 출구
	if (!Selected)
	{
		if (!bMonsterField)
		{
			return nullptr;
		}
		OutHideMeters = 3.f;
		return Nearest(TActorRange<ABlockingVolume>(World), [](AActor* Actor) { return Actor->ActorHasTag(TEXT("Quest.FieldExit")); });
	}

	// 마을 연습: 대화는 촌장, 나머지는 연습장 (마당 안에 들어오면 숨김)
	if (Selected->bPracticeAction)
	{
		ATGPracticeYard* Yard = Cast<ATGPracticeYard>(Nearest(TActorRange<ATGPracticeYard>(World), [](AActor* Actor) { return !Actor->ActorHasTag(TEXT("PracticeTargetOnly")); }));
		if (SelectedId == TEXT("PracticeTalk"))
		{
			static TSoftClassPtr<AActor> ChiefClass(FSoftObjectPath(TEXT("/Game/Taegeuk/Characters/NPC/Blueprint/Common/BP_VillageChief.BP_VillageChief_C")));
			if (UClass* Class = ChiefClass.LoadSynchronous())
			{
				if (AActor* Chief = Nearest(TActorRange<AActor>(World, Class), [](AActor*) { return true; }))
				{
					// 대화 표시가 뜨는 거리 (연습장과 같은 3.5m)
					OutHideMeters = 3.5f;
					return Chief;
				}
			}
		}
		OutHideMeters = 8.f;
		return Yard;
	}

	// 마을에서 받은 사냥: 필드로 나가는 길
	if (!bMonsterField)
	{
		OutHideMeters = 3.f;
		return Nearest(TActorRange<ATGVillageTutorialExit>(World), [](AActor*) { return true; });
	}

	// 몬스터 필드 사냥: 이 목표를 내는 소환 위치, 그 둘레에 살아 있는 적이 있으면 가장 가까운 적
	const FName Objective = Selected->ObjectiveId.IsNone() ? SelectedId : Selected->ObjectiveId;
	AActor* Pool = Nearest(TActorRange<ATGMonsterSpawnPool>(World), [&](AActor* Actor)
	{
		const ATGMonsterSpawnPool* SpawnPool = CastChecked<ATGMonsterSpawnPool>(Actor);
		const UDataTable* Table = SpawnPool->SpawnTable.LoadSynchronous();
		if (!Table || Table->GetRowStruct() != FTGMonsterSpawnRow::StaticStruct())
		{
			return false;
		}
		bool bMatch = false;
		Table->ForeachRow<FTGMonsterSpawnRow>(TEXT("Waypoint"), [&](const FName& RowId, const FTGMonsterSpawnRow& Row)
		{
			const bool bObjective = (Row.ObjectiveId.IsNone() ? RowId : Row.ObjectiveId) == Objective;
			const bool bPool = SpawnPool->PoolId.IsNone() ? SpawnPool->ActorHasTag(Row.PoolId) : SpawnPool->PoolId == Row.PoolId;
			bMatch |= Row.bEnabled && !Row.PoolId.IsNone() && bObjective && bPool;
		});
		return bMatch;
	});
	const bool bMidBoss = Objective == TEXT("VillageQuest03");
	const FVector Around = Pool ? Pool->GetActorLocation() : From;
	const float RangeSquared = FMath::Square(WaypointEnemyRange * 100.f);
	AActor* Enemy = Nearest(TActorRange<AEnemyCharacter>(World), [&](AActor* Actor)
	{
		const AEnemyCharacter* Foe = CastChecked<AEnemyCharacter>(Actor);
		return !Foe->IsDead() && !Foe->IsA<ATGPracticeYard>() && (!bMidBoss || Foe->IsA<AMidBossCharacter>())
			&& FVector::DistSquared2D(Foe->GetActorLocation(), Around) <= RangeSquared;
	});
	if (Enemy)
	{
		return Enemy;
	}
	OutHideMeters = 6.f;
	return Pool;
}

void ATGHUD::HideBoss()
{
	if (UCheonmaHealthComponent* Cheonma = BoundCheonma.Get())
	{
		Cheonma->OnCheonmaDied.RemoveDynamic(this, &ATGHUD::HandleCheonmaDied);
	}
	BoundCheonma.Reset();
	bBossShown = false;
	if (HUDWidget)
	{
		HUDWidget->SetBoss(false, FText::GetEmpty(), FText::GetEmpty(), 0.f);
	}
	UpdatePhaseInk(nullptr);
}

void ATGHUD::UpdatePhaseInk(UCheonmaHealthComponent* Boss)
{
	if (!ScreenInkWidget)
	{
		return;
	}

	// 1단계 체력이 다 해 강기를 쓰는 동안만
	const bool bTransition = Boss && !Boss->IsDead() && Boss->GetCurrentPhase() < 2 && Boss->IsTransitionPending();
	if (!bTransition)
	{
		PhaseInkWaitStart = -1.f;
		ScreenInkWidget->Release();
		return;
	}
	if (ScreenInkWidget->IsPlaying())
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (PhaseInkWaitStart < 0.f)
	{
		PhaseInkWaitStart = Now;
	}

	// 강기 몽타주 재생 위치에 맞춰 시작 (AI가 강기를 늦게 시작해도 충격파와 맞음)
	float Into = -1.f;
	const ACharacter* BossCharacter = Cast<ACharacter>(Boss->GetOwner());
	UAnimInstance* Anim = BossCharacter && BossCharacter->GetMesh() ? BossCharacter->GetMesh()->GetAnimInstance() : nullptr;
	if (UAnimMontage* Montage = Anim ? Anim->GetCurrentActiveMontage() : nullptr)
	{
		if (Montage->GetName().Contains(PhaseInkMontageKey))
		{
			Into = Anim->Montage_GetPosition(Montage) / FMath::Max(Anim->Montage_GetPlayRate(Montage), 0.01f);
		}
	}
	if (Into < 0.f && Now - PhaseInkWaitStart >= PhaseInkMontageWait)
	{
		Into = Now - PhaseInkWaitStart;
	}
	if (Into >= 0.f)
	{
		ScreenInkWidget->Play(Into, PhaseInkChargeTime, PhaseInkBurstTime);
	}
}

void ATGHUD::HandleHealthChanged(float CurrentHealth, float MaxHealth)
{
	if (!HUDWidget || !bBindingEnabled)
	{
		return;
	}
	HUDWidget->SetHealth(CurrentHealth, MaxHealth);

	// 맞으면 화면 가장자리 핏빛 먹 · 체력바 흔들림 (최대치만 바뀐 알림은 빼고), 쓰러지면 걷음
	if (HurtWidget)
	{
		if (CurrentHealth <= 0.f)
		{
			HurtWidget->Clear();
		}
		else
		{
			if (bHealthKnown && CurrentHealth < LastHealth && FMath::IsNearlyEqual(MaxHealth, LastMaxHealth))
			{
				const float Strength = FMath::Clamp((LastHealth - CurrentHealth) / FMath::Max(MaxHealth, 1.f) * 4.f, 0.f, 1.f);
				HurtWidget->PlayHit(Strength);
				HUDWidget->PlayHurt(Strength);
			}
			HurtWidget->SetHealthFraction(CurrentHealth / FMath::Max(MaxHealth, 1.f));
		}
	}

	// 사망 화면은 쓰러질 때 열고 부활하면 닫음
	if (bHealthKnown)
	{
		if (LastHealth > 0.f && CurrentHealth <= 0.f)
		{
			HandlePlayerDied();
		}
		else if (LastHealth <= 0.f && CurrentHealth > 0.f)
		{
			HandlePlayerRevived();
		}
	}

	// 피격·사망·부활 소리 (최대치만 바뀐 알림은 빼고)
	if (UTGSoundSubsystem* Sound = GetSoundSubsystem(); Sound && bHealthKnown)
	{
		if (LastHealth > 0.f && CurrentHealth <= 0.f)
		{
			Sound->NotifyPlayerDeath(true);
		}
		else if (LastHealth <= 0.f && CurrentHealth > 0.f)
		{
			Sound->NotifyPlayerDeath(false);
		}
		else if (CurrentHealth < LastHealth && FMath::IsNearlyEqual(MaxHealth, LastMaxHealth))
		{
			Sound->PlayCue(ETGSoundCue::PlayerHurt);
		}
	}
	bHealthKnown = true;
	LastHealth = CurrentHealth;
	LastMaxHealth = MaxHealth;
}

void ATGHUD::HandleLevelUp(int32 NewLevel)
{
	if (!HUDWidget || !bBindingEnabled)
	{
		return;
	}
	HUDWidget->SetLevel(NewLevel);
	// 레벨 업은 알림 띠로
	PushNotice(FText::Format(LevelUpNoticeFormat, FText::AsNumber(NewLevel)), LevelUpNoticeDetail, 2.5f);
	if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
	{
		Sound->PlayCue(ETGSoundCue::LevelUp);
	}
}

void ATGHUD::HandleSkillUnlocked(ETGSkillSlot SkillSlot)
{
	const int32 Index = static_cast<int32>(SkillSlot);
	if (HUDWidget && bBindingEnabled && SkillUnlockTitles.IsValidIndex(Index))
	{
		PushNotice(SkillUnlockTitles[Index], SkillUnlockDetails.IsValidIndex(Index) ? SkillUnlockDetails[Index] : FText::GetEmpty(), 3.f);
		if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
		{
			Sound->PlayCue(ETGSoundCue::Unlock);
		}
	}
}

void ATGHUD::HandleSkillCooldownChanged(uint8 SkillSlot, float RemainingTime, float TotalCooldown)
{
	if (!HUDWidget || !bBindingEnabled)
	{
		return;
	}
	// 팀 슬롯 번호(ETGSkillSlot)를 위젯 칸(Q = 0, E = 1)으로, R은 쿨타임 칸이 없음
	if (SkillSlot == static_cast<uint8>(ETGSkillSlot::Q))
	{
		HUDWidget->SetSkillCooldown(0, RemainingTime, TotalCooldown);
	}
	else if (SkillSlot == static_cast<uint8>(ETGSkillSlot::E))
	{
		HUDWidget->SetSkillCooldown(1, RemainingTime, TotalCooldown);
	}
}

void ATGHUD::HandleEquipmentChanged()
{
	// 장비로 최대 체력·스태미나가 바뀔 수 있어 다시 읽음
	if (const ATGPlayerCharacter* Player = BoundPlayer.Get())
	{
		HandleHealthChanged(Player->CurrentHealth, Player->MaxHealth);
	}
	LastMaxStamina = -1.f;
	if (EquipWidget && EquipWidget->IsOpen())
	{
		EquipWidget->Refresh();
	}
	// 세 부위를 같은 세트로 맞춘 순간은 세트 소리, 나머지는 장착 소리
	const UTGEquipmentComponent* Equipment = BoundEquipment.Get();
	const ETGEquipSet ActiveSet = Equipment ? Equipment->GetActiveSet() : ETGEquipSet::None;
	const bool bSetCompleted = ActiveSet != ETGEquipSet::None && ActiveSet != LastActiveSet;
	LastActiveSet = ActiveSet;
	// 마을로 와서 입던 장비를 다시 입힐 때는 소리 없이
	if (UTGSoundSubsystem* Sound = (bBindingEnabled && !bRestoringGear) ? GetSoundSubsystem() : nullptr)
	{
		Sound->PlayCue(bSetCompleted ? ETGSoundCue::SetComplete : ETGSoundCue::Equip);
	}
}

UTGSoundSubsystem* ATGHUD::GetSoundSubsystem() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetSubsystem<UTGSoundSubsystem>() : nullptr;
}

void ATGHUD::HandleCheonmaDied()
{
	HideBoss();
	// 쓰러지는 연출을 보고 나서 클리어 화면
	if (!GetWorldTimerManager().IsTimerActive(ClearTimer))
	{
		GetWorldTimerManager().SetTimer(ClearTimer, this, &ATGHUD::ShowClearScreen, FMath::Max(ClearDelay, 0.01f), false);
	}
}

void ATGHUD::HandleFoeDamaged(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (!DamagedActor || Damage <= 0.f || !bBindingEnabled)
	{
		return;
	}

	// 플레이어가 준 피해만
	const APawn* Pawn = BoundPawn.Get();
	const bool bByPlayer = (InstigatedBy && InstigatedBy == GetOwningPlayerController())
		|| (Pawn && DamageCauser && (DamageCauser == Pawn || DamageCauser->GetInstigator() == Pawn || DamageCauser->GetOwner() == Pawn));
	if (!bByPlayer)
	{
		return;
	}
	const ATGPlayerCharacter* Player = BoundPlayer.Get();
	const bool bBig = Player && Damage >= Player->GetCurrentAttackPower() * BigHitRatio;

	// 적 피격 소리: 실제로 맞은 순간 맞은 자리에서 (큰 피해는 묵직한 소리)
	if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
	{
		Sound->PlayCueAtLocation(bBig ? ETGSoundCue::EnemyHitHeavy : ETGSoundCue::EnemyHit, DamagedActor->GetActorLocation());
	}

	if (!DamageNumberWidget)
	{
		return;
	}
	if (const UTGSessionSubsystem* Session = GetSession(); Session && !Session->GetShowDamageNumbers())
	{
		return;
	}

	// 맞은 적 머리 위
	float Radius = 0.f;
	float HalfHeight = 0.f;
	DamagedActor->GetSimpleCollisionCylinder(Radius, HalfHeight);
	const FVector Location = DamagedActor->GetActorLocation() + FVector(0.f, 0.f, HalfHeight + DamageNumberHeight);
	DamageNumberWidget->AddNumber(Location, Damage, bBig);
}

void ATGHUD::HandleEnemyDied(AEnemyCharacter* Enemy)
{
	if (Enemy)
	{
		Enemy->OnDied.RemoveDynamic(this, &ATGHUD::HandleEnemyDied);
	}
	if (UTGSessionSubsystem* Session = GetSession())
	{
		Session->AddKill();
	}
}

void ATGHUD::HandleQuestChanged(FName QuestId, FTGHuntQuestProgress Progress)
{
	// 한 번 바뀔 때 여러 퀘스트가 순서 없이 오니 다음 틱에 모아서 처리
	if (QuestBatch.Num() == 0)
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &ATGHUD::ProcessQuestChanges);
	}
	QuestBatch.AddUnique(QuestId);
}

void ATGHUD::ProcessQuestChanges()
{
	const TArray<FName> Batch = MoveTemp(QuestBatch);
	QuestBatch.Reset();
	UTGSpawnHistory* History = BoundHistory.Get();
	if (!History)
	{
		return;
	}

	TArray<FName> Completed;
	TArray<FName> Started;
	for (const FName Id : Batch)
	{
		FTGHuntQuestProgress Progress;
		if (!History->GetQuestProgress(Id, Progress))
		{
			continue;
		}
		const ETGHuntQuestState* Known = QuestStates.Find(Id);
		const ETGHuntQuestState Previous = Known ? *Known : ETGHuntQuestState::Locked;
		QuestStates.Add(Id, Progress.State);
		if (Previous == Progress.State)
		{
			continue;
		}
		if (Progress.State == ETGHuntQuestState::Completed)
		{
			Completed.Add(Id);
		}
		else if (Progress.State == ETGHuntQuestState::Active)
		{
			Started.Add(Id);
		}
	}
	// 시작할 때 처음 열리는 퀘스트와 처치 수 변화는 알리지 않음
	if (Completed.Num() == 0)
	{
		return;
	}

	// 앞 퀘스트 보상부터, 이어 열린 퀘스트는 사냥 퀘스트를 먼저
	Completed.StableSort([this](FName A, FName B)
	{
		return QuestDepth(A) < QuestDepth(B);
	});
	Started.StableSort([this](FName A, FName B)
	{
		return !IsPracticeQuest(A) && IsPracticeQuest(B);
	});

	bool bOnlyPractice = true;
	for (const FName Id : Completed)
	{
		bOnlyPractice &= IsPracticeQuest(Id);
		const ETGEquipSet* Set = QuestRewardSets.Find(Id);
		if (Set && *Set != ETGEquipSet::None)
		{
			RewardQueue.Add(Id);
		}
	}
	if (RewardQueue.Num() > 0)
	{
		if (!(RewardWidget && RewardWidget->IsOpen()))
		{
			ShowNextQueuedReward();
		}
		// 보상 창이 떴으면 다음 퀘스트는 창이 닫힐 때 알림
		if (RewardWidget && RewardWidget->IsOpen())
		{
			return;
		}
	}
	for (const FName Id : Started)
	{
		FTGHuntQuestProgress Progress;
		History->GetQuestProgress(Id, Progress);
		PushNotice(IsPracticeQuest(Id) ? LOCTEXT("PracticeNotice", "연습 마당") : LOCTEXT("NewQuest", "새 퀘스트"),
			FText::Format(LOCTEXT("NewQuestDetail", "{0} · {1}"), Progress.Title, QuestProgressText(Id, Progress)), 3.f);
	}
	// 연습 마지막 단계를 마침
	if (Started.Num() == 0 && bOnlyPractice)
	{
		PushNotice(LOCTEXT("PracticeNotice", "연습 마당"), LOCTEXT("PracticeDone", "연습을 모두 마쳤습니다"), 3.f);
	}
}

void ATGHUD::ShowNextQueuedReward()
{
	UTGSpawnHistory* History = BoundHistory.Get();
	while (History && RewardQueue.Num() > 0)
	{
		const FName Id = RewardQueue[0];
		RewardQueue.RemoveAt(0);
		const ETGEquipSet Set = QuestRewardSets.FindRef(Id);
		if (BossQuests.Contains(Id))
		{
			ShowBossDefeated(GuardianDefeatedText, Set);
			continue;
		}
		// 마지막 보상이면 지금 열린 퀘스트를 창이 닫힐 때 알림 (사냥 퀘스트를 먼저)
		FText NextTitle;
		FText NextProgress;
		if (RewardQueue.Num() == 0)
		{
			FName NextId;
			for (const TPair<FName, ETGHuntQuestState>& Known : QuestStates)
			{
				if (Known.Value == ETGHuntQuestState::Active && (NextId.IsNone() || (IsPracticeQuest(NextId) && !IsPracticeQuest(Known.Key))))
				{
					NextId = Known.Key;
				}
			}
			FTGHuntQuestProgress Next;
			if (!NextId.IsNone() && History->GetQuestProgress(NextId, Next) && Next.State == ETGHuntQuestState::Active)
			{
				NextTitle = Next.Title;
				NextProgress = QuestProgressText(NextId, Next);
			}
		}
		FTGHuntQuestProgress Done;
		History->GetQuestProgress(Id, Done);
		ShowQuestReward(Set, Done.Title, NextTitle, NextProgress);
		if (RewardWidget && RewardWidget->IsOpen())
		{
			return;
		}
	}
}

int32 ATGHUD::QuestDepth(FName QuestId) const
{
	const UDataTable* Table = QuestTable.LoadSynchronous();
	int32 Depth = 0;
	for (const FTGHuntQuestRow* Row = Table ? Table->FindRow<FTGHuntQuestRow>(QuestId, TEXT("HUDQuest"), false) : nullptr;
		Row && !Row->PrerequisiteQuest.IsNone() && Depth < 16;
		Row = Table->FindRow<FTGHuntQuestRow>(Row->PrerequisiteQuest, TEXT("HUDQuest"), false))
	{
		++Depth;
	}
	return Depth;
}

FText ATGHUD::QuestProgressText(FName QuestId, const FTGHuntQuestProgress& Progress) const
{
	const FText Format = IsPracticeQuest(QuestId) ? LOCTEXT("PracticeProgress", "진행 {0} / {1}") : LOCTEXT("HuntProgress", "처치 {0} / {1}");
	return FText::Format(Format, FText::AsNumber(Progress.CurrentKills), FText::AsNumber(Progress.RequiredKills));
}

bool ATGHUD::IsPracticeQuest(FName QuestId) const
{
	const UDataTable* Table = QuestTable.LoadSynchronous();
	const FTGHuntQuestRow* Row = Table ? Table->FindRow<FTGHuntQuestRow>(QuestId, TEXT("HUDQuest"), false) : nullptr;
	return Row && Row->bPracticeAction;
}

void ATGHUD::HandleClearKey()
{
	if (!MenuWidget)
	{
		return;
	}
	const ETGMenuScreen Screen = MenuWidget->GetScreen();
	// 사망 화면은 뜨고 1초 뒤부터 (죽는 순간 누르던 키로 넘어가지 않게)
	if (Screen == ETGMenuScreen::Clear || (Screen == ETGMenuScreen::Death && DeathShownTime >= 0.0 && GetWorld()->GetRealTimeSeconds() - DeathShownTime > 1.0))
	{
		ReturnToVillage();
	}
}

void ATGHUD::HandleReviveKey()
{
	// 사망 화면이 뜨고 1초 뒤부터 (죽는 순간 누르던 키로 넘어가지 않게)
	if (!MenuWidget || MenuWidget->GetScreen() != ETGMenuScreen::Death || DeathShownTime < 0.0 || GetWorld()->GetRealTimeSeconds() - DeathShownTime <= 1.0)
	{
		return;
	}
	if (ATGPlayerCharacter* Player = BoundPlayer.Get(); Player && Player->bIsDead)
	{
		Player->RespawnPlayer();
	}
}

void ATGHUD::ReturnToVillage()
{
	StashForTravel();
	if (MenuWidget)
	{
		MenuWidget->GoToVillage();
	}
}

void ATGHUD::StashForTravel()
{
	if (UTGSessionSubsystem* Session = GetSession())
	{
		Session->SetCarriedGear(CachedGear);
		if (CachedQi >= 0.f)
		{
			Session->SetCarriedQi(CachedQi);
		}
	}
}

void ATGHUD::RestoreCarriedGear()
{
	// 이 맵이 열릴 때 맡긴 것이 있었을 때만 (떠나는 맵의 HUD는 꺼내지 않음)
	if (!bCarriedGearPending && !bCarriedQiPending)
	{
		return;
	}
	UTGSessionSubsystem* Session = GetSession();
	ATGPlayerCharacter* Player = BoundPlayer.Get();
	UTGEquipmentComponent* Equipment = BoundEquipment.Get();
	if (!Session)
	{
		bCarriedGearPending = false;
		bCarriedQiPending = false;
		return;
	}
	if (!Player || !Equipment || !Player->HasActorBegunPlay())
	{
		return;
	}

	if (bCarriedGearPending)
	{
		bCarriedGearPending = false;
		bRestoringGear = true;
		for (const FName& ItemID : Session->TakeCarriedGear())
		{
			Equipment->Equip(ItemID);
		}
		bRestoringGear = false;
		LastActiveSet = Equipment->GetActiveSet();
	}

	if (bCarriedQiPending)
	{
		bCarriedQiPending = false;
		const float Qi = Session->TakeCarriedQi();
		if (Qi >= 0.f && QiProperty)
		{
			const float MaxQi = MaxQiProperty ? MaxQiProperty->GetPropertyValue_InContainer(Player) : Qi;
			QiProperty->SetPropertyValue_InContainer(Player, FMath::Clamp(Qi, 0.f, MaxQi));
			// 되돌린 값은 처음 읽은 값처럼 (기 가득 소리 없음)
			LastQiFraction = -1.f;
		}
	}
}

void ATGHUD::HandlePlayerDied()
{
	EndDialogue();
	if (UTGSessionSubsystem* Session = GetSession())
	{
		Session->AddDeath();
	}
	if (MenuWidget && MenuWidget->GetScreen() != ETGMenuScreen::Clear)
	{
		MenuWidget->ShowDeath();
		SetHUDHidden(true);
		DeathShownTime = GetWorld()->GetRealTimeSeconds();
	}
}

void ATGHUD::HandlePlayerRevived()
{
	if (MenuWidget && MenuWidget->GetScreen() == ETGMenuScreen::Death)
	{
		MenuWidget->CloseScreen();
		SetHUDHidden(false);
		// 사망 화면이 흑백을 껐으니 각성 상태를 다시 넘김
		LastAwake = -1;
	}
}

void ATGHUD::SetHUDHidden(bool bHide)
{
	if (WaypointWidget)
	{
		WaypointWidget->SetSuppressed(bHide);
	}
	if (HUDWidget)
	{
		HUDWidget->SetVisibility(bHide ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	if (NoticeWidget)
	{
		NoticeWidget->SetVisibility(bHide ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (DamageNumberWidget)
	{
		DamageNumberWidget->ClearNumbers();
		DamageNumberWidget->SetVisibility(bHide ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (PromptWidget)
	{
		PromptWidget->SetVisibility(!bHide && PromptWidget->GetTarget() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

TArray<FText> ATGHUD::BuildPauseStatus() const
{
	TArray<FText> Values;

	// 퀘스트
	const FText QuestTitle = HUDWidget ? HUDWidget->GetQuestTitle() : FText::GetEmpty();
	const FText QuestProgress = HUDWidget ? HUDWidget->GetQuestProgress() : FText::GetEmpty();
	if (QuestTitle.IsEmpty())
	{
		Values.Add(LOCTEXT("NoQuest", "없음"));
	}
	else if (QuestProgress.IsEmpty())
	{
		Values.Add(QuestTitle);
	}
	else
	{
		// 제목과 진행은 두 줄로 (한 줄로 붙이면 폭이 모자랄 때 숫자만 다음 줄로 떨어짐)
		Values.Add(FText::Format(LOCTEXT("QuestLines", "{0}\n{1}"), QuestTitle, QuestProgress));
	}

	// 레벨
	const UTGGameInstance* GameInstance = BoundGameInstance.Get();
	Values.Add(GameInstance ? FText::Format(LOCTEXT("LevelOnly", "Lv.{0}"), FText::AsNumber(GameInstance->GetLevel())) : FText::GetEmpty());
	return Values;
}

FText ATGHUD::GetSetName() const
{
	const UTGEquipmentComponent* Equipment = BoundEquipment.Get();
	const ETGEquipSet Set = Equipment ? Equipment->GetActiveSet() : ETGEquipSet::None;
	// 패키징하면 열거형 표시 이름이 빠져서 여기서 이름을 붙임
	switch (Set)
	{
	case ETGEquipSet::DawnMist:
		return LOCTEXT("SetDawnMist", "새벽안개");
	case ETGEquipSet::MoonHalo:
		return LOCTEXT("SetMoonHalo", "달무리");
	case ETGEquipSet::DarkCloud:
		return LOCTEXT("SetDarkCloud", "먹구름");
	case ETGEquipSet::None:
		return LOCTEXT("NoSet", "없음");
	default:
		return FText::FromString(StaticEnum<ETGEquipSet>()->GetNameStringByValue(static_cast<int64>(Set)));
	}
}

UTGSessionSubsystem* ATGHUD::GetSession() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UTGSessionSubsystem>() : nullptr;
}

#undef LOCTEXT_NAMESPACE
