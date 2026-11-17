#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TGGameInstance.h"
#include "UI/TGItemData.h"
#include "UI/TGDialogueWidget.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "TGHUD.generated.h"

class UTGHUDWidget;
class UTGNoticeWidget;
class UTGMenuWidget;
class UTGDamageNumberWidget;
class UTGEquipWidget;
class UTGRewardWidget;
class UTGPromptWidget;
class UTGVictoryWidget;
class UTGScreenInkWidget;
class UTGHurtWidget;
class UTGWaypointWidget;
class UTexture2D;
class USceneComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FTGDialogueFinished);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTGRewardFinished, ETGEquipSet, Set, bool, bEquipped);
class UDamageType;
class UTGSessionSubsystem;
class AEnemyCharacter;
class UPostProcessComponent;
class UMaterialInterface;
class ATGPlayerCharacter;
class UTGEquipmentComponent;
class UCheonmaHealthComponent;
class FFloatProperty;
class FBoolProperty;

/**
 * 인게임 HUD 액터 (게임모드의 HUD Class로 지정)
 * 시작할 때 WBP_TGHUD를 만들어 화면에 띄움
 * 게임 상태는 팀 델리게이트(체력, 레벨 업, 기술 해금, 장비 변경, 천마 사망)를 구독해서 위젯에 넘기고 플레이어 상태 소리(UTGSoundSubsystem)를 부름
 * 화면 톤(평소 수묵 톤, 각성 흑백) 후처리도 여기서 화면 전체에 걸어 레벨마다 볼륨을 두지 않아도 됨
 * 플레이어가 적에게 준 피해를 숫자로 띄움 (UTGDamageNumberWidget, 일시정지 설정에서 끔)
 * 장비 창(I)과 퀘스트 보상 창(UTGEquipWidget · UTGRewardWidget)을 띄우고, 떠 있는 동안 게임을 멈춤
 * 대화 창(UTGDialogueWidget)과 상호작용 표시(UTGPromptWidget)는 대화 · 상호작용 담당이 부르는 함수로 띄움
 */
UCLASS()
class TAEGEUK_API ATGHUD : public AHUD
{
	GENERATED_BODY()

public:
	ATGHUD();

	virtual void Tick(float DeltaSeconds) override;

	/** 화면에 띄운 HUD 위젯 (BeginPlay 전에는 비어 있음) */
	UFUNCTION(BlueprintPure, Category = "UI|HUD")
	UTGHUDWidget* GetHUDWidget() const;

	/** 게임 상태 연결 켜기·끄기 (끄면 HUD 시험 액터가 넘긴 값을 덮어쓰지 않음, 다시 켜면 지금 값으로 다시 채움) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetGameStateBinding(bool bEnabled);

	/** 화면 위 가운데 알림 띠. 앞 알림이 있으면 끝난 뒤에 띄움 */
	UFUNCTION(BlueprintCallable, Category = "UI|Notice")
	void PushNotice(const FText& Title, const FText& Detail, float Duration = 2.5f, bool bStamp = false);

	/** 화면에 띄운 알림 띠 위젯  */
	UFUNCTION(BlueprintPure, Category = "UI|Notice")
	UTGNoticeWidget* GetNoticeWidget() const;

	/** 일시정지 열기·닫기 (사망·클리어 화면 중에는 무시) */
	UFUNCTION(BlueprintCallable, Category = "UI|Menu")
	void TogglePause();

	/**
	 * 보스 처치 연출  */
	UFUNCTION(BlueprintCallable, Category = "UI|Victory")
	void ShowBossDefeated(const FText& Title, ETGEquipSet RewardSet);

	/** 보스 처치 연출 위젯  */
	UFUNCTION(BlueprintPure, Category = "UI|Victory")
	UTGVictoryWidget* GetVictoryWidget() const;

	/** 클리어 연출 바로 띄우기*/
	UFUNCTION(BlueprintCallable, Category = "UI|Menu")
	void ShowClearScreen();

	/** 화면에 띄운 메뉴 위젯  */
	UFUNCTION(BlueprintPure, Category = "UI|Menu")
	UTGMenuWidget* GetMenuWidget() const;

