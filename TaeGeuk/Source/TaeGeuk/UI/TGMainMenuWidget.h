#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/TGSoundSubsystem.h"
#include "TGMainMenuWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UCheckBox;
class UImage;
class USlider;
class UTextBlock;
class UTexture2D;

/**
 * 메인메뉴 (게임 시작 · 설정 · 게임 종료)
 * 배경 그림 위 왼쪽에 제목과 메뉴, 설정은 오른쪽 한지 판 (일시정지 설정과 같은 값)
 * 게임 시작은 프롤로그가 있으면 프롤로그, 없으면 바로 시작 레벨로
 */
UCLASS()
class TAEGEUK_API UTGMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 게임 시작 (기록을 비우고 프롤로그 또는 시작 레벨로) */
	UFUNCTION(BlueprintCallable, Category = "UI|MainMenu")
	void StartGame();

	/** 설정 판 열기 · 닫기 */
	UFUNCTION(BlueprintCallable, Category = "UI|MainMenu")
	void ToggleSettings();

	UFUNCTION(BlueprintPure, Category = "UI|MainMenu")
	bool IsSettingsOpen() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** 게임 시작 뒤 갈 레벨 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu")
	FName StartLevel = FName(TEXT("/Game/Taegeuk/Maps/L_VillageWorld"));

	/** 게임 시작 때 프롤로그를 보여 줄지 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu")
	bool bPlayPrologue = false;

	/** 띄울 프롤로그 (비우면 UTGPrologueWidget) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu")
	TSubclassOf<UUserWidget> PrologueWidgetClass;

	/** 배경 그림 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu")
	TSoftObjectPtr<UTexture2D> Background;

	/** 제목 '태극:' 둘레 먹빛 그림자 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu")
	bool bTitleInkShadow = true;

private:
	UFUNCTION()
	void HandleStart();

	UFUNCTION()
	void HandleSettings();

	UFUNCTION()
	void HandleQuit();

	UFUNCTION()
	void HandleVolumeChanged(float Value);

	UFUNCTION()
	void HandleDamageNumbersChanged(bool bIsChecked);

	void BuildTree();
	void PlayCue(ETGSoundCue Cue) const;

	/** 화면이 어두워진 뒤 프롤로그 또는 레벨로 */
	void FinishStart();

	float Elapsed = 0.f;
	float LeaveTime = -1.f;
	int32 HoveredIndex = INDEX_NONE;

	UPROPERTY()
	TObjectPtr<UImage> BackgroundImage;

	UPROPERTY()
	TObjectPtr<UBorder> Fade;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> MenuButtons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> MenuTexts;

	UPROPERTY()
	TObjectPtr<UWidget> SettingsPanel;

	UPROPERTY()
	TObjectPtr<USlider> VolumeSlider;

	UPROPERTY()
	TObjectPtr<UTextBlock> VolumeValueText;

	UPROPERTY()
	TObjectPtr<UCheckBox> DamageNumbersCheck;
};
