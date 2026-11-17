#include "MonsterSpawn/TGQuestGuideSubsystem.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "InstancedFoliageActor.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MonsterSpawn/TGPracticeYard.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "MonsterSpawn/TGVillageTutorialExit.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

void UTGQuestGuideSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (World.GetNetMode() == NM_DedicatedServer || !World.GetGameInstance())
	{
		return;
	}

	VisualActor = World.SpawnActor<AActor>();
	if (!VisualActor)
	{
		return;
	}
	VisualActor->SetActorEnableCollision(false);
	Rings = NewObject<UInstancedStaticMeshComponent>(VisualActor, TEXT("QuestGuideRings"));
	VisualActor->AddInstanceComponent(Rings);
	VisualActor->SetRootComponent(Rings);
	Rings->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rings->SetCanEverAffectNavigation(false);
	Rings->SetCastShadow(false);
	Rings->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	Rings->RegisterComponent();

	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Taegeuk/VFX/Quest/M_QuestFirefly.M_QuestFirefly"));
	if (Material)
	{
		Glow = UMaterialInstanceDynamic::Create(Material, VisualActor);

		Rings->SetMaterial(0, Glow);
	}
	World.GetTimerManager().SetTimer(UpdateTimer, this, &ThisClass::UpdateGuide, 0.25f, true);
	UpdateGuide();
}

void UTGQuestGuideSubsystem::AddGroundRing(const FVector& Point, float Size)
{
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	FNavLocation Floor;
	if (!Nav || !Nav->ProjectPointToNavigation(Point, Floor, FVector(150, 150, 1200))
		|| FVector::DistSquared2D(Point, Floor.Location) > FMath::Square(10.f))
	{
		return;
	}

	FCollisionQueryParams Query(SCENE_QUERY_STAT(QuestGuideGround), true);
	Query.AddIgnoredActor(VisualActor);
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		Query.AddIgnoredActor(*It);
	}
	for (TActorIterator<AInstancedFoliageActor> It(GetWorld()); It; ++It)
	{
		Query.AddIgnoredActor(*It);
	}

	// 보행 지면 바로 위에서만 검사해 머리, 울타리, 풀 윗면에 빛이 붙지 않게 한다.
	const FVector Start = Floor.Location + FVector(0, 0, 25.f);
	const FVector End = Floor.Location - FVector(0, 0, 45.f);
	for (int32 Attempt = 0; Attempt < 8; ++Attempt)
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Query))
		{
			return;
		}
		if (Hit.bStartPenetrating || Cast<UHierarchicalInstancedStaticMeshComponent>(Hit.GetComponent())
			|| Hit.ImpactNormal.Z < 0.65f || FMath::Abs(Hit.ImpactPoint.Z - Floor.Location.Z) > 35.f)
		{
			Query.AddIgnoredComponent(Hit.GetComponent());
			continue;
		}
		Rings->AddInstance(FTransform(FQuat::Identity,
			Hit.ImpactPoint + Hit.ImpactNormal * (Size * 0.5f), FVector(Size / 100.f)), true);
		return;
	}
}

