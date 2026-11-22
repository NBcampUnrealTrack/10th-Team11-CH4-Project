#include "UI/TGHUDWidget.h"
#include "UI/TGUIStyle.h"
#include "TGGameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "TGHUDWidget"

// 이 파일 전용 도우미 함수
namespace TGHUD
{
	// 16진 색 코드를 선형 색으로 바꿈
	FLinearColor Hex(const TCHAR* Code, float Alpha = 1.f)
	{
		FLinearColor Color(FColor::FromHex(Code));
		Color.A = Alpha;
		return Color;
	}

	// 평소 글자색 (InkHex는 주 글자, Ink2Hex는 보조 글자)
	const TCHAR* InkHex = TEXT("15120F");
	const TCHAR* Ink2Hex = TEXT("3B352D");

	// 각성 중 글자의 어두운 테두리색
	FLinearColor EdgeDark()
	{
		return Hex(TEXT("000000"), 0.4f);
	}

	// 각성 중 글자 그림자색
	FLinearColor ShadowDark()
	{
		return Hex(TEXT("000000"), 0.4f);
	}

	// 평소 글자색: 한지색 주 글자 · 보조 글자, 먹 테두리 · 그림자와 함께 씀
	const TCHAR* PaperHex = TEXT("F1EADB");
	const TCHAR* Paper2Hex = TEXT("D6CBB4");

	// 평소 체력 · 스태미나 막대색: 옅은 먹
	const TCHAR* LightInkHex = TEXT("8C867C");

	FLinearColor EdgeInk()
	{
		return Hex(TEXT("0B0907"), 0.85f);
	}

	FLinearColor ShadowInk()
	{
		return Hex(TEXT("000000"), 0.55f);
	}

	// 글자 뒤 받침의 먹 번짐 진하기, 각성 중엔 숨음
	constexpr float MistInkOpacity = 0.4f;

