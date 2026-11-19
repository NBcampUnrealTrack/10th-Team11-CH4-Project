#include "UI/TGDisplaySettingsWidget.h"
#include "UI/TGSoundSubsystem.h"
#include "UI/TGUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "TGDisplaySettings"

namespace TGDisplay
{
	// 해상도 옆에 적는 화면 비율
	FString AspectLabel(const FIntPoint& Resolution)
	{
		if (Resolution.Y <= 0)
		{
			return FString();
		}
		const float Aspect = static_cast<float>(Resolution.X) / Resolution.Y;
		const TPair<float, const TCHAR*> Known[] = {
			{ 16.f / 9.f, TEXT("16:9") }, { 16.f / 10.f, TEXT("16:10") }, { 4.f / 3.f, TEXT("4:3") }, { 5.f / 4.f, TEXT("5:4") },
			{ 21.f / 9.f, TEXT("21:9") }, { 64.f / 27.f, TEXT("21:9") }, { 43.f / 18.f, TEXT("21:9") }, { 32.f / 9.f, TEXT("32:9") },
		};
		for (const TPair<float, const TCHAR*>& Ratio : Known)
		{
			if (FMath::Abs(Aspect - Ratio.Key) < 0.02f)
			{
				return Ratio.Value;
			}
		}
		return FString();
	}

	FText ModeName(EWindowMode::Type Mode)
	{
		switch (Mode)
		{
		case EWindowMode::WindowedFullscreen:
			return LOCTEXT("Borderless", "테두리 없는 창");
		case EWindowMode::Windowed:
			return LOCTEXT("Windowed", "창 모드");
		default:
			return LOCTEXT("Fullscreen", "전체 화면");
		}
	}

	// 화살표로 넘기는 화면 모드 순서
	const EWindowMode::Type ModeOrder[] = { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };

	UGameUserSettings* Settings()
	{
		return GEngine ? GEngine->GetGameUserSettings() : nullptr;
	}

	// 지금 적용된 화면과 다른지 확인 (테두리 없는 창은 모니터 해상도를 따르니 모드만 봄)
	bool DiffersFromApplied(const FIntPoint& Resolution, EWindowMode::Type Mode)
	{
		const UGameUserSettings* Current = Settings();
		if (!Current)
		{
			return false;
		}
		if (Mode != Current->GetFullscreenMode())
		{
			return true;
		}
		return Mode != EWindowMode::WindowedFullscreen && Resolution != Current->GetScreenResolution();
	}
}

void UTGDisplaySettingsWidget::StepResolution(int32 Delta)
{
	if (Resolutions.Num() == 0 || WindowMode == EWindowMode::WindowedFullscreen || ConfirmLeft >= 0.f || IsLocked())
	{
		return;
	}
	// 이 모드에서 고를 수 없는 것은 건너뜀
	for (int32 Tries = 0; Tries < Resolutions.Num(); ++Tries)
	{
		ResolutionIndex = (ResolutionIndex + Delta + Resolutions.Num()) % Resolutions.Num();
		if (IsAllowed(Resolutions[ResolutionIndex]))
		{
			break;
		}
	}
	UpdateTexts();
}

void UTGDisplaySettingsWidget::StepWindowMode(int32 Delta)
{
	if (ConfirmLeft >= 0.f || IsLocked())
	{
		return;
	}
	int32 Index = 0;
	for (int32 Each = 0; Each < UE_ARRAY_COUNT(TGDisplay::ModeOrder); ++Each)
	{
		if (TGDisplay::ModeOrder[Each] == WindowMode)
		{
			Index = Each;
		}
	}
	const int32 Count = UE_ARRAY_COUNT(TGDisplay::ModeOrder);
	WindowMode = TGDisplay::ModeOrder[(Index + Delta + Count) % Count];
	// 창 모드로 바꿨는데 모니터보다 커서 고를 수 없으면 들어가는 가장 큰 해상도로 바꿈
	if (Resolutions.IsValidIndex(ResolutionIndex) && !IsAllowed(Resolutions[ResolutionIndex]))
	{
		for (int32 Each = 0; Each < Resolutions.Num(); ++Each)
		{
			if (IsAllowed(Resolutions[Each]))
			{
				ResolutionIndex = Each;
				break;
			}
		}
	}
	UpdateTexts();
}