void UTGQuestGuideSubsystem::UpdateGuide()
{
	if (!IsValid(VisualActor) || !Rings)
	{
		return;
	}
	Rings->ClearInstances();
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	UTGSpawnHistory* History = GetWorld()->GetGameInstance()->GetSubsystem<UTGSpawnHistory>();
	if (!Player || !History)
	{
		return;
	}
	if (Glow)
	{
		Glow->SetVectorParameterValue(TEXT("GlowColor"), FLinearColor(1.f, 0.32f, 0.01f) * (600.f + 40.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.f)));
	}

	auto HasState = [History](FName Id, ETGHuntQuestState State)
	{
		FTGHuntQuestProgress Progress;
		return History->GetQuestProgress(Id, Progress) && Progress.State == State;
	};

	TArray<FVector> Targets;
	TArray<FVector> PortalTargets;
	if (HasState(TEXT("PracticeTalk"), ETGHuntQuestState::Active))
	{
		for (TActorIterator<ATGPracticeYard> It(GetWorld()); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("PracticeTargetOnly")))
			{
				Targets.Add(It->GetElderGuideLocation());
			}
		}
	}
	else if (HasState(TEXT("PracticeCombo"), ETGHuntQuestState::Active)
		|| HasState(TEXT("PracticeParry"), ETGHuntQuestState::Active)
		|| HasState(TEXT("PracticeDodge"), ETGHuntQuestState::Active)
		|| HasState(TEXT("PracticeGourd"), ETGHuntQuestState::Active))
	{
		for (TActorIterator<ATGPracticeYard> It(GetWorld()); It; ++It)
		{
			Targets.Add(It->GetActorLocation());
		}
	}
	if (Targets.IsEmpty() && (History->WasPracticeSkipped()
		|| HasState(TEXT("PracticeGourd"), ETGHuntQuestState::Completed)))
	{
		for (TActorIterator<ATGVillageTutorialExit> It(GetWorld()); It; ++It)
		{
			Targets.Add(It->GetActorLocation());
			PortalTargets.Add(It->GetActorLocation());
		}
	}
	if (HasState(TEXT("NewRow"), ETGHuntQuestState::Completed))
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(TEXT("Quest.FieldExit")))
			{
				FVector Center, Extent;
				It->GetActorBounds(false, Center, Extent);
				Targets.Add(Center);
				PortalTargets.Add(Center);
			}
		}
	}
	if (Targets.IsEmpty())
	{
		return;
	}
	Targets.Sort([Player](const FVector& A, const FVector& B)
	{
		return FVector::DistSquared(A, Player->GetActorLocation()) < FVector::DistSquared(B, Player->GetActorLocation());
	});
	for (const FVector& Point : Targets)
	{
		// 빛 크기(cm): 몇 m만 떨어져도 점으로 사라져서 두 배쯤 키움 (UI QA 11/16)
		AddGroundRing(Point, 14.f);
		AddGroundRing(Point + FVector(26, 14, 0), 7.f);
		AddGroundRing(Point + FVector(-22, -18, 0), 9.f);
	}
	for (const FVector& Portal : PortalTargets)
	{
		// 지름 2m 안에 작은 빛을 간격 있게 분산한다.
		for (int32 Index = 0; Index < 24; ++Index)
		{
			const float Angle = 2.f * PI * Index / 24.f;
			AddGroundRing(Portal + FVector(FMath::Cos(Angle) * 98.f, FMath::Sin(Angle) * 98.f, 0.f), 8.f);
		}
		for (int32 Index = 0; Index < 16; ++Index)
		{
			const float Radius = 70.f * FMath::Sqrt((Index + 0.5f) / 16.f);
			const float Angle = Index * 2.39996323f;
			AddGroundRing(Portal + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f), 6.f);
		}
	}
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	FNavLocation Destination;
	if (!Nav || !Nav->ProjectPointToNavigation(Targets[0], Destination, FVector(400, 400, 1200)))
	{
		return;
	}
	UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(this, Player->GetActorLocation(), Destination.Location, Player);
	if (!Path || !Path->IsValid() || Path->IsPartial())
	{
		return;
	}
	float UntilNext = 150.f;
	int32 Count = 0;
	for (int32 Index = 1; Index < Path->PathPoints.Num() && Count < 60; ++Index)
	{
		const FVector Start = Path->PathPoints[Index - 1];
		const FVector Delta = Path->PathPoints[Index] - Start;
		const float Length = Delta.Size();
		while (UntilNext < Length && Count < 60)
		{
			const FVector Position = Start + Delta.GetSafeNormal() * UntilNext;
			AddGroundRing(Position, 10.f);
			AddGroundRing(Position + FVector(16, -12, 0), 5.f);
			UntilNext += 200.f;
			++Count;
		}
		UntilNext -= Length;
	}
}

void UTGQuestGuideSubsystem::Deinitialize()
{
	GetWorld()->GetTimerManager().ClearTimer(UpdateTimer);
	if (IsValid(VisualActor)) { VisualActor->Destroy(); }
	Super::Deinitialize();
}
