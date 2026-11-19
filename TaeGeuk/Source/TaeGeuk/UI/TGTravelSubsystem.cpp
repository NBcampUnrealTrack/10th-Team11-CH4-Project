#include "UI/TGTravelSubsystem.h"

#include "Brushes/SlateColorBrush.h"
#include "ContentStreaming.h"
#include "Engine/Font.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "MoviePlayer.h"
#include "ShaderPipelineCache.h"
#include "Styling/CoreStyle.h"
#include "UI/TGSoundSubsystem.h"
#include "UI/TGUIStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "WorldPartition/WorldPartitionSubsystem.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogTGTravel, Log, All);

// 캡처 · 확인용 연출 시간 배율 (0.1 = 10배 느리게, 먹 원 도는 속도는 그대로)
static TAutoConsoleVariable<float> CVarTravelTimeScale(TEXT("TG.Travel.TimeScale"), 1.f,
	TEXT("레벨 이동 연출(떠나기 · 도착 · 걷기) 시간 배율. 1 = 보통, 0.1 = 10배 느리게"));

// 시험용: TG.Travel <레벨 경로> — 지금 레벨에서 연출을 거쳐 옮김 (실행 파일 -ExecCmds로 로딩 화면 확인)
static FAutoConsoleCommandWithWorldAndArgs CmdTravel(TEXT("TG.Travel"),
	TEXT("레벨 이동 연출 시험: TG.Travel /Game/Taegeuk/Maps/L_VillageWorld"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (World && Args.Num() > 0)
		{
			UTGTravelSubsystem::Travel(World, FName(*Args[0]));
		}
	}));

namespace TGTravel
{
	const TCHAR* InkMaterialPath = TEXT("/Game/Taegeuk/UI/Materials/M_UI_Travel.M_UI_Travel");
	const TCHAR* RingTexturePath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_enso_light.T_enso_light");

	// 먹 색 (M_UI_Travel 기본값 · 로딩 화면과 같아야 이음매가 안 보임)
	const FLinearColor InkColor(0.008f, 0.007f, 0.006f, 1.f);

	// 떠나기: 먹이 번지는 시간, 이름 · 먹 원이 떠오르는 구간, 다 덮은 뒤 불러오기까지
	constexpr double LeaveInkSeconds = 1.0;
	constexpr double LeaveNameStart = 0.5;
	constexpr double LeaveNameSeconds = 0.6;
	constexpr double LeaveTotalSeconds = 1.3;

	// 도착: 최소로 덮어 두는 시간(노출 · 조명 자리 잡기), 준비된 뒤 더 덮는 시간, 최대 기다림, 텍스처는 이만큼만 기다림
	constexpr double ArriveMinSeconds = 0.8;
	constexpr double ArriveSettleSeconds = 0.3;
	constexpr double ArriveMaxSeconds = 8.0;
	constexpr double ArriveTextureSeconds = 3.0;
	// 불러오기를 불렀는데 새 레벨이 안 오면 걷어 냄 (이동 실패)
	constexpr double LoadTimeoutSeconds = 30.0;

	// 걷기: 이름이 사라지는 시간, 먹이 걷히기 시작 · 걷히는 시간
	// 이름이 장면 위에 반쯤 남아 보이지 않게, 먹은 이름이 거의 사라진 뒤 걷히기 시작함
	constexpr double RevealNameSeconds = 0.35;
	constexpr double RevealInkStart = 0.3;
	constexpr double RevealInkSeconds = 1.1;

	// 그림 (DPI 배율이 걸린 Slate 단위, 1080p 기준)
	constexpr int32 NameSize = 52;
	// 글자 사이 (1/1000 em)
	constexpr int32 NameSpacing = 180;
	constexpr float RingSize = 430.f;
	constexpr float RingOpacity = 0.22f;
	// 먹 원 한 바퀴 (초), 숨 쉬는 주기 · 폭
	constexpr double RingTurnSeconds = 8.0;
	constexpr double RingBreathSeconds = 3.2;
	constexpr float RingBreath = 0.025f;
	// 이름이 떠오를 때 아래에서 올라오는 거리
	constexpr float NameRise = 14.f;

	constexpr int32 ViewportZOrder = 10000;

	double Now()
	{
		return FPlatformTime::Seconds();
	}

