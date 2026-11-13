#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/TGSoundSubsystem.h"
#include "TGMenuWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UCheckBox;
class USlider;
class UTextBlock;
class UWidgetSwitcher;

/** 메뉴 위젯이 띄운 화면 */
UENUM(BlueprintType)
enum class ETGMenuScreen : uint8
{
	None,
	Pause,
	Death,
	Clear
};

/**
 * 일시정지 · 사망 · 클리어 화면
 * 일시정지: 게임 시간을 멈추고 흐린 배경 위에 왼쪽 세로 먹 줄, 가운데 메뉴, 오른쪽 판에 퀘스트 · 레벨(조작 안내 · 설정으로 바뀜)
 * 사망: 흑백 화면 가운데 먹 줄에 핏빛 '사망' (다크소울식, 팀 캐릭터가 부활하면 닫힘)
 * 클리어: 먹 줄에 '교주 토벌'과 붉은 낙관, 아래 종이 판에 한 판의 기록 (F 마을로 돌아가기)
 * 화면 구성은 이 클래스가 직접 만듦
 */
UCLASS()
class TAEGEUK_API UTGMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 일시정지 열기 (값은 오른쪽 판의 글: 퀘스트 · 레벨 순서) */
	UFUNCTION(BlueprintCallable, Category = "UI|Menu")
	void ShowPause(const TArray<FText>& StatusValues);

	/** 사망 화면 열기 */
	UFUNCTION(BlueprintCallable, Category = "UI|Menu")
	void ShowDeath();

	/** 클리어 화면 열기 (기록 칸 이름·값 순서대로) */
	UFUNCTION(BlueprintCallable, Category = "UI|Menu")
	void ShowClear(const TArray<FText>& StatLabels, const TArray<FText>& StatValues);

	/** 띄운 화면을 닫음 (일시정지면 게임을 다시 돌림) */
	UFUNCTION(BlueprintCallable, Category = "UI|Menu")
	void CloseScreen();

	/** 지금 띄운 화면 */
	UFUNCTION(BlueprintPure, Category = "UI|Menu")
	ETGMenuScreen GetScreen() const;

	/** 처음 화면으로 */
	UFUNCTION(BlueprintCallable, Category = "UI|Menu")
	void GoToTitle();

	/** 클리어 뒤 마을로 (기록 · 받은 장비 · 레벨은 그대로) */
	UFUNCTION(BlueprintCallable, Category = "UI|Menu")
	void GoToVillage();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** 처음 화면 레벨  */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Menu")
	FName TitleLevel;

	/** 클리어 뒤 돌아갈 마을 레벨 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Menu")
	FName VillageLevel = FName(TEXT("/Game/Taegeuk/Maps/L_VillageWorld"));

	/** 사망 화면 글자 ('사망') */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Menu")
	FText DeathTitle;

	/** 클리어 제목과 부제 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Menu")
	FText ClearTitle;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Menu")
	FText ClearSubtitle;

private:
	UFUNCTION()
	void HandleContinue();

	UFUNCTION()
	void HandleControls();

	UFUNCTION()
	void HandleSettings();

	UFUNCTION()
	void HandleTitle();

	UFUNCTION()
	void HandleVolumeChanged(float Value);

	UFUNCTION()
	void HandleDamageNumbersChanged(bool bIsChecked);

	/** 화면 구성 만들기 */
	void BuildTree();
	void BuildPause(UCanvasPanel* Canvas);
	void BuildDeath(UCanvasPanel* Canvas);
	void BuildClear(UCanvasPanel* Canvas);

	/** 한 화면만 보이게 하고 입력 방식 바꿈 */
	void SetScreen(ETGMenuScreen NewScreen);

	/** 사망·클리어 동안 게임 화면을 흑백으로 */
	void SetGrayScreen(bool bGray);

	/** 창 소리  */
	void PlayCue(ETGSoundCue Cue) const;

	ETGMenuScreen Screen = ETGMenuScreen::None;
	bool bTitleArmed = false;
	int32 HoveredIndex = INDEX_NONE;

	UPROPERTY()
	TObjectPtr<UWidget> PauseRoot;

	UPROPERTY()
	TObjectPtr<UWidget> DeathRoot;

	UPROPERTY()
	TObjectPtr<UWidget> ClearRoot;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> MenuButtons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> MenuTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> StatusValueTexts;

	UPROPERTY()
	TObjectPtr<UWidgetSwitcher> SidePanel;

	UPROPERTY()
	TObjectPtr<USlider> VolumeSlider;

	UPROPERTY()
	TObjectPtr<UTextBlock> VolumeValueText;

	UPROPERTY()
	TObjectPtr<UCheckBox> DamageNumbersCheck;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> ClearLabelTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> ClearValueTexts;
};