	void Show(UWidget* Widget, bool bShow)
	{
		if (Widget)
		{
			Widget->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}

	void SetParam(UMaterialInstanceDynamic* Mid, FName Name, float Value)
	{
		if (Mid)
		{
			Mid->SetScalarParameterValue(Name, Value);
		}
	}

	// 글자색과 테두리색·두께, 그림자색 변경
	void Tone(UTextBlock* Text, const FLinearColor& Fill, const FLinearColor& Edge, int32 OutlineSize, const FLinearColor& Shadow = FLinearColor::Transparent)
	{
		if (!Text)
		{
			return;
		}
		Text->SetColorAndOpacity(FSlateColor(Fill));
		FSlateFontInfo Font = Text->GetFont();
		Font.OutlineSettings.OutlineSize = OutlineSize;
		Font.OutlineSettings.OutlineColor = Edge;
		Text->SetFont(Font);
		Text->SetShadowOffset(FVector2D(1.5f, 2.f));
		Text->SetShadowColorAndOpacity(Shadow);
	}

	FText OneDecimal(float Value)
	{
		FNumberFormattingOptions Options;
		Options.SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(1);
		return FText::AsNumber(Value, &Options);
	}

	// 잔상 감소 (Hold 시간만큼 머문 뒤 Speed 속도로 현재 값까지 줄어듦)
	void TickGhost(float& Ghost, float& Hold, float Target, float Speed, UMaterialInstanceDynamic* Mid, float DeltaTime)
	{
		if (Ghost <= Target)
		{
			return;
		}
		if (Hold > 0.f)
		{
			Hold -= DeltaTime;
		}
		else
		{
			Ghost = FMath::Max(Target, Ghost - Speed * DeltaTime);
		}
		SetParam(Mid, TEXT("Ghost"), Ghost);
	}
}

UTGHUDWidget::UTGHUDWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 기본 머티리얼과 구슬 아래 문구 지정
	static ConstructorHelpers::FObjectFinder<UMaterialParameterCollection> 
		CollectionFinder(TEXT("/Game/Taegeuk/UI/Materials/MPC_UI.MPC_UI"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> 
		GemOnFinder(TEXT("/Game/Taegeuk/UI/Materials/Instances/MI_UI_GemOn.MI_UI_GemOn"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> 
		GemOffFinder(TEXT("/Game/Taegeuk/UI/Materials/Instances/MI_UI_GemOff.MI_UI_GemOff"));
	UICollection = CollectionFinder.Object;
	GemOnMaterial = GemOnFinder.Object;
	GemOffMaterial = GemOffFinder.Object;

	AwakeText = LOCTEXT("OrbAwake", "각성 중");
	ReadyText = LOCTEXT("OrbReady", "각성");
	LockedText = LOCTEXT("OrbLocked", "10레벨 해금");
	ESkillLockedText = LOCTEXT("ELocked", "{0}레벨 해금");
}

void UTGHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	EnsureInit();

	// 위젯 편집용 예시 글자 비우기
	Log0->SetText(FText::GetEmpty());
	Log1->SetText(FText::GetEmpty());
	Log2->SetText(FText::GetEmpty());
	// 기록이 없으면 받침도 숨김
	TGHUD::Show(MistLogs, false);
	SetSkillCooldown(0, 0.f, 1.f);
	SetSkillCooldown(1, 0.f, 1.f);
}

void UTGHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!bInited)
	{
		return;
	}

	// 체력바 잔상 감소
	TGHUD::TickGhost(GhostFrac, GhostHold, HPFrac, 0.5f, MidHP, InDeltaTime);

	// 맞으면 체력바와 수치가 잠깐 흔들리다 제자리로 돌아옴 (폭은 세기에 따라 2~7에서 0.32초 동안 줄어듦, 세로는 절반)
	if (HurtShakeTime > 0.f)
	{
		HurtShakeTime = FMath::Max(HurtShakeTime - InDeltaTime, 0.f);
		const float Amount = (2.f + 5.f * HurtShakeStrength) * (HurtShakeTime / 0.32f);
		const FVector2D Offset = HurtShakeTime > 0.f ? FVector2D(FMath::FRandRange(-Amount, Amount), FMath::FRandRange(-Amount, Amount) * 0.5f) : FVector2D::ZeroVector;
		HPBar->SetRenderTranslation(Offset);
		HPValue->SetRenderTranslation(Offset);
	}

	// 호리병을 못 마셨을 때 고개 젓듯 좌우로 세 번(8.3Hz로 0.36초) 짧게 흔들리다 제자리로 돌아옴
	if (PotionDeniedTime > 0.f)
	{
		PotionDeniedTime = FMath::Max(PotionDeniedTime - InDeltaTime, 0.f);
		const float Elapsed = 0.36f - PotionDeniedTime;
		const float Amount = 7.f * (PotionDeniedTime / 0.36f);
		const FVector2D Offset(PotionDeniedTime > 0.f ? FMath::Sin(Elapsed * 2.f * PI * 8.3f) * Amount : 0.f, 0.f);
		Gourd->SetRenderTranslation(Offset);
		KeyV->SetRenderTranslation(Offset);
		KeyVText->SetRenderTranslation(Offset);
	}
	// 보스 체력바 잔상 감소
	TGHUD::TickGhost(BossGhost, BossHold, BossFrac, 0.35f, MidBoss, InDeltaTime);

	// 퀘스트가 바뀌면 진행 줄(새 퀘스트면 제목도)이 핏빛으로 잠깐 커졌다가 먹색으로 돌아옴
	auto TickQuestFlash = [this, InDeltaTime](UTextBlock* Text, float& Time, float Seconds)
	{
		if (!Text || Time <= 0.f)
		{
			return;
		}
		Time = FMath::Max(Time - InDeltaTime, 0.f);
		const float Amount = FMath::Square(Time / Seconds);
		const FLinearColor Base = bQuestAwakeTone ? FLinearColor::White : TGHUD::Hex(TGHUD::PaperHex);
		Text->SetColorAndOpacity(FSlateColor(FMath::Lerp(Base, FLinearColor(0.659f, 0.196f, 0.165f), Amount)));
		Text->SetRenderTransformPivot(FVector2D(0.f, 0.5f));
		Text->SetRenderScale(FVector2D(1.f + 0.14f * Amount));
	};
	TickQuestFlash(QuestProgress, QuestFlashTime, 0.9f);
	TickQuestFlash(QuestTitle, QuestTitleFlashTime, 1.2f);

	// 기 가득 참 번쩍임
	if (BurstTime >= 0.f)
	{
		BurstTime += InDeltaTime;
		if (BurstTime >= 0.5f)
		{
			BurstTime = -1.f;
			TGHUD::SetParam(MidUlt, TEXT("Burst"), -1.f);
		}
		else
		{
			TGHUD::SetParam(MidUlt, TEXT("Burst"), BurstTime / 0.5f);
		}
	}
}

void UTGHUDWidget::EnsureInit()
{
	if (bInited)
	{
		return;
	}
	bInited = true;

	MidHP = HPBar->GetDynamicMaterial();
	MidST = STBar->GetDynamicMaterial();
	MidOrb = Orb->GetDynamicMaterial();
	MidUlt = UltReady->GetDynamicMaterial();
	MidGauge = QiGauge->GetDynamicMaterial();
	MidTaeguk = Taeguk->GetDynamicMaterial();
	MidGourd = Gourd->GetDynamicMaterial();
	MidQCool = QCool->GetDynamicMaterial();
	MidECool = ECool->GetDynamicMaterial();
	MidMinimap = Minimap->GetDynamicMaterial();
	MidBoss = BossFill->GetDynamicMaterial();

	// 체력 · 스태미나 막대는 어두운 바닥에서도 깎인 부분이 보이게 평소엔 옅은 먹으로 칠하고, 각성 때는 머티리얼의 흰색을 씀
	// 머티리얼이 sRGB 값으로 계산하므로 선형으로 바꾸지 않은 값을 넣음
	for (UMaterialInstanceDynamic* Mid : { MidHP.Get(), MidST.Get() })
	{
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("ColorNormal"), FColor::FromHex(TGHUD::LightInkHex).ReinterpretAsLinear());
		}
	}

	// 글자 뒤 받침을 옅은 먹 번짐으로 칠함. 공용 머티리얼 인스턴스는 그대로 두고 이 HUD에서만 바꿈
	for (UImage* Mist : { MistTL.Get(), MistBC.Get(), MistLogs.Get(), MistR.Get(), MistBoss.Get() })
	{
		if (UMaterialInstanceDynamic* Mid = Mist ? Mist->GetDynamicMaterial() : nullptr)
		{
			Mid->SetVectorParameterValue(TEXT("FlatNormal"), TGHUD::Hex(TGHUD::InkHex));
			Mid->SetScalarParameterValue(TEXT("Opacity"), TGHUD::MistInkOpacity);
		}
	}

	// MinimapMarkers 안의 이미지를 레이더 점으로 사용
	MarkerPool.Reset();
	MarkerMids.Reset();
	for (UWidget* Child : MinimapMarkers->GetAllChildren())
	{
		if (UImage* Dot = Cast<UImage>(Child))
		{
			MarkerPool.Add(Dot);
			MarkerMids.Add(Dot->GetDynamicMaterial());
		}
	}
	BurstTime = -1.f;

	// E 슬롯 봉인은 WBP_TGHUD에 없어 코드로 만듦: 사슬은 태극 구슬과 같은 그림 · 비율(구슬보다 가로 1.38배 · 세로 1.30배)로
	// E 아이콘 가운데에, 문구는 구슬 아래 「10레벨 해금」과 같은 글꼴로 아이콘 아래에 놓음
	if (UCanvasPanel* Root = ECool ? Cast<UCanvasPanel>(ECool->GetParent()) : nullptr; Root && OrbChains && WidgetTree)
	{
		const UCanvasPanelSlot* CoolSlot = Cast<UCanvasPanelSlot>(ECool->Slot);
		const UCanvasPanelSlot* OrbSlot = Cast<UCanvasPanelSlot>(Orb->Slot);
		const UCanvasPanelSlot* ChainSlot = Cast<UCanvasPanelSlot>(OrbChains->Slot);
		if (CoolSlot && OrbSlot && ChainSlot)
		{
			const FVector2D Center = CoolSlot->GetPosition() + CoolSlot->GetSize() * 0.5f;
			const FVector2D Scale = ChainSlot->GetSize() / OrbSlot->GetSize().ComponentMax(FVector2D(1.f, 1.f));
			// 사슬 크기는 쿨타임 덮개(86×86)가 아니라 조금 더 큰 E 아이콘(97×96) 기준
			const FVector2D IconSize = CoolSlot->GetSize() * (97.f / 86.f);

			EChains = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("EChains"));
			EChains->SetBrush(OrbChains->GetBrush());
			if (UCanvasPanelSlot* ChainSlotE = Root->AddChildToCanvas(EChains))
			{
				ChainSlotE->SetAnchors(CoolSlot->GetAnchors());
				ChainSlotE->SetAlignment(FVector2D(0.5f, 0.5f));
				ChainSlotE->SetPosition(Center);
				ChainSlotE->SetSize(IconSize * Scale);
				ChainSlotE->SetZOrder(CoolSlot->GetZOrder());
			}

			if (OrbText)
			{
				ELockText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ELockText"));
				ELockText->SetFont(OrbText->GetFont());
				ELockText->SetJustification(ETextJustify::Center);
				if (UCanvasPanelSlot* TextSlotE = Root->AddChildToCanvas(ELockText))
				{
					const UCanvasPanelSlot* OrbTextSlot = Cast<UCanvasPanelSlot>(OrbText->Slot);
					TextSlotE->SetAnchors(CoolSlot->GetAnchors());
					TextSlotE->SetAlignment(FVector2D(0.5f, 0.f));
					// E 키 덮개(아래 끝 -53)보다 아래에 놓음
					TextSlotE->SetPosition(FVector2D(Center.X, OrbTextSlot ? FMath::Max(OrbTextSlot->GetPosition().Y, -50.f) : -50.f));
					TextSlotE->SetAutoSize(true);
					TextSlotE->SetZOrder(OrbTextSlot ? OrbTextSlot->GetZOrder() : 10);
				}
			}
		}
	}

	// 글자 테두리·기록 불투명도를 위젯 기본값 대신 평소 톤으로 맞춤
	ApplyTone(false);
	ApplySkillLocks();
}