	float Smooth(double T)
	{
		const float C = FMath::Clamp(static_cast<float>(T), 0.f, 1.f);
		return C * C * (3.f - 2.f * C);
	}

	float EaseOut(double T)
	{
		const float U = 1.f - FMath::Clamp(static_cast<float>(T), 0.f, 1.f);
		return 1.f - U * U * U;
	}

	FString ToLevelPath(FName Level)
	{
		return Level.ToString();
	}
}

// 덮개 · 로딩 화면이 그릴 값 (덮개는 게임 스레드가 바꾸고, 로딩 화면은 처음 값 그대로 시계로만 움직임)
struct FTGTravelLook
{
	// 먹이 덮은 정도 0~1
	float Ink = 0.f;
	bool bSolid = false;
	float NameAlpha = 0.f;
	// 이름이 아래에서 올라오는 정도 0~1
	float NameRise = 1.f;
	float RingAlpha = 0.f;
};

// 먹 · 먹 원을 그리는 층
class STGTravelInk : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STGTravelInk) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const TSharedRef<FTGTravelLook>& InLook, UMaterialInstanceDynamic* InMaterial, UTexture2D* InRing, double InEpoch)
	{
		Look = InLook;
		Epoch = InEpoch;
		SolidBrush = FSlateColorBrush(FLinearColor::White);
		if (InMaterial)
		{
			InkBrush.SetResourceObject(InMaterial);
			InkBrush.ImageSize = FVector2D(1920.0, 1080.0);
			bHasInkMaterial = true;
		}
		if (InRing)
		{
			RingBrush.SetResourceObject(InRing);
			RingBrush.ImageSize = FVector2D(TGTravel::RingSize, TGTravel::RingSize);
			bHasRing = true;
		}
		// 먹 원이 돌도록 매 프레임 다시 그림
		RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &STGTravelInk::KeepPainting));
	}

	EActiveTimerReturnType KeepPainting(double InCurrentTime, float InDeltaTime)
	{
		Invalidate(EInvalidateWidgetReason::Paint);
		return EActiveTimerReturnType::Continue;
	}

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D(1920.0, 1080.0);
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		using namespace TGTravel;
		const FTGTravelLook& L = *Look;

		// 먹: 다 덮였거나 머티리얼이 없으면 꽉 찬 먹, 아니면 가운데서 번지는(걷히는) 문턱값 머티리얼
		if (L.bSolid || (!bHasInkMaterial && L.Ink > 0.f))
		{
			FLinearColor Color = InkColor;
			Color.A = L.bSolid ? 1.f : L.Ink;
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), &SolidBrush, ESlateDrawEffect::None, Color);
		}
		else if (L.Ink > 0.f)
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), &InkBrush, ESlateDrawEffect::None, FLinearColor::White);
		}

		// 먹 원: 이름 뒤에서 천천히 돌며 숨 쉼 (불러오는 동안 화면이 멈추지 않았음을 보여 줌)
		if (bHasRing && L.RingAlpha > 0.f)
		{
			const double T = Now() - Epoch;
			const float Angle = static_cast<float>(FMath::Fmod(T / RingTurnSeconds, 1.0) * UE_TWO_PI);
			const float Size = RingSize * (1.f + RingBreath * static_cast<float>(FMath::Sin(T * UE_TWO_PI / RingBreathSeconds)));
			const FVector2f Local = AllottedGeometry.GetLocalSize();
			const FVector2f Offset((Local.X - Size) * 0.5f, (Local.Y - Size) * 0.5f);
			const FPaintGeometry RingGeometry = AllottedGeometry.ToPaintGeometry(FVector2f(Size, Size), FSlateLayoutTransform(Offset));
			FLinearColor Tint = TGUI::Paper;
			Tint.A = RingOpacity * L.RingAlpha;
			FSlateDrawElement::MakeRotatedBox(OutDrawElements, LayerId + 1, RingGeometry, &RingBrush, ESlateDrawEffect::None, Angle,
				TOptional<FVector2f>(), FSlateDrawElement::RelativeToElement, Tint);
		}
		return LayerId + 1;
	}

private:
	TSharedPtr<FTGTravelLook> Look;
	double Epoch = 0.0;
	FSlateColorBrush SolidBrush = FSlateColorBrush(FLinearColor::White);
	FSlateBrush InkBrush;
	FSlateBrush RingBrush;
	bool bHasInkMaterial = false;
	bool bHasRing = false;
};

