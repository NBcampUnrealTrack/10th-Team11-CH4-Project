#include "UI/TGVolumeSettingsWidget.h"
#include "UI/TGUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"

#define LOCTEXT_NAMESPACE "TGVolumeSettings"

void UTGVolumeSettingsWidget::Refresh()
{
	const UTGSessionSubsystem* Session = GetSession();
	for (int32 Index = 0; Index < Sliders.Num(); ++Index)
	{
		const float Value = Session ? Session->GetVolume(static_cast<ETGVolume>(Index)) : 1.f;
		Sliders[Index]->SetValue(Value);
		ValueTexts[Index]->SetText(FText::AsPercent(Value));
	}
}

void UTGVolumeSettingsWidget::SetVolume(ETGVolume Kind, float Volume)
{
	const int32 Index = static_cast<int32>(Kind);
	if (Sliders.IsValidIndex(Index))
	{
		Sliders[Index]->SetValue(Volume);
	}
	Apply(Kind, Volume);
}

TSharedRef<SWidget> UTGVolumeSettingsWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UTGVolumeSettingsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
}

void UTGVolumeSettingsWidget::HandleMasterChanged(float Value)
{
	Apply(ETGVolume::Master, Value);
}

void UTGVolumeSettingsWidget::HandleEffectsChanged(float Value)
{
	Apply(ETGVolume::Effects, Value);
}

void UTGVolumeSettingsWidget::HandleMusicChanged(float Value)
{
	Apply(ETGVolume::Music, Value);
}

void UTGVolumeSettingsWidget::HandleAmbienceChanged(float Value)
{
	Apply(ETGVolume::Ambience, Value);
}

void UTGVolumeSettingsWidget::Apply(ETGVolume Kind, float Value)
{
	const int32 Index = static_cast<int32>(Kind);
	if (ValueTexts.IsValidIndex(Index))
	{
		ValueTexts[Index]->SetText(FText::AsPercent(Value));
	}
	if (UTGSessionSubsystem* Session = GetSession())
	{
		Session->SetVolume(Kind, Value);
	}
}

UTGSessionSubsystem* UTGVolumeSettingsWidget::GetSession() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UTGSessionSubsystem>() : nullptr;
}

void UTGVolumeSettingsWidget::BuildTree()
{
	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Volume"));
	WidgetTree->RootWidget = Root;

	const FText Labels[] = {
		LOCTEXT("Master", "전체 소리"),
		LOCTEXT("Effects", "효과음"),
		LOCTEXT("Music", "배경음"),
		LOCTEXT("Ambience", "환경음")
	};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Labels); ++Index)
	{
		// 이름 · 슬라이더 · 퍼센트 한 줄
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		LabelBox->SetWidthOverride(120.f);
		LabelBox->SetContent(TGUI::Text(WidgetTree, 20, TGUI::Ink, Labels[Index]));
		Row->AddChildToHorizontalBox(LabelBox)->SetVerticalAlignment(VAlign_Center);

		USlider* Slider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
		Slider->SetSliderBarColor(TGUI::InkSoft);
		Slider->SetSliderHandleColor(TGUI::Ink);
		FSliderStyle SliderStyle = Slider->GetWidgetStyle();
		SliderStyle.BarThickness = 4.f;
		for (FSlateBrush* Thumb : { &SliderStyle.NormalThumbImage, &SliderStyle.HoveredThumbImage })
		{
			Thumb->ImageSize = FVector2D(10.f, 24.f);
		}
		Slider->SetWidgetStyle(SliderStyle);
		UHorizontalBoxSlot* SliderSlot = Row->AddChildToHorizontalBox(Slider);
		SliderSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		SliderSlot->SetVerticalAlignment(VAlign_Center);

		USizeBox* ValueBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ValueBox->SetWidthOverride(62.f);
		UTextBlock* Value = TGUI::Text(WidgetTree, 18, TGUI::InkSoft, FText::AsPercent(1.f), false, ETextJustify::Right);
		ValueBox->SetContent(Value);
		Row->AddChildToHorizontalBox(ValueBox)->SetVerticalAlignment(VAlign_Center);

		Root->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, Index == 0 ? 0.f : 6.f, 0.f, 0.f));
		Sliders.Add(Slider);
		ValueTexts.Add(Value);
	}
	Sliders[0]->OnValueChanged.AddDynamic(this, &UTGVolumeSettingsWidget::HandleMasterChanged);
	Sliders[1]->OnValueChanged.AddDynamic(this, &UTGVolumeSettingsWidget::HandleEffectsChanged);
	Sliders[2]->OnValueChanged.AddDynamic(this, &UTGVolumeSettingsWidget::HandleMusicChanged);
	Sliders[3]->OnValueChanged.AddDynamic(this, &UTGVolumeSettingsWidget::HandleAmbienceChanged);
}

#undef LOCTEXT_NAMESPACE