void UTGDisplaySettingsWidget::Apply()
{
	UGameUserSettings* Settings = TGDisplay::Settings();
	if (!Settings || ConfirmLeft >= 0.f || IsLocked())
	{
		return;
	}
	const FIntPoint Resolution = GetSelectedResolution();
	if (!TGDisplay::DiffersFromApplied(Resolution, WindowMode))
	{
		return;
	}
	PrevResolution = Settings->GetScreenResolution();
	PrevWindowMode = Settings->GetFullscreenMode();
	Settings->SetFullscreenMode(WindowMode);
	Settings->SetScreenResolution(Resolution);
	Settings->ApplyResolutionSettings(false);
	Settings->SaveSettings();

	// 메뉴를 닫거나 게임이 멈춰 있어도 시간이 가도록 엔진 시계로 셈
	ConfirmLeft = ConfirmSeconds;
	ConfirmTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UTGDisplaySettingsWidget::TickConfirm));
	UpdateTexts();
}

void UTGDisplaySettingsWidget::Keep()
{
	if (ConfirmLeft < 0.f)
	{
		return;
	}
	StopConfirm();
	if (UGameUserSettings* Settings = TGDisplay::Settings())
	{
		Settings->ConfirmVideoMode();
		Settings->SaveSettings();
	}
	UpdateTexts();
}

void UTGDisplaySettingsWidget::Revert()
{
	if (ConfirmLeft < 0.f)
	{
		return;
	}
	StopConfirm();
	if (UGameUserSettings* Settings = TGDisplay::Settings())
	{
		Settings->SetFullscreenMode(PrevWindowMode);
		Settings->SetScreenResolution(PrevResolution);
		Settings->ApplyResolutionSettings(false);
		Settings->SaveSettings();
	}
	Refresh();
}

FString UTGDisplaySettingsWidget::GetStateText() const
{
	const FIntPoint Resolution = GetSelectedResolution();
	const UGameUserSettings* Settings = TGDisplay::Settings();
	const FIntPoint Applied = Settings ? Settings->GetScreenResolution() : FIntPoint::ZeroValue;
	return FString::Printf(TEXT("고름 %dx%d %s | 적용 %dx%d %s | 유지 대기 %.1f | 목록 %d"),
		Resolution.X, Resolution.Y, *TGDisplay::ModeName(WindowMode).ToString(),
		Applied.X, Applied.Y, Settings ? *TGDisplay::ModeName(Settings->GetFullscreenMode()).ToString() : TEXT("-"),
		ConfirmLeft, Resolutions.Num());
}

void UTGDisplaySettingsWidget::Refresh()
{
	BuildResolutions();
	if (const UGameUserSettings* Settings = TGDisplay::Settings())
	{
		WindowMode = Settings->GetFullscreenMode();
		ResolutionIndex = FMath::Max(0, Resolutions.IndexOfByKey(Settings->GetScreenResolution()));
	}
	// 지금 값이 이 모드에서 고를 수 없는 것이면 들어가는 가장 큰 해상도로 바꿈
	if (Resolutions.IsValidIndex(ResolutionIndex) && !IsAllowed(Resolutions[ResolutionIndex]))
	{
		ResolutionIndex = FMath::Max(0, Resolutions.IndexOfByPredicate([this](const FIntPoint& Each) { return IsAllowed(Each); }));
	}
	UpdateTexts();
}

TSharedRef<SWidget> UTGDisplaySettingsWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGDisplaySettingsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
}

void UTGDisplaySettingsWidget::NativeDestruct()
{
	// 유지를 누르기 전에 화면을 떠나면 이전 화면으로 되돌림
	Revert();
	StopConfirm();
	Super::NativeDestruct();
}

void UTGDisplaySettingsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (ConfirmLeft >= 0.f && ConfirmText)
	{
		ConfirmText->SetText(FText::Format(LOCTEXT("ConfirmLeft", "이 화면을 유지할까요?  {0}초 뒤 되돌림"), FText::AsNumber(FMath::CeilToInt(ConfirmLeft))));
	}
}

void UTGDisplaySettingsWidget::HandleResolutionPrev()
{
	PlaySelect();
	StepResolution(-1);
}

void UTGDisplaySettingsWidget::HandleResolutionNext()
{
	PlaySelect();
	StepResolution(1);
}

void UTGDisplaySettingsWidget::HandleModePrev()
{
	PlaySelect();
	StepWindowMode(-1);
}

