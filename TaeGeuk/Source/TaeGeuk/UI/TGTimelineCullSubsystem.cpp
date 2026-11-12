// 맵 최적화용으로 추가한 코드
#include "UI/TGTimelineCullSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/LocalLightComponent.h"
#include "Components/TimelineComponent.h"
#include "ConvexVolume.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectHash.h"

DEFINE_LOG_CATEGORY_STATIC(LogTGTimelineCull, Log, All);

namespace TGTimelineCull
{
	static TAutoConsoleVariable<int32> CVarMode(
		TEXT("tg.TimelineCull"),
		1,
		TEXT("장식 Timeline 멈춤: 0 = 끔(모두 돎), 1 = 카메라 시야 밖에서 멈춤, 2 = 모두 멈춤(비용 측정용)"),
		ECVF_Default);

	static const TCHAR* const ClassNames[] =
	{
		TEXT("BP_Lantern_C"),
		TEXT("BP_Lantern_02_C"),
		TEXT("BP_Swaying_Chain_C"),
		TEXT("BP_Talisman_6_C"),
		TEXT("BP_Windmill_Blades_C"),
	};

	constexpr float RefreshInterval = 1.f;
	constexpr float ViewMargin = 500.f;
	constexpr float RenderTolerance = 0.2f;
	const FName LightTimelineName(TEXT("Flickering"));
	constexpr float LightMargin = 300.f;

	float GetLightDrawDistanceScale()
	{
		static IConsoleVariable* const CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.LightMaxDrawDistanceScale"));
		return CVar ? CVar->GetFloat() : 1.f;
	}
}

bool UTGTimelineCullSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTGTimelineCullSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	for (const TCHAR* const ClassName : TGTimelineCull::ClassNames)
	{
		TargetClassNames.Add(FName(ClassName));
	}
}

void UTGTimelineCullSubsystem::Deinitialize()
{
	ResumeAll();
	Targets.Reset();
	Super::Deinitialize();
}

void UTGTimelineCullSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const int32 Mode = TGTimelineCull::CVarMode.GetValueOnGameThread();
	if (Mode <= 0)
	{
		ResumeAll();
		return;
	}

	RefreshTimer -= DeltaTime;
	if (RefreshTimer <= 0.f)
	{
		RefreshTimer = TGTimelineCull::RefreshInterval;
		RefreshTargets();
	}

	TArray<FConvexVolume, TInlineAllocator<2>> Frustums;
	TArray<FVector, TInlineAllocator<2>> Origins;
	if (Mode == 1 && !GatherViews(Frustums, Origins))
	{
		ResumeAll();
		return;
	}
	const float LightScale = TGTimelineCull::GetLightDrawDistanceScale();

	for (const FTarget& Target : Targets)
	{
		const AActor* Owner = Target.Owner.Get();
		if (!Owner)
		{
			continue;
		}

		bool bVisible = false;
		bool bLightUsed = false;
		if (Mode == 1)
		{
			bVisible = Owner->WasRecentlyRendered(TGTimelineCull::RenderTolerance);
			for (const FConvexVolume& Frustum : Frustums)
			{
				if (bVisible)
				{
					break;
				}
				bVisible = Frustum.IntersectSphere(Target.Center, Target.Radius);
			}

			bLightUsed = Target.LightDrawDistance <= 0.f;
			const float Range = Target.LightDrawDistance * LightScale + TGTimelineCull::LightMargin;
			for (const FVector& Origin : Origins)
			{
				if (bLightUsed)
				{
					break;
				}
				bLightUsed = FVector::DistSquared(Origin, Target.LightCenter) < FMath::Square(Range);
			}
		}

		for (const TWeakObjectPtr<UTimelineComponent>& Weak : Target.Timelines)
		{
			if (UTimelineComponent* Timeline = Weak.Get())
			{
				SetPaused(Timeline, !bVisible);
			}
		}
		for (const TWeakObjectPtr<UTimelineComponent>& Weak : Target.LightTimelines)
		{
			if (UTimelineComponent* Timeline = Weak.Get())
			{
				SetPaused(Timeline, !bLightUsed);
			}
		}
	}
}

TStatId UTGTimelineCullSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTGTimelineCullSubsystem, STATGROUP_Tickables);
}