void UTGHUDWidget::ApplySkillLocks()
{
	// 해금 판정은 게임 인스턴스 기준 (E = 5레벨, TGGameInstance::SkillUnlockLevels)
	const UTGGameInstance* GameInstance = GetGameInstance<UTGGameInstance>();
	const int32 UnlockLevel = GameInstance ? GameInstance->GetSkillUnlockLevel(ETGSkillSlot::E) : 5;
	const bool bLocked = GameInstance ? !GameInstance->IsSkillUnlocked(ETGSkillSlot::E) : CurLevel < UnlockLevel;
	TGHUD::Show(EChains, bLocked);
	TGHUD::Show(ELockText, bLocked);
	if (ELockText && bLocked)
	{
		ELockText->SetText(FText::Format(ESkillLockedText, FText::AsNumber(UnlockLevel)));
		TGHUD::Tone(ELockText, TGHUD::Hex(TGHUD::Paper2Hex), TGHUD::EdgeInk(), 1, TGHUD::ShadowInk());
	}
}

void UTGHUDWidget::PlayPotionDenied()
{
	PotionDeniedTime = 0.36f;
}

void UTGHUDWidget::PlayHurt(float Strength)
{
	HurtShakeStrength = FMath::Clamp(Strength, 0.f, 1.f);
	HurtShakeTime = 0.32f;
}