// 덮개 · 로딩 화면 (먹 층 + 가운데 장소 이름)
class STGTravelScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STGTravelScreen) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FText& Name, UFont* Font, UMaterialInstanceDynamic* InMaterial, UTexture2D* InRing, double Epoch)
	{
		Look = MakeShared<FTGTravelLook>();
		FSlateFontInfo NameFont = Font ? FSlateFontInfo(Font, TGTravel::NameSize) : FCoreStyle::GetDefaultFontStyle("Regular", TGTravel::NameSize);
		NameFont.LetterSpacing = TGTravel::NameSpacing;

		ChildSlot
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(STGTravelInk, Look.ToSharedRef(), InMaterial, InRing, Epoch)
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(Name)
				.Font(NameFont)
				.ColorAndOpacity_Lambda([LookPtr = Look]()
				{
					FLinearColor Color = TGUI::Paper;
					Color.A = LookPtr->NameAlpha;
					return FSlateColor(Color);
				})
				.RenderTransform_Lambda([LookPtr = Look]()
				{
					return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FVector2f(0.f, TGTravel::NameRise * (1.f - LookPtr->NameRise))));
				})
			]
		];
	}

	FTGTravelLook& GetLook() const { return *Look; }

private:
	TSharedPtr<FTGTravelLook> Look;
};

bool UTGTravelSubsystem::Travel(const UObject* WorldContextObject, FName Level)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UTGTravelSubsystem* Subsystem = GameInstance ? GameInstance->GetSubsystem<UTGTravelSubsystem>() : nullptr;
	if (!Subsystem)
	{
		// 연출 없이라도 옮김
		UGameplayStatics::OpenLevel(WorldContextObject, Level);
		return true;
	}
	return Subsystem->TravelTo(Level);
}

bool UTGTravelSubsystem::TravelToWorld(const UObject* WorldContextObject, const TSoftObjectPtr<UWorld>& Level)
{
	// OpenLevelBySoftObjectPtr처럼 패키지 이름으로 옮김
	const FString PackageName = FPackageName::ObjectPathToPackageName(Level.ToString());
	return Travel(WorldContextObject, FName(*PackageName));
}

bool UTGTravelSubsystem::TravelTo(FName Level)
{
	if (Phase != EPhase::Idle)
	{
		UE_LOG(LogTGTravel, Log, TEXT("이미 옮기는 중이라 %s 이동은 무시"), *Level.ToString());
		return false;
	}
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	StartLeaving(World, TGTravel::ToLevelPath(Level));
	return true;
}

FText UTGTravelSubsystem::GetPlaceName(const FString& Level)
{
	// 짧은 이름 · 경로 모두 받음 (VillageWorld가 VillageWorldone에도 들어 있어 VillageWorldone을 먼저 봄)
	// 화면 왼쪽 위 지역 줄도 이 이름을 씀
	if (Level.Contains(TEXT("VillageWorldone")))
	{
		return NSLOCTEXT("TGTravel", "PlaceField", "마을 뒷편");
	}
	if (Level.Contains(TEXT("VillageWorld")))
	{
		return NSLOCTEXT("TGTravel", "PlaceVillage", "어둠이 잠식된 마을");
	}
	// 보스 맵: 근정전 맵(Demo_Geunjeongjeon)과 L_BossWorld
	if (Level.Contains(TEXT("BossWorld")) || Level.Contains(TEXT("Geunjeongjeon")))
	{
		return NSLOCTEXT("TGTravel", "PlaceBoss", "천마신교");
	}
	return FText::GetEmpty();
}

void UTGTravelSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UTGTravelSubsystem::HandlePostLoadMap);
	// 실행 파일에서 로딩 화면이 실제로 떴는지 기록
	if (IsMoviePlayerEnabled())
	{
		GetMoviePlayer()->OnMoviePlaybackStarted().AddWeakLambda(this, [this]()
		{
			UE_LOG(LogTGTravel, Log, TEXT("로딩 화면 시작"));
		});
		GetMoviePlayer()->OnMoviePlaybackFinished().AddWeakLambda(this, [this]()
		{
			UE_LOG(LogTGTravel, Log, TEXT("로딩 화면 끝 (불러오기 시작부터 %.2f초)"), TGTravel::Now() - PhaseStart);
		});
	}
}

void UTGTravelSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	if (IsMoviePlayerEnabled())
	{
		GetMoviePlayer()->OnMoviePlaybackStarted().RemoveAll(this);
		GetMoviePlayer()->OnMoviePlaybackFinished().RemoveAll(this);
	}
	RemoveScreen();
	Phase = EPhase::Idle;
	Super::Deinitialize();
}

TStatId UTGTravelSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTGTravelSubsystem, STATGROUP_Tickables);
}

UWorld* UTGTravelSubsystem::GetTickableGameObjectWorld() const
{
	// 월드 없이 엔진 프레임마다 틱함
	// 월드에 묶으면 PIE에서 새 맵을 처음 불러온 뒤 새 월드 틱에서 빠져 덮개가 안 걷힐 수 있고, 최대 기다림도 이 틱 안이라 같이 멈춤
	return nullptr;
}

void UTGTravelSubsystem::LoadResources()
{
	if (!InkMaterial)
	{
		if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TGTravel::InkMaterialPath))
		{
			InkMaterial = UMaterialInstanceDynamic::Create(Material, this);
		}
	}
	if (!RingTexture)
	{
		RingTexture = LoadObject<UTexture2D>(nullptr, TGTravel::RingTexturePath);
	}
	if (!TitleFont)
	{
		TitleFont = LoadObject<UFont>(nullptr, TGUI::TitleFontPath);
	}
}

void UTGTravelSubsystem::StartLeaving(UWorld* World, const FString& Level)
{
	using namespace TGTravel;
	LoadResources();
	TargetLevel = Level;
	PlaceName = GetPlaceName(Level);
	Phase = EPhase::Leaving;
	PhaseStart = Now();
	Epoch = PhaseStart;
	ReadyAt = -1.0;

	UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
	if (Viewport)
	{
		RemoveScreen();
		Screen = SNew(STGTravelScreen, PlaceName, TitleFont.Get(), InkMaterial.Get(), RingTexture.Get(), Epoch);
		// 덮는 동안 아래 메뉴 · 게임에 마우스가 닿지 않게 막음
		Screen->SetVisibility(EVisibility::Visible);
		Viewport->AddViewportWidgetContent(Screen.ToSharedRef(), ViewportZOrder);
		ApplyLook(0.0);
	}

	// 배경음 · 환경음은 덮이는 동안 줄어듦 (새 레벨에서 다시 커짐)
	if (UTGSoundSubsystem* Sound = World->GetSubsystem<UTGSoundSubsystem>())
	{
		Sound->FadeOutBackground(static_cast<float>(LeaveTotalSeconds));
	}
	BlockPlayerInput(World, true);
	UE_LOG(LogTGTravel, Log, TEXT("떠나기: %s → %s (%s)"), *World->GetMapName(), *Level, *PlaceName.ToString());

	if (!Viewport)
	{
		// 화면이 없으면(서버 등) 바로 옮김
		StartLoading();
	}
}

void UTGTravelSubsystem::StartLoading()
{
	using namespace TGTravel;
	Phase = EPhase::Loading;
	PhaseStart = Now();
	ApplyLook(0.0);

	// 실행 파일에서는 불러오는 동안 같은 그림의 로딩 화면을 띄움
	if (Screen.IsValid() && IsMoviePlayerEnabled())
	{
		TSharedRef<STGTravelScreen> LoadingScreen = SNew(STGTravelScreen, PlaceName, TitleFont.Get(), nullptr, RingTexture.Get(), Epoch);
		FTGTravelLook& Look = LoadingScreen->GetLook();
		Look.Ink = 1.f;
		Look.bSolid = true;
		Look.NameAlpha = PlaceName.IsEmpty() ? 0.f : 1.f;
		Look.NameRise = 1.f;
		Look.RingAlpha = 1.f;

		FLoadingScreenAttributes Attributes;
		Attributes.WidgetLoadingScreen = LoadingScreen;
		Attributes.bAutoCompleteWhenLoadingCompletes = true;
		Attributes.bMoviesAreSkippable = false;
		Attributes.MinimumLoadingScreenDisplayTime = -1.f;
		GetMoviePlayer()->SetupLoadingScreen(Attributes);
	}

	UWorld* World = GetGameInstance()->GetWorld();
	UE_LOG(LogTGTravel, Log, TEXT("불러오기: %s (로딩 화면 %s)"), *TargetLevel, IsMoviePlayerEnabled() ? TEXT("켬") : TEXT("없음 · 에디터"));
	UGameplayStatics::OpenLevel(World, FName(*TargetLevel));
}