void UTGDisplaySettingsWidget::HandleModeNext()
{
	PlaySelect();
	StepWindowMode(1);
}

void UTGDisplaySettingsWidget::HandleApply()
{
	PlaySelect();
	Apply();
}

void UTGDisplaySettingsWidget::HandleKeep()
{
	PlaySelect();
	Keep();
}

void UTGDisplaySettingsWidget::HandleRevert()
{
	PlaySelect();
	Revert();
}

void UTGDisplaySettingsWidget::BuildTree()
{
	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Display"));
	WidgetTree->RootWidget = Root;

	auto MakeArrow = [this](const TCHAR* Glyph, const FName Name)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		Button->SetStyle(TGUI::ClearButtonStyle(Button->GetStyle()));
		Button->SetContent(TGUI::Text(WidgetTree, 22, TGUI::Ink, FText::FromString(Glyph), false, ETextJustify::Center));
		return Button;
	};
	// 이름 · ‹ 값 › 한 줄
	auto MakeRow = [&](const FText& Label, TObjectPtr<UTextBlock>& OutValue, UButton*& OutPrev, UButton*& OutNext, const FName Prefix) -> UHorizontalBox*
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(TGUI::Text(WidgetTree, 20, TGUI::Ink, Label));
		LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		UHorizontalBox* Arrows = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		OutPrev = MakeArrow(TEXT("<"), FName(*(Prefix.ToString() + TEXT("Prev"))));
		OutNext = MakeArrow(TEXT(">"), FName(*(Prefix.ToString() + TEXT("Next"))));
		Arrows->AddChildToHorizontalBox(OutPrev)->SetVerticalAlignment(VAlign_Center);
		USizeBox* ValueSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ValueSize->SetWidthOverride(250.f);
		OutValue = TGUI::Text(WidgetTree, 19, TGUI::Ink, FText::GetEmpty(), false, ETextJustify::Center);
		ValueSize->SetContent(OutValue);
		Arrows->AddChildToHorizontalBox(ValueSize)->SetVerticalAlignment(VAlign_Center);
		Arrows->AddChildToHorizontalBox(OutNext)->SetVerticalAlignment(VAlign_Center);
		Row->AddChildToHorizontalBox(Arrows)->SetVerticalAlignment(VAlign_Center);
		return Row;
	};

	UButton* ResPrev = nullptr;
	UButton* ResNext = nullptr;
	UHorizontalBox* ResRow = MakeRow(LOCTEXT("Resolution", "해상도"), ResolutionText, ResPrev, ResNext, TEXT("Resolution"));
	ResolutionArrows = ResRow->GetChildAt(1);
	ResPrev->OnClicked.AddDynamic(this, &UTGDisplaySettingsWidget::HandleResolutionPrev);
	ResNext->OnClicked.AddDynamic(this, &UTGDisplaySettingsWidget::HandleResolutionNext);
	Root->AddChildToVerticalBox(ResRow);

	UButton* ModePrev = nullptr;
	UButton* ModeNext = nullptr;
	UHorizontalBox* ModeRow = MakeRow(LOCTEXT("WindowMode", "화면 모드"), ModeText, ModePrev, ModeNext, TEXT("Mode"));
	ModeArrows = ModeRow->GetChildAt(1);
	ModePrev->OnClicked.AddDynamic(this, &UTGDisplaySettingsWidget::HandleModePrev);
	ModeNext->OnClicked.AddDynamic(this, &UTGDisplaySettingsWidget::HandleModeNext);
	Root->AddChildToVerticalBox(ModeRow)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

	// 적용 (먹 알약, 바꾼 것이 없으면 테두리만)
	ApplyButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ApplyDisplay"));
	ApplyButton->SetStyle(TGUI::ClearButtonStyle(ApplyButton->GetStyle()));
	ApplyFrame = TGUI::Frame(WidgetTree, TGUI::PillBrush(true), FMargin(26.f, 5.f));
	ApplyLabel = TGUI::Text(WidgetTree, 17, TGUI::Paper, LOCTEXT("Apply", "적용"), false, ETextJustify::Center);
	ApplyFrame->SetContent(ApplyLabel);
	TGUI::ButtonContent(ApplyButton, ApplyFrame);
	ApplyButton->OnClicked.AddDynamic(this, &UTGDisplaySettingsWidget::HandleApply);
	UVerticalBoxSlot* ApplySlot = Root->AddChildToVerticalBox(ApplyButton);
	ApplySlot->SetHorizontalAlignment(HAlign_Right);
	ApplySlot->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));

	// 유지 · 되돌리기 (적용한 뒤 적용 버튼 자리에, 남은 초 아래 줄)
	UVerticalBox* Confirm = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DisplayConfirm"));
	ConfirmRow = Confirm;
	ConfirmText = TGUI::Text(WidgetTree, 16, TGUI::RedText, FText::GetEmpty(), false, ETextJustify::Right);
	Confirm->AddChildToVerticalBox(ConfirmText)->SetHorizontalAlignment(HAlign_Right);
	UHorizontalBox* ConfirmButtons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UVerticalBoxSlot* ButtonsSlot = Confirm->AddChildToVerticalBox(ConfirmButtons);
	ButtonsSlot->SetHorizontalAlignment(HAlign_Right);
	ButtonsSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	auto MakePill = [this](const FText& Label, bool bFilled, const FName Name)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		Button->SetStyle(TGUI::ClearButtonStyle(Button->GetStyle()));
		UBorder* Frame = TGUI::Frame(WidgetTree, bFilled ? TGUI::PillBrush(true) : TGUI::OutlineBrush(14.f), FMargin(16.f, 4.f));
		Frame->SetContent(TGUI::Text(WidgetTree, 16, bFilled ? TGUI::Paper : TGUI::Ink, Label, false, ETextJustify::Center));
		TGUI::ButtonContent(Button, Frame);
		return Button;
	};
	UButton* KeepButton = MakePill(LOCTEXT("Keep", "유지"), true, TEXT("KeepDisplay"));
	KeepButton->OnClicked.AddDynamic(this, &UTGDisplaySettingsWidget::HandleKeep);
	ConfirmButtons->AddChildToHorizontalBox(KeepButton);
	UButton* RevertButton = MakePill(LOCTEXT("RevertDisplay", "되돌리기"), false, TEXT("RevertDisplay"));
	RevertButton->OnClicked.AddDynamic(this, &UTGDisplaySettingsWidget::HandleRevert);
	ConfirmButtons->AddChildToHorizontalBox(RevertButton)->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	Root->AddChildToVerticalBox(Confirm)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));

	// 잠겼을 때 (에디터 플레이) 적용 버튼 자리에 이유
	NoteText = TGUI::Text(WidgetTree, 16, TGUI::InkSoft,
		LOCTEXT("EditorLocked", "에디터 플레이에서는 화면 크기가 바뀌지 않습니다.\n독립형 게임 · 실행 파일에서 바꿀 수 있어요."), false, ETextJustify::Right);
	UVerticalBoxSlot* NoteSlot = Root->AddChildToVerticalBox(NoteText);
	NoteSlot->SetHorizontalAlignment(HAlign_Right);
	NoteSlot->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
}