void UTGHUDWidget::SetHealth(float Current, float Max)
{
	EnsureInit();

	const float Frac = FMath::Clamp(Current / FMath::Max(Max, 1.f), 0.f, 1.f);
	// 줄어들 때만 잔상을 잠시 머물게 함
	if (Frac < HPFrac)
	{
		GhostHold = 0.45f;
	}
	HPFrac = Frac;
	GhostFrac = FMath::Max(GhostFrac, Frac);
	TGHUD::SetParam(MidHP, TEXT("Fill"), Frac);
	TGHUD::SetParam(MidHP, TEXT("Ghost"), GhostFrac);
	HPValue->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), FMath::RoundToInt(Current), FMath::RoundToInt(Max))));
}

void UTGHUDWidget::SetStamina(float Current, float Max)
{
	EnsureInit();

	TGHUD::SetParam(MidST, TEXT("Fill"), FMath::Clamp(Current / FMath::Max(Max, 1.f), 0.f, 1.f));
}

void UTGHUDWidget::SetLevel(int32 NewLevel)
{
	EnsureInit();

	CurLevel = NewLevel;
	LvValue->SetText(FText::AsNumber(NewLevel));
	ApplyQi();
	ApplySkillLocks();
}

void UTGHUDWidget::SetQi(float Fraction)
{
	EnsureInit();

	QiFrac = FMath::Clamp(Fraction, 0.f, 1.f);
	const bool bFull = CurLevel >= QiUnlockLevel && QiFrac >= 0.999f && !bAwake;
	// 가득 찬 순간에만 번쩍임 시작
	if (bFull && !bQiFull)
	{
		BurstTime = 0.f;
	}
	bQiFull = bFull;
	ApplyQi();
}

