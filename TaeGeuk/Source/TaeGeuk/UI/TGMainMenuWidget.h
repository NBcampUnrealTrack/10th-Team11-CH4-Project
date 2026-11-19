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
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTGCreditsWidget;
class USlider;
class UTGVolumeSettingsWidget;
class UTextBlock;
class UTexture2D;

/**
 * 메인메뉴 (게임 시작 · 설정 · 제작진 · 게임 종료)
 * 배경 그림 위 왼쪽에 제목과 메뉴, 설정은 오른쪽 한지 판 (일시정지 설정과 같은 값)
 * 게임 시작은 프롤로그를 켜 두면 프롤로그, 아니면 바로 시작 레벨로 넘어감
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

	/** 게임 시작 때 프롤로그를 보여 줄지 여부 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu")
	bool bPlayPrologue = false;

	/** 띄울 프롤로그 (비우면 UTGPrologueWidget) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu")
	TSubclassOf<UUserWidget> PrologueWidgetClass;

	/** 배경 그림 (비우면 T_menu_keyart) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu")
	TSoftObjectPtr<UTexture2D> Background;

	/** 제목 뒤에 부드러운 먹 그늘을 깔지 여부 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu")
	bool bTitleInkShadow = true;

	// 제목 배치 · 연출: WBP_TGMainMenu 기본값에서 고치면 빌드 없이 바뀜. 자리는 1920 x 1080 기준

	/** 먹 원 · 「태극」 가운데 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	FVector2D TitleCenter = FVector2D(420.f, 262.f);

	/** 먹 원 너비 (높이는 그림 비율대로) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	float EnsoWidth = 450.f;

	/** 「태극」 너비 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	float TaegeukWidth = 310.f;

	/** 「수묵화」와 뒤 붓 띠 가운데 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	FVector2D SumukhwaCenter = FVector2D(420.f, 548.f);

	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	float SumukhwaWidth = 220.f;

	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	float SwashWidth = 396.f;

	/** 낙관 가운데 · 너비 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	FVector2D SealCenter = FVector2D(592.f, 402.f);

	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	float SealWidth = 76.f;

	/** 꽃가지 왼쪽 위 자리 · 너비 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	FVector2D BranchPosition = FVector2D(-70.f, -48.f);

	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	float BranchWidth = 860.f;

	/** 꽃가지 흔들림 세기 (0 = 멈춤) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	float BranchSway = 1.f;

	/** 먹 원 색 (글씨보다 한 톤 낮게) · 꽃가지 먹 색 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	FLinearColor EnsoTint = FLinearColor(0.88f, 0.855f, 0.80f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	FLinearColor BranchInkTint = FLinearColor(0.74f, 0.72f, 0.68f, 0.82f);

	/** 메뉴 첫 줄 위치 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title")
	float MenuTop = 640.f;

	/** 꽃가지 먹이 나타나는 때 (X = 시작 초, Y = 걸리는 초, 아래 시간 값도 같은 형식) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title|Timing")
	FVector2D BranchTime = FVector2D(0.15f, 1.6f);

	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title|Timing")
	FVector2D PetalTime = FVector2D(0.7f, 1.4f);

	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title|Timing")
	FVector2D EnsoTime = FVector2D(0.45f, 1.05f);

	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title|Timing")
	FVector2D TaegeukTime = FVector2D(0.95f, 0.9f);

	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title|Timing")
	FVector2D SwashTime = FVector2D(1.4f, 0.5f);

	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title|Timing")
	FVector2D SumukhwaTime = FVector2D(1.6f, 0.6f);

	/** 낙관이 크게 떠 있다가 찍히는 때 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu|Title|Timing")
	FVector2D SealTime = FVector2D(2.1f, 0.3f);

private:
	UFUNCTION()
	void HandleStart();

	UFUNCTION()
	void HandleSettings();

	UFUNCTION()
	void HandleQuit();

	/** 제작진 버튼: 올라가는 크레딧을 띄움 */
	UFUNCTION()
	void HandleCredits();

	/** 설정 판 오른쪽 위 닫기 */
	UFUNCTION()
	void HandleSettingsClose();

	void HandleCreditsClosed();

	UFUNCTION()
	void HandleDamageNumbersChanged(bool bIsChecked);

	void BuildTree();
	void PlayCue(ETGSoundCue Cue) const;

	/**
	 * 제목 먹 그림 한 장 (M_UI_TitleInk로 칠하고 Start초부터 Seconds 동안 나타남)
	 * Mode 0 = Dir 쪽으로 쓰듯 번지며 나타남, 1 = 원을 긋듯 나타남. 높이는 Width에 맞춰 그림 비율대로 정함
	 */
	UImage* AddTitleInk(UCanvasPanel* Root, UMaterialInterface* Base, const TCHAR* TexturePath, const FLinearColor& Tint, bool bTextureColor,
		const FVector2D& Position, const FVector2D& Alignment, float Width, float Mode, const FVector2D& Dir, float Sway, float Start, float Seconds);

	/** 지난 시간에 맞춰 제목 그림이 나타나는 정도와 낙관 크기를 갱신 */
	void TickTitle();

	/** 프롤로그를 띄우거나 시작 레벨로 넘어감 (프롤로그는 화면이 어두워진 뒤) */
	void FinishStart();

	float Elapsed = 0.f;
	float LeaveTime = -1.f;
	int32 HoveredIndex = INDEX_NONE;

	UPROPERTY()
	TObjectPtr<UImage> BackgroundImage;

	/** 제목 먹 그림 머티리얼과 나타나는 때 (같은 순서) */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> TitleMaterials;
	TArray<FVector2D> TitleTimes;

	/** 낙관 (마지막에 찍힘) */
	UPROPERTY()
	TObjectPtr<UImage> TitleSeal;

	/** 배경 움직임 (안개 흐름 · 화로 불빛 · 가장자리 먹, M_UI_MenuBG) */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BackgroundMaterial;

	UPROPERTY()
	TObjectPtr<UTGCreditsWidget> CreditsWidget;

	UPROPERTY()
	TObjectPtr<UBorder> Fade;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> MenuButtons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> MenuTexts;

	UPROPERTY()
	TObjectPtr<UWidget> SettingsPanel;

	UPROPERTY()
	TObjectPtr<UTGVolumeSettingsWidget> VolumeSettings;

	UPROPERTY()
	TObjectPtr<UCheckBox> DamageNumbersCheck;
};