void UTGDisplaySettingsWidget::BuildResolutions()
{
	Resolutions.Reset();
	TArray<FIntPoint> Supported;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Supported);
	for (const FIntPoint& Resolution : Supported)
	{
		if (Resolution.X >= MinResolution.X && Resolution.Y >= MinResolution.Y)
		{
			Resolutions.AddUnique(Resolution);
		}
	}
	// 지금 해상도와 모니터 해상도는 목록에 없어도 넣음 (창 크기를 직접 바꾼 경우 등)
	if (const UGameUserSettings* Settings = TGDisplay::Settings())
	{
		Resolutions.AddUnique(Settings->GetScreenResolution());
		Resolutions.AddUnique(Settings->GetDesktopResolution());
	}
	// 모니터보다 큰 해상도(DSR 같은 가상 해상도, 전에 저장된 값)는 화면이 잘리므로 목록에서 뺌
	const UGameUserSettings* Current = TGDisplay::Settings();
	const FIntPoint Desktop = Current ? Current->GetDesktopResolution() : FIntPoint::ZeroValue;
	Resolutions.RemoveAll([&Desktop](const FIntPoint& Resolution)
	{
		return Resolution.X <= 0 || Resolution.Y <= 0 || (Desktop.X > 0 && (Resolution.X > Desktop.X || Resolution.Y > Desktop.Y));
	});
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B)
	{
		const int64 AreaA = static_cast<int64>(A.X) * A.Y;
		const int64 AreaB = static_cast<int64>(B.X) * B.Y;
		return AreaA != AreaB ? AreaA > AreaB : A.X > B.X;
	});
}