void UTGTravelSubsystem::HandlePostLoadMap(UWorld* LoadedWorld)
{
	if (Phase != EPhase::Loading && Phase != EPhase::Leaving)
	{
		return;
	}
	if (!LoadedWorld || LoadedWorld->GetGameInstance() != GetGameInstance())
	{
		if (!LoadedWorld)
		{
			UE_LOG(LogTGTravel, Warning, TEXT("새 레벨을 불러오지 못함: %s"), *TargetLevel);
			StartRevealing(TEXT("불러오기 실패"));
		}
		return;
	}
	UE_LOG(LogTGTravel, Log, TEXT("도착: %s (불러오기 %.2f초, 월드 파티션 %s)"), *LoadedWorld->GetMapName(), TGTravel::Now() - PhaseStart,
		LoadedWorld->IsPartitionedWorld() ? TEXT("예") : TEXT("아니오"));
	Phase = EPhase::Arriving;
	PhaseStart = TGTravel::Now();
	ReadyAt = -1.0;
	LastWaitLog = PhaseStart;
	// 새 레벨의 플레이어는 새로 생겼으므로 다시 막음
	bInputBlocked = false;
	BlockPlayerInput(LoadedWorld, true);
	ApplyLook(0.0);
}

void UTGTravelSubsystem::Tick(float DeltaTime)
{
	using namespace TGTravel;
	const double Elapsed = (Now() - PhaseStart) * FMath::Max(CVarTravelTimeScale.GetValueOnGameThread(), 0.01f);
	switch (Phase)
	{
	case EPhase::Leaving:
		ApplyLook(Elapsed);
		if (Elapsed >= LeaveTotalSeconds)
		{
			StartLoading();
		}
		break;

	case EPhase::Loading:
		if (Elapsed >= LoadTimeoutSeconds)
		{
			UE_LOG(LogTGTravel, Warning, TEXT("%.0f초 동안 새 레벨이 오지 않아 걷어 냄: %s"), LoadTimeoutSeconds, *TargetLevel);
			StartRevealing(TEXT("시간 초과"));
		}
		break;

	case EPhase::Arriving:
	{
		ApplyLook(Elapsed);
		UWorld* World = GetGameInstance()->GetWorld();
		FString Waiting;
		const bool bReady = World && IsWorldReady(World, Elapsed, Waiting);
		if (bReady && ReadyAt < 0.0)
		{
			ReadyAt = Now();
			UE_LOG(LogTGTravel, Log, TEXT("주변 준비됨: 도착 %.2f초 뒤"), Elapsed);
		}
		else if (!bReady)
		{
			// 준비가 이어져야 함 (도착 직후 한 프레임만 비어 있다가 스트리밍 · 셰이더가 시작되는 경우)
			ReadyAt = -1.0;
			if (Now() - LastWaitLog >= 0.5)
			{
				LastWaitLog = Now();
				UE_LOG(LogTGTravel, Log, TEXT("기다리는 중 %.1f초: %s"), Elapsed, *Waiting);
			}
		}
		if (ReadyAt >= 0.0 && Elapsed >= ArriveMinSeconds && (Now() - ReadyAt) * CVarTravelTimeScale.GetValueOnGameThread() >= ArriveSettleSeconds)
		{
			StartRevealing(TEXT("준비됨"));
		}
		else if (Elapsed >= ArriveMaxSeconds)
		{
			StartRevealing(*FString::Printf(TEXT("최대 %.0f초 (남은 것: %s)"), ArriveMaxSeconds, *Waiting));
		}
		break;
	}

	case EPhase::Revealing:
		ApplyLook(Elapsed);
		if (Elapsed >= RevealInkStart + RevealInkSeconds)
		{
			Finish();
		}
		break;

	default:
		break;
	}
}