void UTGHUDWidget::SetAwakening(bool bActive, float Remaining, float Total)
{
	EnsureInit();

	// 각성 상태가 바뀔 때만 글자색 반전
	if (bActive != bAwake)
	{
		ApplyTone(bActive);
	}
	bAwake = bActive;
	// 화면 흑백 전환과 위·아래 어둠 띠
	if (UICollection)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, UICollection, TEXT("Awaken"), bActive ? 1.f : 0.f);
	}
	TGHUD::Show(FadeT, bActive);
	TGHUD::Show(FadeB, bActive);

	// Total이 0 이하면 시간 제한 없는 각성
	bAwakeTimed = Total > 0.f;
	if (bActive && !bAwakeTimed)
	{
		TGHUD::SetParam(MidGauge, TEXT("Fill"), 1.f);
	}
	else if (bActive)
	{
		// 남은 시간 비율만큼 게이지 채움
		const float Frac = FMath::Clamp(Remaining / FMath::Max(Total, 0.01f), 0.f, 1.f);
		TGHUD::SetParam(MidGauge, TEXT("Fill"), Frac);
		GaugeSecs->SetText(FText::Format(LOCTEXT("AwakeSeconds", "{0}초"), TGHUD::OneDecimal(Remaining)));
		// 남은 시간 글자를 게이지 끝 위로 이동
		if (UCanvasPanelSlot* SecsSlot = Cast<UCanvasPanelSlot>(GaugeSecs->Slot))
		{
			FVector2D Position = SecsSlot->GetPosition();
			Position.X = (506.f + 278.f * Frac) * 1.5f - 960.f;
			SecsSlot->SetPosition(Position);
		}
	}
	ApplyQi();
}

void UTGHUDWidget::SetGems(int32 Count)
{
	EnsureInit();

	Gem1->SetBrushFromMaterial(Count >= 1 ? GemOnMaterial : GemOffMaterial);
	Gem2->SetBrushFromMaterial(Count >= 2 ? GemOnMaterial : GemOffMaterial);
	Gem3->SetBrushFromMaterial(Count >= 3 ? GemOnMaterial : GemOffMaterial);
}

void UTGHUDWidget::SetPotion(float Fraction)
{
	EnsureInit();

	const float Frac = FMath::Clamp(Fraction, 0.f, 1.f);
	TGHUD::SetParam(MidGourd, TEXT("Fill"), Frac);
	const bool bFull = Frac >= 0.999f;
	TGHUD::Show(KeyV, bFull);
	TGHUD::Show(KeyVText, bFull);
}

void UTGHUDWidget::SetSkillCooldown(int32 SkillSlot, float Remaining, float Total)
{
	EnsureInit();

	const bool bOn = Remaining > 0.f;
	const float Frac = FMath::Clamp(Remaining / FMath::Max(Total, 0.01f), 0.f, 1.f);
	UImage* Cover = SkillSlot == 0 ? QCool : ECool;
	UTextBlock* Number = SkillSlot == 0 ? QCoolText : ECoolText;
	TGHUD::Show(Cover, bOn);
	TGHUD::Show(Number, bOn);
	TGHUD::SetParam(SkillSlot == 0 ? MidQCool : MidECool, TEXT("Frac"), Frac);
	Number->SetText(TGHUD::OneDecimal(Remaining));
}