void UTGDisplaySettingsWidget::UpdateTexts()
{
	if (!ResolutionText || !ModeText)
	{
		return;
	}
	const FIntPoint Resolution = GetSelectedResolution();
	const FString Aspect = TGDisplay::AspectLabel(Resolution);
	ResolutionText->SetText(FText::FromString(Aspect.IsEmpty()
		? FString::Printf(TEXT("%d × %d"), Resolution.X, Resolution.Y)
		: FString::Printf(TEXT("%d × %d  %s"), Resolution.X, Resolution.Y, *Aspect)));
	ModeText->SetText(TGDisplay::ModeName(WindowMode));

	// 테두리 없는 창은 모니터 해상도로만, 에디터 플레이는 둘 다 잠금
	const bool bLocked = IsLocked();
	const bool bResolutionFixed = WindowMode == EWindowMode::WindowedFullscreen || bLocked;
	if (ResolutionArrows)
	{
		ResolutionArrows->SetIsEnabled(!bResolutionFixed && ConfirmLeft < 0.f);
		ResolutionArrows->SetRenderOpacity(bResolutionFixed ? 0.45f : 1.f);
	}
	if (ModeArrows)
	{
		ModeArrows->SetIsEnabled(!bLocked && ConfirmLeft < 0.f);
		ModeArrows->SetRenderOpacity(bLocked ? 0.45f : 1.f);
	}
	if (NoteText)
	{
		NoteText->SetVisibility(bLocked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	const bool bChanged = TGDisplay::DiffersFromApplied(Resolution, WindowMode);
	const bool bWaiting = ConfirmLeft >= 0.f;
	if (ApplyButton)
	{
		ApplyButton->SetIsEnabled(bChanged && !bWaiting && !bLocked);
		ApplyButton->SetRenderOpacity(bChanged ? 1.f : 0.45f);
		ApplyButton->SetVisibility(bWaiting || bLocked ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	if (ApplyFrame && ApplyLabel)
	{
		ApplyFrame->SetBrush(TGUI::PillBrush(bChanged));
		ApplyLabel->SetColorAndOpacity(FSlateColor(bChanged ? TGUI::Paper : TGUI::Ink));
	}
	if (ConfirmRow)
	{
		ConfirmRow->SetVisibility(bWaiting ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void UTGDisplaySettingsWidget::PlaySelect() const
{
	if (const UWorld* World = GetWorld())
	{
		if (UTGSoundSubsystem* Sound = World->GetSubsystem<UTGSoundSubsystem>())
		{
			Sound->PlayCue(ETGSoundCue::Select);
		}
	}
}

bool UTGDisplaySettingsWidget::TickConfirm(float DeltaTime)
{
	ConfirmLeft -= DeltaTime;
	if (ConfirmLeft <= 0.f)
	{
		ConfirmLeft = 0.f;
		Revert();
		return false;
	}
	return true;
}

void UTGDisplaySettingsWidget::StopConfirm()
{
	if (ConfirmTicker.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(ConfirmTicker);
		ConfirmTicker.Reset();
	}
	ConfirmLeft = -1.f;
}

bool UTGDisplaySettingsWidget::IsAllowed(const FIntPoint& Resolution) const
{
	const UGameUserSettings* Settings = TGDisplay::Settings();
	const FIntPoint Desktop = Settings ? Settings->GetDesktopResolution() : Resolution;
	if (WindowMode == EWindowMode::Windowed)
	{
		return Resolution.X < Desktop.X && Resolution.Y < Desktop.Y;
	}
	return Resolution.X <= Desktop.X && Resolution.Y <= Desktop.Y;
}

bool UTGDisplaySettingsWidget::IsLocked() const
{
	const UWorld* World = GetWorld();
	return World && World->IsPlayInEditor();
}

FIntPoint UTGDisplaySettingsWidget::GetSelectedResolution() const
{
	const UGameUserSettings* Settings = TGDisplay::Settings();
	if (WindowMode == EWindowMode::WindowedFullscreen && Settings)
	{
		return Settings->GetDesktopResolution();
	}
	return Resolutions.IsValidIndex(ResolutionIndex) ? Resolutions[ResolutionIndex] : (Settings ? Settings->GetScreenResolution() : FIntPoint(1920, 1080));
}

#undef LOCTEXT_NAMESPACE