	/** 퀘스트 보상 창 띄우기 */
	UFUNCTION(BlueprintCallable, Category = "UI|Equipment")
	void ShowReward(ETGEquipSet Set, const FText& QuestName);

	/** 퀘스트 보상 창 + 다음 퀘스트 연계 */
	UFUNCTION(BlueprintCallable, Category = "UI|Equipment")
	void ShowQuestReward(ETGEquipSet Set, const FText& QuestName, const FText& NextQuestTitle, const FText& NextQuestProgress);

	/** 보상 세 부위를 한 번에 입고 보상 창을 닫음 (F) */
	UFUNCTION(BlueprintCallable, Category = "UI|Equipment")
	void AcceptReward();

	/** 보상을 입지 않고 보관하고 보상 창을 닫음 (ESC) */
	UFUNCTION(BlueprintCallable, Category = "UI|Equipment")
	void KeepReward();

	/** 보상 창이 닫혔을 때 (받은 세트, 바로 장착했는지). 퀘스트 담당이 다음 퀘스트를 이어 받는 곳 */
	UPROPERTY(BlueprintAssignable, Category = "UI|Equipment")
	FTGRewardFinished OnRewardFinished;

	/** 장비 창 열기 · 닫기 (I, 일시정지 · 사망 · 클리어 화면 중에는 무시) */
	UFUNCTION(BlueprintCallable, Category = "UI|Equipment")
	void ToggleEquipment();

	/** 장비 창 · 보상 창을 모두 닫고 게임을 다시 돌림 */
	UFUNCTION(BlueprintCallable, Category = "UI|Equipment")
	void CloseWindows();

	/** 장비 창 위젯  */
	UFUNCTION(BlueprintPure, Category = "UI|Equipment")
	UTGEquipWidget* GetEquipWidget() const;

	/** 보상 창 위젯  */
	UFUNCTION(BlueprintPure, Category = "UI|Equipment")
	UTGRewardWidget* GetRewardWidget() const;

	/**
	 * 대화 시작
	 * F 계속 · ESC 넘김. 마지막 장을 넘기거나 건너뛰면 OnDialogueFinished
	 */
	UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
	void StartDialogue(const FText& Speaker, UTexture2D* Portrait, const TArray<FTGDialoguePage>& Pages);

	/** 대화 끝내기 */
	UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
	void EndDialogue();

	UFUNCTION(BlueprintPure, Category = "UI|Dialogue")
	bool IsInDialogue() const;

	/** 대화가 끝났을 때  */
	UPROPERTY(BlueprintAssignable, Category = "UI|Dialogue")
	FTGDialogueFinished OnDialogueFinished;

	/** 대화 창 위젯  */
	UFUNCTION(BlueprintPure, Category = "UI|Dialogue")
	UTGDialogueWidget* GetDialogueWidget() const;

	/** 상호작용 표시: 대상 머리 위에 이름과 'F + 동작' */
	UFUNCTION(BlueprintCallable, Category = "UI|Interact")
	void ShowInteractPrompt(AActor* Target, const FText& Name, const FText& Action, float HeightOffset = 40.f);

	/** 상호작용 표시: 액터에 붙은 부품 머리 위 */
	UFUNCTION(BlueprintCallable, Category = "UI|Interact")
	void ShowInteractPromptAt(USceneComponent* Target, const FText& Name, const FText& Action, float HeightOffset = 20.f);

	/** 상호작용 표시 끔 */
	UFUNCTION(BlueprintCallable, Category = "UI|Interact")
	void HideInteractPrompt();

	/** 이 대상의 표시일 때만 끔 */
	UFUNCTION(BlueprintCallable, Category = "UI|Interact")
	void HideInteractPromptFor(const UObject* Target);

	/** 방금 F를 눌렀고 이 대상 표시가 떠 있으면 true를 돌려주고 지움 (퀘스트 대화처럼 HUD 밖에서 F를 받을 때) */
	bool ConsumeInteractPress(const UObject* Target);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** 띄울 HUD 위젯 클래스 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	TSubclassOf<UTGHUDWidget> HUDWidgetClass;

	/** 화면 톤 후처리 머티리얼 . */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Tone")
	TObjectPtr<UMaterialInterface> InkToneMaterial;