bool UTGTravelSubsystem::IsWorldReady(UWorld* World, double Elapsed, FString& Waiting) const
{
	TArray<FString> Items;
	if (World->HasStreamingLevelsToConsider())
	{
		Items.Add(TEXT("스트리밍 레벨"));
	}
	if (World->IsPartitionedWorld())
	{
		UWorldPartitionSubsystem* Partition = World->GetSubsystem<UWorldPartitionSubsystem>();
		if (Partition && !Partition->IsAllStreamingCompleted())
		{
			Items.Add(TEXT("월드 파티션"));
		}
	}
	if (Elapsed < TGTravel::ArriveTextureSeconds)
	{
		const int32 Wanting = IStreamingManager::Get().GetNumWantingResources();
		if (Wanting > 0)
		{
			Items.Add(FString::Printf(TEXT("텍스처 %d"), Wanting));
		}
	}
	if (const uint32 Precompiles = FShaderPipelineCache::NumPrecompilesRemaining())
	{
		Items.Add(FString::Printf(TEXT("PSO %u"), Precompiles));
	}
#if WITH_EDITOR
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		Items.Add(FString::Printf(TEXT("셰이더 %d"), GShaderCompilingManager->GetNumRemainingJobs()));
	}
#endif
	Waiting = FString::Join(Items, TEXT(", "));
	return Items.Num() == 0;
}

void UTGTravelSubsystem::StartRevealing(const TCHAR* Reason)
{
	Phase = EPhase::Revealing;
	PhaseStart = TGTravel::Now();
	UE_LOG(LogTGTravel, Log, TEXT("걷기 시작 (%s)"), Reason);
	if (Screen.IsValid())
	{
		// 걷히는 동안은 덮개가 입력을 받지 않아 아래 화면을 조작할 수 있음
		Screen->SetVisibility(EVisibility::HitTestInvisible);
	}
	BlockPlayerInput(GetGameInstance()->GetWorld(), false);
	ApplyLook(0.0);
}

void UTGTravelSubsystem::Finish()
{
	RemoveScreen();
	Phase = EPhase::Idle;
	UE_LOG(LogTGTravel, Log, TEXT("이동 연출 끝"));
}

void UTGTravelSubsystem::ApplyLook(double Elapsed)
{
	using namespace TGTravel;
	if (!Screen.IsValid())
	{
		return;
	}
	FTGTravelLook& Look = Screen->GetLook();
	const float NameMax = PlaceName.IsEmpty() ? 0.f : 1.f;
	float Progress = 1.f;
	float Reveal = 0.f;

	switch (Phase)
	{
	case EPhase::Leaving:
	{
		Progress = Smooth(Elapsed / LeaveInkSeconds);
		const float Name = EaseOut((Elapsed - LeaveNameStart) / LeaveNameSeconds);
		Look.Ink = Progress;
		Look.bSolid = Elapsed >= LeaveInkSeconds;
		Look.NameAlpha = NameMax * Name;
		Look.NameRise = Name;
		Look.RingAlpha = Name;
		break;
	}
	case EPhase::Loading:
	case EPhase::Arriving:
		Look.Ink = 1.f;
		Look.bSolid = true;
		Look.NameAlpha = NameMax;
		Look.NameRise = 1.f;
		Look.RingAlpha = 1.f;
		break;
	case EPhase::Revealing:
	{
		const float Fade = 1.f - Smooth(Elapsed / RevealNameSeconds);
		Reveal = EaseOut((Elapsed - RevealInkStart) / RevealInkSeconds);
		Progress = Reveal;
		Look.Ink = 1.f - Reveal;
		Look.bSolid = Elapsed < RevealInkStart;
		Look.NameAlpha = NameMax * Fade;
		Look.NameRise = 1.f;
		Look.RingAlpha = Fade;
		break;
	}
	default:
		break;
	}

	if (InkMaterial)
	{
		InkMaterial->SetScalarParameterValue(TEXT("Progress"), Progress);
		InkMaterial->SetScalarParameterValue(TEXT("Reveal"), Phase == EPhase::Revealing ? 1.f : 0.f);
	}
}

void UTGTravelSubsystem::BlockPlayerInput(UWorld* World, bool bBlock)
{
	if (bBlock == bInputBlocked || !World)
	{
		return;
	}
	APlayerController* PlayerController = World->GetFirstPlayerController();
	if (!PlayerController)
	{
		return;
	}
	PlayerController->SetIgnoreMoveInput(bBlock);
	PlayerController->SetIgnoreLookInput(bBlock);
	bInputBlocked = bBlock;
}

void UTGTravelSubsystem::RemoveScreen()
{
	if (!Screen.IsValid())
	{
		return;
	}
	if (UGameViewportClient* Viewport = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(Screen.ToSharedRef());
	}
	Screen.Reset();
}