void UTGTimelineCullSubsystem::RefreshTargets()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TMap<AActor*, TArray<TWeakObjectPtr<UTimelineComponent>>> ByOwner;
	ForEachObjectOfClass(UTimelineComponent::StaticClass(), [&](UObject* Object)
	{
		UTimelineComponent* Timeline = static_cast<UTimelineComponent*>(Object);
		AActor* Owner = Timeline->GetOwner();
		if (Owner && Owner->GetWorld() == World && TargetClassNames.Contains(Owner->GetClass()->GetFName()))
		{
			ByOwner.FindOrAdd(Owner).Add(Timeline);
		}
	}, true, RF_ClassDefaultObject | RF_ArchetypeObject, EInternalObjectFlags::Garbage);

	Targets.Reset(ByOwner.Num());
	for (TPair<AActor*, TArray<TWeakObjectPtr<UTimelineComponent>>>& Pair : ByOwner)
	{
		FTarget& Target = Targets.AddDefaulted_GetRef();
		Target.Owner = Pair.Key;

		FVector Extent;
		Pair.Key->GetActorBounds(false, Target.Center, Extent, true);
		float LightRadius = 0.f;
		const ULocalLightComponent* MainLight = nullptr;
		TInlineComponentArray<ULocalLightComponent*> Lights(Pair.Key);
		for (const ULocalLightComponent* Light : Lights)
		{
			LightRadius = FMath::Max(LightRadius, Light->AttenuationRadius);
			MainLight = MainLight ? MainLight : Light;
		}
		Target.Radius = Extent.Size() + LightRadius + TGTimelineCull::ViewMargin;

		const bool bSplitLight = Lights.Num() == 1;
		if (bSplitLight)
		{
			Target.LightCenter = MainLight->GetComponentLocation();
			Target.LightDrawDistance = MainLight->MaxDrawDistance;
		}
		for (const TWeakObjectPtr<UTimelineComponent>& Weak : Pair.Value)
		{
			const bool bLightOnly = bSplitLight && Weak.IsValid() && Weak->GetFName() == TGTimelineCull::LightTimelineName;
			(bLightOnly ? Target.LightTimelines : Target.Timelines).Add(Weak);
		}
	}
	UE_LOG(LogTGTimelineCull, Verbose, TEXT("장식 Timeline 대상 %d개, 멈춤 %d개"), Targets.Num(), PausedTimelines.Num());
}

bool UTGTimelineCullSubsystem::GatherViews(TArray<FConvexVolume, TInlineAllocator<2>>& OutFrustums, TArray<FVector, TInlineAllocator<2>>& OutOrigins) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	float AspectRatio = 16.f / 9.f;
	if (const UGameViewportClient* Viewport = World->GetGameViewport())
	{
		FVector2D Size;
		Viewport->GetViewportSize(Size);
		if (Size.X > 0.f && Size.Y > 0.f)
		{
			AspectRatio = Size.X / Size.Y;
		}
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		if (!Controller || !Controller->IsLocalController() || !Controller->PlayerCameraManager)
		{
			continue;
		}
		FMinimalViewInfo View = Controller->PlayerCameraManager->GetCameraCacheView();
		View.AspectRatio = AspectRatio;
		FMatrix ViewMatrix;
		FMatrix ProjectionMatrix;
		FMatrix ViewProjectionMatrix;
		UGameplayStatics::GetViewProjectionMatrix(View, ViewMatrix, ProjectionMatrix, ViewProjectionMatrix);
		GetViewFrustumBounds(OutFrustums.AddDefaulted_GetRef(), ViewProjectionMatrix, false);
		OutOrigins.Add(View.Location);
	}
	return OutFrustums.Num() > 0;
}

void UTGTimelineCullSubsystem::SetPaused(UTimelineComponent* Timeline, bool bPause)
{
	if (bPause)
	{
		if (Timeline->IsComponentTickEnabled())
		{
			Timeline->SetComponentTickEnabled(false);
			PausedTimelines.Add(Timeline);
		}
	}
	else if (PausedTimelines.Remove(Timeline) > 0 && Timeline->IsPlaying())
	{
		Timeline->SetComponentTickEnabled(true);
	}
}

void UTGTimelineCullSubsystem::ResumeAll()
{
	for (const TWeakObjectPtr<UTimelineComponent>& Weak : PausedTimelines)
	{
		UTimelineComponent* Timeline = Weak.Get();
		if (Timeline && Timeline->IsPlaying())
		{
			Timeline->SetComponentTickEnabled(true);
		}
	}
	PausedTimelines.Reset();
}