	/** 하늘만 수묵 하늘(한지빛 바탕 · 먹 구름 · 먼 산)로 바꾸는 후처리 머티리얼 (비우면 맵 원래 하늘) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Tone")
	TObjectPtr<UMaterialInterface> InkSkyMaterial;

	/** 화면 톤을 거는 후처리 */
	UPROPERTY(VisibleAnywhere, Category = "UI|Tone")
	TObjectPtr<UPostProcessComponent> InkTonePostProcess;

	// 게임 상태 연결

	/** 레이더 적과 보스를 다시 찾는 간격  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	float ScanInterval = 0.1f;

	/** 레이더에 넣을 적의 최대 거리  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	float RadarSearchRange = 45.f;

	/** 보스 체력바를 띄우는 거리  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	float BossBarRange = 50.f;

	/** 천마 체력바 이름 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	FText CheonmaName;

	/** 호법(중간 보스) 체력바 이름 · 아래 줄 문구 (천마가 근처에 없을 때 같은 보스 체력바에 띄움) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	FText MidBossName;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	FText MidBossSubtitle;

	/** 보스 단계 문구 ({0} = 단계 번호) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	FText BossPhaseFormat;

	/** 진행 중인 퀘스트 목표를 화면 웨이포인트(마름모 + 거리)로 보여 줌 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Waypoint")
	bool bShowQuestWaypoint = true;

	/** 웨이포인트 목표를 다시 고르는 간격 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Waypoint")
	float WaypointInterval = 0.5f;

	/** 사냥 퀘스트에서 소환 위치 둘레 이 거리 안의 살아 있는 적을 먼저 가리킴 (m) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Waypoint")
	float WaypointEnemyRange = 50.f;

	/** 천마강기 화면 먹 위젯 클래스 (비우면 끔) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Boss")
	TSubclassOf<UTGScreenInkWidget> ScreenInkWidgetClass;

	/** 피격 화면 먹 위젯 클래스 (비우면 끔) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Hurt")
	TSubclassOf<UTGHurtWidget> HurtWidgetClass;

	/** 화면 먹 시간을 맞출 강기 몽타주 이름에 든 글자 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Boss")
	FString PhaseInkMontageKey = TEXT("Ganggi");

	/** 강기 시작 뒤 기를 모으는 때와 충격파 때 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Boss")
	float PhaseInkChargeTime = 7.3f;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Boss")
	float PhaseInkBurstTime = 8.9f;

	/** 전환 대기 뒤 강기 몽타주를 기다리는 시간 (못 찾으면 이때부터 재생) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Boss")
	float PhaseInkMontageWait = 2.f;

	/** 카메라 충돌 보정 (끄면 엔진 기본 스프링암 그대로) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Camera")
	bool bSmoothCameraCollision = true;

	/** 장애물에 걸릴 때 · 풀릴 때 카메라 거리 빠르기 (0 = 즉시) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Camera")
	float CameraPullInSpeed = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Camera")
	float CameraPullOutSpeed = 4.f;

	/** 알림 띠 위젯 클래스  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Notice")
	TSubclassOf<UTGNoticeWidget> NoticeWidgetClass;

	/** 레벨 업 알림 제목 ({0} = 새 레벨) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Notice")
	FText LevelUpNoticeFormat;

	/** 레벨 업 알림 설명  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Notice")
	FText LevelUpNoticeDetail;

	/** 기술 해금 알림 제목  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Notice")
	TArray<FText> SkillUnlockTitles;

	/** 기술 해금 알림 설명  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Notice")
	TArray<FText> SkillUnlockDetails;

	/** 일시정지 · 사망 · 클리어 위젯 클래스  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Menu")
	TSubclassOf<UTGMenuWidget> MenuWidgetClass;

	/** 천마가 쓰러지고 클리어 화면을 띄우기까지 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Menu")
	float ClearDelay = 3.f;

	/** 피해 숫자 위젯 클래스  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|DamageNumber")
	TSubclassOf<UTGDamageNumberWidget> DamageNumberClass;

	/** 공격력의 몇 배 이상이면 큰 숫자로  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|DamageNumber")
	float BigHitRatio = 2.f;

	/** 장비 창 · 보상 창 위젯 클래스  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Equipment")
	TSubclassOf<UTGEquipWidget> EquipWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Equipment")
	TSubclassOf<UTGRewardWidget> RewardWidgetClass;

	/** 대화 창 · 상호작용 표시 위젯 클래스  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Dialogue")
	TSubclassOf<UTGDialogueWidget> DialogueWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Interact")
	TSubclassOf<UTGPromptWidget> PromptWidgetClass;

	/** 마을 사람 · 촌장에게 말을 걸 수 있는 거리 (cm) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Interact")
	float TalkRange = 300.f;

	/** 보스 처치 연출 위젯 클래스  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Victory")
	TSubclassOf<UTGVictoryWidget> VictoryWidgetClass;

	/** 클리어 띠 글자 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Victory")
	FText ClearBannerText;

	/** 숫자를 띄우는 높이  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|DamageNumber")
	float DamageNumberHeight = 10.f;

	/** 퀘스트를 마치면 받는 세트 (퀘스트 ID → 세트) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Quest")
	TMap<FName, ETGEquipSet> QuestRewardSets;

	/** 보상 창 대신 보스 처치 창으로 받는 퀘스트 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Quest")
	TSet<FName> BossQuests;

	/** 보스 처치 퀘스트를 마쳤을 때 띠 글자 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Quest")
	FText GuardianDefeatedText;

	/** 연습 단계인지 읽을 퀘스트 표 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Quest")
	TSoftObjectPtr<UDataTable> QuestTable;

private:
	/** 조종 중인 캐릭터가 바뀌면 구독을 옮김 */
	void BindPlayer(APawn* Pawn);

