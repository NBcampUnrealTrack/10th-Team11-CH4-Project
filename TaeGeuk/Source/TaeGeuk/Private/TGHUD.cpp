#include "TGHUD.h"
#include "TGHUDWidget.h"
#include "TGPlayerCharacter.h"
#include "TGSoundSubsystem.h"
#include "CheonmaHealthComponent.h"
#include "Component/TGEquipmentComponent.h"
#include "Enemy/EnemyCharacter.h"
#include "Components/PostProcessComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "TGHUD"

namespace TGHUDBind
{
	// 레이더 점 최대 개수 (위젯과 같음)
	constexpr int32 MaxRadarFoes = 16;
}

ATGHUD::ATGHUD()
{
	// 매 프레임 캐릭터 값을 읽어 위젯에 넘김
	PrimaryActorTick.bCanEverTick = true;

	CheonmaName = LOCTEXT("CheonmaName", "천마");
	BossPhaseFormat = LOCTEXT("BossPhase", "{0}단계");
	LevelUpLogFormat = LOCTEXT("LevelUpLog", "레벨 {0} 달성");
	SkillUnlockLogs = {
		LOCTEXT("UnlockQ", "Q 발도 해금"),
		LOCTEXT("UnlockE", "E 쿠나이 해금"),
		LOCTEXT("UnlockR", "R 각성 해금")
	};

	// 기본 HUD 위젯 지정
	static ConstructorHelpers::FClassFinder<UTGHUDWidget>
		WidgetFinder(TEXT("/Game/Taegeuk/UI/Widgets/WBP_TGHUD.WBP_TGHUD_C"));
	HUDWidgetClass = WidgetFinder.Class;

	// 화면 톤 후처리: 범위 없이 화면 전체, 레벨의 후처리 볼륨보다 나중에 섞이도록 우선순위를 높게
	InkTonePostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("InkTonePostProcess"));
	InkTonePostProcess->bUnbound = true;
	InkTonePostProcess->Priority = 10.f;
	RootComponent = InkTonePostProcess;

	// AHUD는 기본이 숨김이라 그대로 두면 붙인 후처리도 꺼짐 (숨긴 액터의 컴포넌트는 그리지 않음)
	// HUD에는 화면에 그리는 물체가 없어서 숨김을 풀어도 보이는 것은 없음
	SetHidden(false);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface>
		ToneFinder(TEXT("/Game/Taegeuk/UI/Materials/Instances/MI_PP_InkTone.MI_PP_InkTone"));
	InkToneMaterial = ToneFinder.Object;
}

UTGHUDWidget* ATGHUD::GetHUDWidget() const
{
	return HUDWidget;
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

	// 화면 톤 머티리얼을 후처리에 올림 (블루프린트 자식에서 바꾼 값도 반영되도록 BeginPlay에서)
	if (InkToneMaterial && InkTonePostProcess)
	{
		InkTonePostProcess->Settings.AddBlendable(InkToneMaterial, 1.f);
	}

	APlayerController* PlayerController = GetOwningPlayerController();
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

	// 팀 캐릭터의 각성 값은 보호 속성이라 이름으로 읽음 (이름이 바뀌면 그 값만 갱신하지 않음)
	const UClass* PlayerClass = ATGPlayerCharacter::StaticClass();
	QiProperty = FindFProperty<FFloatProperty>(PlayerClass, TEXT("CurrentQi"));
	MaxQiProperty = FindFProperty<FFloatProperty>(PlayerClass, TEXT("MaxQi"));
	SwordEnergyProperty = FindFProperty<FFloatProperty>(PlayerClass, TEXT("CurrentSwordEnergy"));
	AwakenedProperty = FindFProperty<FBoolProperty>(PlayerClass, TEXT("bIsAwakened"));
	Phase2HPProperty = FindFProperty<FFloatProperty>(UCheonmaHealthComponent::StaticClass(), TEXT("Phase2HP"));

	// 레벨 업·기술 해금은 게임 인스턴스가 알림 (레벨은 지금 값부터 채움)
	if (UTGGameInstance* GameInstance = GetGameInstance<UTGGameInstance>())
	{
		BoundGameInstance = GameInstance;
		GameInstance->OnLevelUp.AddUniqueDynamic(this, &ATGHUD::HandleLevelUp);
		GameInstance->OnSkillUnlocked.AddUniqueDynamic(this, &ATGHUD::HandleSkillUnlocked);
		HUDWidget->SetLevel(GameInstance->GetLevel());
	}

	BindPlayer(PlayerController->GetPawn());
}

void ATGHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindPlayer();
	if (UTGGameInstance* GameInstance = BoundGameInstance.Get())
	{
		GameInstance->OnLevelUp.RemoveDynamic(this, &ATGHUD::HandleLevelUp);
		GameInstance->OnSkillUnlocked.RemoveDynamic(this, &ATGHUD::HandleSkillUnlocked);
	}
	BoundGameInstance.Reset();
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

	PollPlayer();

	ScanTimer += DeltaSeconds;
	if (ScanTimer >= ScanInterval)
	{
		ScanTimer = 0.f;
		ScanFoes();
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

	// 장비 컴포넌트가 붙어 있으면 장비가 바뀔 때 최대치를 다시 읽음
	if (UTGEquipmentComponent* Equipment = Player->FindComponentByClass<UTGEquipmentComponent>())
	{
		BoundEquipment = Equipment;
		Equipment->OnEquipmentChanged.AddUniqueDynamic(this, &ATGHUD::HandleEquipmentChanged);
	}

	// 캐릭터 BeginPlay의 첫 체력 알림은 구독 전에 지나갔을 수 있어 지금 값을 바로 채움 (첫 값은 소리 없음)
	bHealthKnown = false;
	HandleHealthChanged(Player->CurrentHealth, Player->MaxHealth);
	// 살아 있는 캐릭터로 다시 빙의하면 사망 때 낮춘 배경음을 되돌림
	if (Player->CurrentHealth > 0.f)
	{
		if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
		{
			Sound->NotifyPlayerDeath(false);
		}
	}
	LastStamina = -1.f;
	LastMaxStamina = -1.f;
	LastQiFraction = -1.f;
	LastGems = -1;
	LastAwake = -1;
	PollPlayer();
}

void ATGHUD::UnbindPlayer()
{
	if (ATGPlayerCharacter* Player = BoundPlayer.Get())
	{
		Player->OnHealthChanged.RemoveDynamic(this, &ATGHUD::HandleHealthChanged);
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

	// 스태미나 (팀 캐릭터에 알림이 없음)
	if (Player->CurrentStamina != LastStamina || Player->MaxStamina != LastMaxStamina)
	{
		LastStamina = Player->CurrentStamina;
		LastMaxStamina = Player->MaxStamina;
		HUDWidget->SetStamina(LastStamina, LastMaxStamina);
	}

	UTGSoundSubsystem* Sound = GetSoundSubsystem();

	// 각성은 켜지고 꺼질 때만 넘김 (남은 시간은 팀에서 정하면 붙임, 지금은 Total 0 = 게이지 가득·남은 초 숨김)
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
			LastAwake = Awake;
			HUDWidget->SetAwakening(Awake == 1, 0.f, 0.f);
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
			// 기가 가득 차는 순간 한 번 (각성 중이거나 다시 그릴 때는 빼고)
			if (Sound && LastQiFraction >= 0.f && LastQiFraction < 1.f && Fraction >= 1.f && LastAwake == 0)
			{
				Sound->PlayCue(ETGSoundCue::QiFull);
			}
			LastQiFraction = Fraction;
			HUDWidget->SetQi(Fraction);
		}
	}

	// 검기 (타격마다 0.25씩 3까지 차고, 옥은 다 찬 칸 수)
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

	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		const APawn* Other = *It;
		if (Other == Pawn)
		{
			continue;
		}

		// 천마는 보스(마름모), 일반 적은 점 (정예 구분은 팀에 기준이 생기면 추가)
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
		else if (const AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Other))
		{
			if (Enemy->IsDead())
			{
				continue;
			}
		}
		else
		{
			continue;
		}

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

	// 보스 체력바 (가장 가까운 천마, 범위 밖이면 숨김)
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
	// 2단계는 강기 뒤 Phase2HP로 다시 차므로 그 값을 최대치로 씀
	const int32 Phase = NearestBoss->GetCurrentPhase();
	float MaxHP = NearestBoss->GetMaxHP();
	if (Phase >= 2 && Phase2HPProperty)
	{
		MaxHP = Phase2HPProperty->GetPropertyValue_InContainer(NearestBoss);
	}
	const float Fraction = MaxHP > 0.f ? FMath::Clamp(NearestBoss->GetCurrentHP() / MaxHP, 0.f, 1.f) : 0.f;
	HUDWidget->SetBoss(true, CheonmaName, FText::Format(BossPhaseFormat, FText::AsNumber(Phase)), Fraction);
	bBossShown = true;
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
}

void ATGHUD::HandleHealthChanged(float CurrentHealth, float MaxHealth)
{
	if (!HUDWidget || !bBindingEnabled)
	{
		return;
	}
	HUDWidget->SetHealth(CurrentHealth, MaxHealth);

	// 피격·사망·부활 소리 (최대치가 바뀐 알림은 레벨 업·장비라 피해가 아님)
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
	HUDWidget->PushLog(FText::Format(LevelUpLogFormat, FText::AsNumber(NewLevel)));
	if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
	{
		Sound->PlayCue(ETGSoundCue::LevelUp);
	}
}

void ATGHUD::HandleSkillUnlocked(ETGSkillSlot SkillSlot)
{
	const int32 Index = static_cast<int32>(SkillSlot);
	if (HUDWidget && bBindingEnabled && SkillUnlockLogs.IsValidIndex(Index))
	{
		HUDWidget->PushLog(SkillUnlockLogs[Index]);
		if (UTGSoundSubsystem* Sound = GetSoundSubsystem())
		{
			Sound->PlayCue(ETGSoundCue::Unlock);
		}
	}
}

void ATGHUD::HandleEquipmentChanged()
{
	// 장비로 최대 체력·스태미나가 바뀔 수 있어 다시 읽음 (스태미나는 다음 프레임에 다시 넘어감)
	if (const ATGPlayerCharacter* Player = BoundPlayer.Get())
	{
		HandleHealthChanged(Player->CurrentHealth, Player->MaxHealth);
	}
	LastMaxStamina = -1.f;
	if (UTGSoundSubsystem* Sound = bBindingEnabled ? GetSoundSubsystem() : nullptr)
	{
		Sound->PlayCue(ETGSoundCue::Equip);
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
}

#undef LOCTEXT_NAMESPACE
