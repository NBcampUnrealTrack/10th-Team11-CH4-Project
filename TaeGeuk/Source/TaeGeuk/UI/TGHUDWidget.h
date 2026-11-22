#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGHUDWidget.generated.h"

class UImage;
class UTextBlock;
class UCanvasPanel;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMaterialParameterCollection;

/**
 * 인게임 HUD 위젯 (WBP_TGHUD의 부모 클래스)
 * 게임 쪽은 Set… 함수로 값만 넘기고, 화면 반영과 연출은 이 클래스가 처리함
 * BindWidget 변수 이름은 WBP_TGHUD의 위젯 이름과 같아야 함
 */
UCLASS(Abstract)
class TAEGEUK_API UTGHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UTGHUDWidget(const FObjectInitializer& ObjectInitializer);

	/** 체력바와 수치 표시 (줄어들면 잔상이 따라 내려감) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetHealth(float Current, float Max);

	/** 맞았을 때 체력바와 수치가 잠깐 흔들림 (Strength 0~1) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void PlayHurt(float Strength);

	/** 스태미나바 표시 */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetStamina(float Current, float Max);

	/** 레벨 표시 (QiUnlockLevel부터 각성 게이지와 R 슬롯 해금) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetLevel(int32 NewLevel);

	/** 기 게이지 표시 (Fraction 0~1, 가득 차면 R 사용 가능 표시) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetQi(float Fraction);

	/** 각성 상태 표시 (진행 중엔 남은 시간이 바뀔 때마다 호출, 끝나면 false로 호출 후 SetQi(0), Total이 0 이하면 시간 제한 없는 각성이라 게이지를 채우고 남은 초는 숨김) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetAwakening(bool bActive, float Remaining, float Total);

	/** 검기 개수 표시 (0~3) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetGems(int32 Count);

	/** 호리병 충전량 표시 (Fraction 0~1, 가득 차면 V 키 표시) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetPotion(float Fraction);

	/** V를 눌렀지만 마시지 못했을 때(쿨타임 · 경직 · 회피 등) 호리병이 좌우로 짧게 흔들림 */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void PlayPotionDenied();

	/** 스킬 쿨타임 표시 (SkillSlot 0은 Q, 1은 E, Remaining이 0이면 숨김) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetSkillCooldown(int32 SkillSlot, float Remaining, float Total);

	/** 레이더 적 위치 표시 (최대 16개, Offsets는 플레이어 기준 미터 좌표 X 오른쪽·Y 앞, Kinds 0 일반·1 정예·2 보스) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetRadarFoes(const TArray<FVector2D>& Offsets, const TArray<int32>& Kinds);

	/** 미니맵 방향 표시 (각도는 위쪽 기준 시계 방향, 마을은 ViewAngle 사용, NorthAngle은 북쪽 표시가 없어 쓰지 않음) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetMinimapHeading(float ViewAngle, float NorthAngle);

	/** 마을 지도 모드 전환 (MapCenter는 지도 안 플레이어 위치, UV 0~1) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetMinimapVillage(bool bVillage, FVector2D MapCenter);

	/** 구역 이름 표시 */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetZone(const FText& Name);

	/** 퀘스트 제목과 진행도 표시 */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetQuest(const FText& Title, const FText& Progress);

	/** 지금 띄운 퀘스트 제목 (일시정지 화면의 지금 상황 칸에 씀) */
	UFUNCTION(BlueprintPure, Category = "UI|HUD")
	FText GetQuestTitle() const;

	/** 지금 띄운 퀘스트 진행도 (끝에 붙인 거리는 뺌) */
	UFUNCTION(BlueprintPure, Category = "UI|HUD")
	FText GetQuestProgress() const;

	/** 퀘스트 목표까지 거리(m)를 진행 줄 끝에 붙임 (음수면 뺌) */
	void SetQuestDistance(int32 Meters);

	/** 보스 체력바 표시 (줄어들면 잔상이 따라 내려감) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetBoss(bool bVisible, const FText& Name, const FText& Phase, float Fraction);

	/** 획득 기록에 한 줄 추가 (최근 3줄 유지) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void PushLog(const FText& Line);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** 각성 흑백 전환 값을 담은 머티리얼 파라미터 컬렉션 (Awaken) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	TObjectPtr<UMaterialParameterCollection> UICollection;

	/** 검기 옥 켜짐 머티리얼 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	TObjectPtr<UMaterialInterface> GemOnMaterial;

	/** 검기 옥 꺼짐 머티리얼 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	TObjectPtr<UMaterialInterface> GemOffMaterial;

	/** 각성 중일 때 구슬 아래 문구 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	FText AwakeText;

	/** 각성 가능할 때 구슬 아래 문구 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	FText ReadyText;

	/** 각성 해금 전 구슬 아래 문구 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	FText LockedText;

	/** 각성 게이지 해금 레벨 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	int32 QiUnlockLevel = 10;

	/** E 슬롯 해금 전 아이콘 아래 문구 ({0} = 해금 레벨) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	FText ESkillLockedText;

	/** 레이더 표시 반경 (미터) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	float RadarRange = 30.f;

	// WBP_TGHUD 위젯 연결 (변수 이름과 위젯 이름이 같아야 함)

	// 체력·스태미나바
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> HPBar;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> STBar;

	// 각성 게이지 (태극 문양, 게이지, 게이지 끝 R 키, 검기 옥)
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Taeguk;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> QiGauge;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> KeyRGauge;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Gem1;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Gem2;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Gem3;

	// 태극 구슬 (구슬, 봉인 사슬, 사용 가능 빛, R 키)
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Orb;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> OrbChains;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> UltReady;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> KeyR;

	// 호리병과 V 키
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Gourd;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> KeyV;

	// Q·E 쿨타임 덮개
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> QCool;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> ECool;

	// 미니맵과 구역 이름 밑줄
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Minimap;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> ZoneLine;

	// 퀘스트 앞 표시와 왼쪽 위 글 뒤 안개 (글이 비면 숨김)
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> QuestMark;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> MistTL;

	// 체력 · 획득 기록 · 구슬 문구 뒤 받침
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> MistBC;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> MistLogs;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> MistR;

	// 보스 체력바 (뒤 안개, 바탕, 채움, 테두리, 단계 눈금)
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> MistBoss;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> BossBacking;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> BossFill;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> BossFrame;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> BossTick;

	// 각성 중 화면 위·아래 어둠 띠
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> FadeT;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> FadeB;

	/** 레이더 적 점을 담는 칸 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCanvasPanel> MinimapMarkers;

	// 구역 이름, 퀘스트, 보스 이름·단계 글자
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ZoneText;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> QuestTitle;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> QuestProgress;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BossName;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BossPhase;

	// 각성 남은 시간, 게이지 끝 R 글자
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GaugeSecs;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> KeyRGaugeText;

	// 체력 수치, 레벨 글자
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HPValue;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LvLabel;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LvValue;

	// 키 글자, 쿨타임 숫자, 구슬 아래 문구
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> KeyVText;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> KeyRText;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> QCoolText;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ECoolText;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> OrbText;

	// 획득 기록 (Log0이 최신)
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Log0;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Log1;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Log2;

private:
	/** 동적 머티리얼 · 레이더 점 · E 슬롯 봉인 표시 초기화 (처음 한 번만) */
	void EnsureInit();

	/** 구역 · 퀘스트 글이 비었는지에 따라 표시 · 밑줄 · 뒤 안개를 보이거나 숨김 */
	void RefreshQuestArea();

	/** 레벨·기·각성 상태를 게이지와 구슬 표시에 반영 */
	void ApplyQi();

	/** E 슬롯 봉인 표시 (구슬과 같은 사슬 + 「5레벨 해금」, WBP_TGHUD에 없어 코드로 만듦) */
	void ApplySkillLocks();
	UPROPERTY(Transient)
	TObjectPtr<UImage> EChains;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ELockText;

	/** 각성 여부에 따라 글자색 반전 */
	void ApplyTone(bool bAwakeTone);

	// Set 함수에서 값을 바꿀 동적 머티리얼
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MidHP;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MidST;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MidOrb;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MidUlt;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MidGauge;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MidTaeguk;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MidGourd;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MidQCool;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MidECool;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MidMinimap;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MidBoss;

	// 레이더 점 위젯과 각 점의 동적 머티리얼
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> MarkerPool;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MarkerMids;

	// 현재 HUD 상태 (초기화 여부, 기 가득 참, 각성 중, 시간 제한 있는 각성인지, 레벨, 기 비율)
	bool bInited = false;
	bool bQiFull = false;
	bool bAwake = false;
	bool bAwakeTimed = true;
	int32 CurLevel = 0;
	float QiFrac = 0.f;

	// 체력바 비율과 잔상 (잔상은 Hold초 동안 머문 뒤 줄어듦, 아래 Boss… 값도 같은 방식)
	float HPFrac = 0.f;
	float GhostFrac = 0.f;
	float GhostHold = 0.f;

	// 맞은 흔들림 남은 초와 세기
	float HurtShakeTime = 0.f;
	float HurtShakeStrength = 0.f;

	/** 호리병 「지금은 못 마심」 흔들림 남은 초 */
	float PotionDeniedTime = 0.f;

	// 퀘스트 진행 줄: 거리 없는 본문, 붙인 거리(m), 바뀌었을 때 번쩍임 남은 초 (진행 줄 · 새 퀘스트면 제목도)
	FText QuestProgressBase;
	int32 QuestMeters = -1;
	float QuestFlashTime = 0.f;
	float QuestTitleFlashTime = 0.f;
	bool bQuestAwakeTone = false;
	void UpdateQuestProgressText();

	float BossFrac = 0.f;
	float BossGhost = 0.f;
	float BossHold = 0.f;

	/** 기 가득 참 번쩍임 경과 시간 (음수면 꺼짐) */
	float BurstTime = -1.f;
};