	/** 캐릭터 쪽 구독을 모두 끊음 */
	void UnbindPlayer();

	/** 알림이 없는 캐릭터 값(스태미나, 기, 각성 여부, 검기)을 읽어 바뀐 것만 위젯에 넘김 */
	void PollPlayer();

	/** 주변 적을 레이더에, 가까운 보스를 보스 체력바에 넘김 */
	void ScanFoes();

	/** 보스 체력바 숨김과 천마 사망 구독 해제 */
	void HideBoss();

	/** 진행 중인 퀘스트 목표를 골라 웨이포인트에 넘김 */
	void RefreshWaypoint();

	/** 웨이포인트 목표 (없으면 nullptr), 목표마다 숨기는 거리 (m) */
	AActor* FindWaypointTarget(float& OutHideMeters);

	/** 천마가 강기를 쓰는 동안 화면 먹을 띄우고, 2단계가 되거나 사라지면 걷음 */
	void UpdatePhaseInk(UCheonmaHealthComponent* Boss);

	UFUNCTION()
	void HandleHealthChanged(float CurrentHealth, float MaxHealth);

	UFUNCTION()
	void HandleLevelUp(int32 NewLevel);

	UFUNCTION()
	void HandleSkillUnlocked(ETGSkillSlot SkillSlot);

	/** 캐릭터 Q·E 쿨타임 알림을 위젯 쿨타임 칸으로 넘김  */
	UFUNCTION()
	void HandleSkillCooldownChanged(uint8 SkillSlot, float RemainingTime, float TotalCooldown);

	UFUNCTION()
	void HandleEquipmentChanged();

	UFUNCTION()
	void HandleCheonmaDied();