void UTGHUDWidget::SetRadarFoes(const TArray<FVector2D>& Offsets, const TArray<int32>& Kinds)
{
	EnsureInit();

	// 미터 단위 적 위치를 미니맵 좌표로 바꾸는 비율
	const float PxPerMeter = 62.f * 0.92f / FMath::Max(RadarRange, 1.f) * 1.5f;
	for (int32 Index = 0; Index < MarkerPool.Num(); ++Index)
	{
		UImage* Dot = MarkerPool[Index];
		if (!Offsets.IsValidIndex(Index))
		{
			TGHUD::Show(Dot, false);
			continue;
		}

		const FVector2D Offset = Offsets[Index];
		const float Distance = Offset.Size();
		const bool bFar = Distance > RadarRange;
		// 범위 밖 적은 테두리 안쪽에 붙여 옅게 표시
		const float Scale = bFar ? RadarRange * 0.97f / FMath::Max(Distance, 0.01f) : 1.f;
		if (UCanvasPanelSlot* DotSlot = Cast<UCanvasPanelSlot>(Dot->Slot))
		{
			DotSlot->SetPosition(FVector2D(93.f + Offset.X * PxPerMeter * Scale, 93.f - Offset.Y * PxPerMeter * Scale));
		}
		TGHUD::SetParam(MarkerMids.IsValidIndex(Index) ? MarkerMids[Index].Get() : nullptr, TEXT("Kind"), Kinds.IsValidIndex(Index) ? static_cast<float>(Kinds[Index]) : 0.f);
		Dot->SetRenderOpacity(bFar ? 0.55f : 1.f);
		TGHUD::Show(Dot, true);
	}
}

void UTGHUDWidget::SetMinimapHeading(float ViewAngle, float NorthAngle)
{
	EnsureInit();

	// 화살표·시야 방향만 반영 (NorthAngle은 쓰지 않음)
	TGHUD::SetParam(MidMinimap, TEXT("ViewAng"), ViewAngle);
}

void UTGHUDWidget::SetMinimapVillage(bool bVillage, FVector2D MapCenter)
{
	EnsureInit();

	TGHUD::SetParam(MidMinimap, TEXT("Mode"), bVillage ? 1.f : 0.f);
	if (MidMinimap)
	{
		MidMinimap->SetVectorParameterValue(TEXT("MapCenter"), FLinearColor(MapCenter.X, MapCenter.Y, 0.f, 0.f));
	}
	// 마을에서는 레이더 점 숨김
	TGHUD::Show(MinimapMarkers, !bVillage);
}

void UTGHUDWidget::SetZone(const FText& Name)
{
	ZoneText->SetText(Name);

	// 밑줄 길이를 구역 이름 글자 수에 맞춤
	if (UCanvasPanelSlot* LineSlot = Cast<UCanvasPanelSlot>(ZoneLine->Slot))
	{
		LineSlot->SetSize(FVector2D(31.5f * TGUI::TextStep * Name.ToString().Len(), 1.8f));
	}
	RefreshQuestArea();
}

void UTGHUDWidget::SetQuest(const FText& Title, const FText& Progress)
{
	// 새 퀘스트는 제목까지, 같은 퀘스트의 진행 변화는 진행 줄만 번쩍임
	const bool bNewQuest = !Title.IsEmpty() && !Title.EqualTo(QuestTitle->GetText());
	const bool bNewProgress = !Progress.IsEmpty() && !Progress.EqualTo(QuestProgressBase);
	QuestTitle->SetText(Title);
	QuestProgressBase = Progress;
	UpdateQuestProgressText();
	if (bNewQuest)
	{
		QuestTitleFlashTime = 1.2f;
	}
	if (bNewQuest || bNewProgress)
	{
		QuestFlashTime = 0.9f;
	}
	RefreshQuestArea();
}

void UTGHUDWidget::SetQuestDistance(int32 Meters)
{
	if (Meters != QuestMeters)
	{
		QuestMeters = Meters;
		UpdateQuestProgressText();
	}
}

void UTGHUDWidget::UpdateQuestProgressText()
{
	if (QuestMeters >= 0 && !QuestProgressBase.IsEmpty())
	{
		QuestProgress->SetText(FText::Format(NSLOCTEXT("TGHUD", "QuestProgressMeters", "{0}  ·  {1}m"), QuestProgressBase, FText::AsNumber(QuestMeters)));
	}
	else
	{
		QuestProgress->SetText(QuestProgressBase);
	}
}