	/** 적·천마가 피해를 받으면 플레이어가 준 피해만 숫자로 */
	UFUNCTION()
	void HandleFoeDamaged(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	/** 적이 쓰러지면 처치 기록에 더함 */
	UFUNCTION()
	void HandleEnemyDied(AEnemyCharacter* Enemy);

	/** F: 클리어 · 사망 화면에서 마을로 */
	void HandleClearKey();

	/** Space: 사망 화면에서 이 레벨 시작 자리로 부활 */
	void HandleReviveKey();

	/** 마을 사람 · 촌장 평소 대화: 가까운 대상 머리 위에 표시하고 F로 한마디 */
	void UpdateTalkTarget();
	bool TryTalk();
	TWeakObjectPtr<AActor> TalkTarget;
	int32 TalkCount = 0;

	/** 퀘스트 대화 쪽이 받아 갈 F (누른 프레임) · HUD 밖에서 표시를 마지막으로 띄운 때 */
	uint64 InteractPressFrame = 0;
	double ExternalPromptTime = -1.0;

	/** 입던 장비를 세션에 맡기고 마을 맵으로 */
	void ReturnToVillage();

	/** 맵을 옮기기 전에 입던 장비와 기를 다시 넣음 */
	void RestoreCarriedGear();

	/** 맵을 옮길 때 입던 장비와 기를 세션에 맡김 */
	void StashForTravel();

	/** 키 지정: ESC(창 닫기 → 일시정지) · I(장비 창) · F(보상 장착 → 클리어 뒤 마을로) */
	void HandleEscapeKey();
	void HandleEquipKey();
	void HandleFKey();

	/** 보상 창 단추 */
	UFUNCTION()
	void HandleRewardEquipRequested();

	UFUNCTION()
	void HandleRewardKeepRequested();

	/** 보상 받기 마무리 */
	void FinishReward(bool bEquipped);

	/** 보상 창이 닫히면 이어 받을 퀘스트 */
	ETGEquipSet PendingRewardSet = ETGEquipSet::None;
	FText PendingNextQuestTitle;
	FText PendingNextQuestProgress;

	/** 퀘스트가 바뀌면 이번 프레임 것을 모아 다음 틱에 처리 */
	UFUNCTION()
	void HandleQuestChanged(FName QuestId, FTGHuntQuestProgress Progress);

	/** 마친 퀘스트는 보상 창 · 보스 처치 창, 이어 열린 퀘스트는 알림 띠 */
	void ProcessQuestChanges();

	/** 퀘스트 진행 문구 ('처치 0 / 8', 연습은 '진행 0 / 1') */
	FText QuestProgressText(FName QuestId, const FTGHuntQuestProgress& Progress) const;

	/** 연습 마당 단계인지 */
	bool IsPracticeQuest(FName QuestId) const;

	/** 앞 퀘스트를 몇 번 거쳐야 하는지 (한꺼번에 마쳤을 때 앞 퀘스트 보상부터) */
	int32 QuestDepth(FName QuestId) const;

	/** 보상이 한꺼번에 생기면 차례로 띄움. 마지막 보상 창이 닫힐 때만 다음 퀘스트 알림 */
	void ShowNextQueuedReward();
	TArray<FName> RewardQueue;

	TWeakObjectPtr<UTGSpawnHistory> BoundHistory;
	TMap<FName, ETGHuntQuestState> QuestStates;
	TArray<FName> QuestBatch;

	/** 장비 창 'I 닫기' 단추 */
	UFUNCTION()
	void HandleEquipCloseRequested();

	/** 장비 창 · 보상 창이 떠 있는지 */
	bool IsWindowOpen() const;

	/** 창이 뜨고 닫힐 때 게임 멈춤 · 마우스 · HUD 숨김 */
	void SetWindowMode(bool bOpen);

	/** 사망 화면 열기·닫기  */
	void HandlePlayerDied();
	void HandlePlayerRevived();

	/** 메뉴 화면이 떠 있는 동안 HUD와 알림 띠를 숨김 */
	void SetHUDHidden(bool bHide);

	/** 일시정지 판에 넣을 값 (퀘스트 · 레벨) */
	TArray<FText> BuildPauseStatus() const;

	/** 장착한 세트 이름 */
	FText GetSetName() const;

	/** 한 판 기록 (게임 인스턴스 서브시스템) */
	UTGSessionSubsystem* GetSession() const;

	UPROPERTY()
	TObjectPtr<UTGHUDWidget> HUDWidget;

	UPROPERTY()
	TObjectPtr<UTGNoticeWidget> NoticeWidget;

	UPROPERTY()
	TObjectPtr<UTGMenuWidget> MenuWidget;

	UPROPERTY()
	TObjectPtr<UTGDamageNumberWidget> DamageNumberWidget;

	UPROPERTY()
	TObjectPtr<UTGEquipWidget> EquipWidget;

	UPROPERTY()
	TObjectPtr<UTGRewardWidget> RewardWidget;

	UPROPERTY()
	TObjectPtr<UTGDialogueWidget> DialogueWidget;

	UPROPERTY()
	TObjectPtr<UTGPromptWidget> PromptWidget;

	UPROPERTY()
	TObjectPtr<UTGVictoryWidget> VictoryWidget;

	UPROPERTY()
	TObjectPtr<UTGScreenInkWidget> ScreenInkWidget;

	UPROPERTY()
	TObjectPtr<UTGHurtWidget> HurtWidget;

	UPROPERTY()
	TObjectPtr<UTGWaypointWidget> WaypointWidget;

	/** 웨이포인트용 퀘스트 · 소환 표 (처음 쓸 때 읽음) */
	UPROPERTY()
	TObjectPtr<UDataTable> WaypointQuestTable;

	UPROPERTY()
	TObjectPtr<UDataTable> WaypointSpawnTable;

	/** 전환 대기를 처음 본 시각 (-1 = 아님) */
	float PhaseInkWaitStart = -1.f;

	/** 보스 처치 획득 창에 띄운 장비 (F로 바로 장착), 클리어 연출인지 여부 */
	TArray<FName> VictoryRewardItems;
	bool bVictoryIsClear = false;

	/** 클리어 연출이 떠 있는지  */
	bool IsClearShown() const;

	/** 대화 동안 조작을 막은 캐릭터 */
	TWeakObjectPtr<APawn> DialogueBlockedPawn;

	/** 세트를 맞추는 순간 소리를 내려고 지난 세트를 기억 */
	ETGEquipSet LastActiveSet = ETGEquipSet::None;
	bool bWindowMode = false;

	FTimerHandle ClearTimer;

	/** 사망 화면이 뜬 때 (곧바로 F를 눌러 넘어가지 않게) */
	double DeathShownTime = -1.0;

	/** 구독 중인 조종 대상·캐릭터·게임 인스턴스·장비·천마 */
	TWeakObjectPtr<APawn> BoundPawn;
	TWeakObjectPtr<ATGPlayerCharacter> BoundPlayer;
	TWeakObjectPtr<UTGGameInstance> BoundGameInstance;
	TWeakObjectPtr<UTGEquipmentComponent> BoundEquipment;
	TWeakObjectPtr<UCheonmaHealthComponent> BoundCheonma;

	/** 팀 캐릭터의 보호된 값(각성·검기)을 블루프린트처럼 이름으로 읽기 위한 속성 정보 */
	FFloatProperty* QiProperty = nullptr;
	FFloatProperty* MaxQiProperty = nullptr;
	FFloatProperty* SwordEnergyProperty = nullptr;
	FBoolProperty* AwakenedProperty = nullptr;
	FFloatProperty* HealCooldownProperty = nullptr;
	FFloatProperty* Phase2HPProperty = nullptr;

	/** 호리병을 마신 시각 (-1 = 아직 안 마심), 지난 프레임에 회복 몽타주가 돌던지 */
	float HealUsedTime = -1.f;
	bool bWasHealing = false;

	/** 사운드 서브시스템 (없으면 소리만 안 남) */
	class UTGSoundSubsystem* GetSoundSubsystem() const;

	/** 지난 체력 (줄었을 때 피격·사망 소리, 처음 값과 최대치가 바뀐 경우는 건너뜀) */
	float LastHealth = 0.f;
	float LastMaxHealth = 0.f;
	bool bHealthKnown = false;

	/** 마지막으로 위젯에 넘긴 값 (바뀔 때만 다시 넘김, -1은 아직 안 넘김) */
	float LastStamina = -1.f;
	float LastMaxStamina = -1.f;
	float LastQiFraction = -1.f;
	float LastPotion = -1.f;
	int32 LastGems = -1;
	int32 LastAwake = -1;
	bool bBossShown = false;
	bool bBindingEnabled = true;
	bool bRestoringGear = false;
	/** 이 맵이 열릴 때 세션에 맡긴 장비 · 기가 있었는지 (떠나는 맵의 HUD가 맡긴 것을 꺼내지 않게) */
	bool bCarriedGearPending = false;
	bool bCarriedQiPending = false;

	/** 맵이 닫힐 때 맡길 값 (캐릭터가 먼저 정리돼도 쓸 수 있게 매 프레임 적어 둠) */
	TArray<FName> CachedGear;
	float CachedQi = -1.f;
	float ScanTimer = 0.f;
	float WaypointTimer = 0.f;
};