void UTGHUDWidget::RefreshQuestArea()
{
	// 퀘스트를 다 마치면 표시와 뒤 안개도 숨김
	const bool bHasQuest = !QuestTitle->GetText().IsEmpty();
	const bool bHasAny = bHasQuest || !ZoneText->GetText().IsEmpty();
	if (QuestMark)
	{
		QuestMark->SetVisibility(bHasQuest ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (MistTL)
	{
		MistTL->SetVisibility(bHasAny ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	ZoneLine->SetVisibility(ZoneText->GetText().IsEmpty() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
}

FText UTGHUDWidget::GetQuestTitle() const
{
	return QuestTitle ? QuestTitle->GetText() : FText::GetEmpty();
}

FText UTGHUDWidget::GetQuestProgress() const
{
	return QuestProgressBase;
}

void UTGHUDWidget::SetBoss(bool bVisible, const FText& Name, const FText& Phase, float Fraction)
{
	EnsureInit();

	for (UWidget* Widget : TArray<UWidget*>{ MistBoss.Get(), BossBacking.Get(), BossFill.Get(), BossFrame.Get(), BossTick.Get(), BossName.Get(), BossPhase.Get() })
	{
		TGHUD::Show(Widget, bVisible);
	}
	BossName->SetText(Name);
	BossPhase->SetText(Phase);

	const float Frac = FMath::Clamp(Fraction, 0.f, 1.f);
	// 보이는 동안 줄어들면 잔상을 잠시 머물게 함
	if (bVisible)
	{
		if (Frac < BossFrac)
		{
			BossHold = 0.45f;
		}
		BossFrac = Frac;
		BossGhost = FMath::Max(BossGhost, Frac);
	}
	else
	{
		BossFrac = Frac;
		BossGhost = Frac;
	}
	TGHUD::SetParam(MidBoss, TEXT("Fill"), Frac);
	TGHUD::SetParam(MidBoss, TEXT("Ghost"), BossGhost);
}

void UTGHUDWidget::PushLog(const FText& Line)
{
	// 기존 기록을 한 줄씩 아래로 밀고 맨 위에 새 기록
	Log2->SetText(Log1->GetText());
	Log1->SetText(Log0->GetText());
	Log0->SetText(Line);
	TGHUD::Show(MistLogs, !Line.IsEmpty() || !Log1->GetText().IsEmpty());
}

void UTGHUDWidget::ApplyQi()
{
	const bool bUnlocked = CurLevel >= QiUnlockLevel;
	const bool bFull = bUnlocked && QiFrac >= 0.999f;
	const bool bReady = bFull && !bAwake;

	// 해금 전에는 각성 게이지 숨김
	TGHUD::Show(Taeguk, bUnlocked);
	TGHUD::Show(QiGauge, bUnlocked);
	TGHUD::Show(OrbChains, !bUnlocked);

	// 각성 가능할 때 R 사용 가능 빛과 게이지 끝 R 표시
	for (UWidget* Widget : TArray<UWidget*>{ UltReady.Get(), KeyRGauge.Get(), KeyRGaugeText.Get() })
	{
		TGHUD::Show(Widget, bReady);
	}
	// 구슬 옆 R 키는 각성 중에도 표시
	for (UWidget* Widget : TArray<UWidget*>{ KeyR.Get(), KeyRText.Get() })
	{
		TGHUD::Show(Widget, bReady || bAwake);
	}
	// 각성 중에는 검기 옥과 남은 시간 표시
	for (UWidget* Widget : TArray<UWidget*>{ Gem1.Get(), Gem2.Get(), Gem3.Get() })
	{
		TGHUD::Show(Widget, bAwake);
	}
	TGHUD::Show(GaugeSecs, bAwake && bAwakeTimed);

	// 게이지 모드 (0 충전 중, 1 가득 참, 2 각성 중)
	TGHUD::SetParam(MidGauge, TEXT("Mode"), bAwake ? 2.f : (bFull ? 1.f : 0.f));
	if (!bAwake)
	{
		TGHUD::SetParam(MidGauge, TEXT("Fill"), bFull ? 1.f : QiFrac);
	}
	TGHUD::SetParam(MidOrb, TEXT("Fill"), bAwake ? 1.f : (bUnlocked ? QiFrac : 0.f));
	TGHUD::SetParam(MidOrb, TEXT("Ready"), bReady ? 1.f : 0.f);
	TGHUD::SetParam(MidTaeguk, TEXT("Glow"), (bFull || bAwake) ? 1.f : 0.f);

	// 구슬 아래 문구
	TGHUD::Show(OrbText, bAwake || bReady || !bUnlocked);
	TGHUD::Show(MistR, bAwake || bReady || !bUnlocked);
	if (bAwake)
	{
		OrbText->SetText(AwakeText);
		TGHUD::Tone(OrbText, FLinearColor::White, TGHUD::EdgeDark(), 1, TGHUD::ShadowDark());
	}
	else if (bReady)
	{
		OrbText->SetText(ReadyText);
		TGHUD::Tone(OrbText, TGHUD::Hex(TGHUD::PaperHex), TGHUD::EdgeInk(), 1, TGHUD::ShadowInk());
	}
	else
	{
		OrbText->SetText(LockedText);
		TGHUD::Tone(OrbText, TGHUD::Hex(TGHUD::Paper2Hex), TGHUD::EdgeInk(), 1, TGHUD::ShadowInk());
	}
}

void UTGHUDWidget::ApplyTone(bool bAwakeTone)
{
	// 글자 위젯 하나의 평소색 · 각성색 · 불투명도
	struct FTextTone
	{
		UTextBlock* Text;
		const TCHAR* Normal;
		const TCHAR* Awake;
		float Alpha;
	};
	// 글자별 평소색과 각성색
	const FTextTone Tones[] = {
		{ ZoneText.Get(), TGHUD::PaperHex, TEXT("FFFFFF"), 1.f },
		{ QuestTitle.Get(), TGHUD::PaperHex, TEXT("FFFFFF"), 1.f },
		{ QuestProgress.Get(), TGHUD::PaperHex, TEXT("D4D4D4"), 1.f },
		{ BossName.Get(), TGHUD::PaperHex, TEXT("FFFFFF"), 1.f },
		{ LvLabel.Get(), TGHUD::PaperHex, TEXT("FFFFFF"), 1.f },
		{ LvValue.Get(), TGHUD::PaperHex, TEXT("FFFFFF"), 1.f },
		{ Log0.Get(), TGHUD::PaperHex, TEXT("FFFFFF"), 1.f },
		{ BossPhase.Get(), TGHUD::Paper2Hex, TEXT("D4D4D4"), 1.f },
		{ Log1.Get(), TGHUD::Paper2Hex, TEXT("D4D4D4"), 0.75f },
		{ Log2.Get(), TGHUD::Paper2Hex, TEXT("D4D4D4"), 0.55f },
	};
	// 평소엔 먹 테두리 1px과 그림자, 각성 중엔 어두운 테두리 1px과 그림자
	for (const FTextTone& Entry : Tones)
	{
		const FLinearColor Fill = TGHUD::Hex(bAwakeTone ? Entry.Awake : Entry.Normal, Entry.Alpha);
		if (bAwakeTone)
		{
			TGHUD::Tone(Entry.Text, Fill, TGHUD::EdgeDark(), 1, TGHUD::ShadowDark());
		}
		else
		{
			TGHUD::Tone(Entry.Text, Fill, TGHUD::EdgeInk(), 1, TGHUD::ShadowInk());
		}
	}
	bQuestAwakeTone = bAwakeTone;

	// 체력 수치는 평소엔 밝은 글자와 먹 테두리, 막대가 흰색인 각성 중엔 반대로 칠함
	TGHUD::Tone(HPValue, TGHUD::Hex(bAwakeTone ? TGHUD::InkHex : TEXT("FBF7EE")), TGHUD::Hex(bAwakeTone ? TEXT("FBF7EE") : TGHUD::InkHex), 2);
	TGHUD::Tone(QCoolText, TGHUD::Hex(bAwakeTone ? TEXT("F2F2F2") : TEXT("EFE6D2")), TGHUD::Hex(TEXT("000000"), 0.45f), 1);
	TGHUD::Tone(ECoolText, TGHUD::Hex(bAwakeTone ? TEXT("F2F2F2") : TEXT("EFE6D2")), TGHUD::Hex(TEXT("000000"), 0.45f), 1);
	ZoneLine->SetColorAndOpacity(TGHUD::Hex(bAwakeTone ? TEXT("B9A27A") : TEXT("8A7550"), 0.9f));
}

#undef LOCTEXT_NAMESPACE
