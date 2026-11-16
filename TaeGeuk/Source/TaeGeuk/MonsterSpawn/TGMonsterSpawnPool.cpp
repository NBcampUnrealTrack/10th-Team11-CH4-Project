#include "MonsterSpawn/TGMonsterSpawnPool.h"

#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Enemy/EnemyCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "MonsterSpawn/TGMonsterLevelComponent.h"

void FTGMonsterSpawnRow::PostSerialize(const FArchive& Ar)
{
	if (!Ar.IsLoading())
	{
		return;
	}
	if (!MonsterClass_DEPRECATED.IsNull())
	{
		MonsterClasses.AddUnique(MonsterClass_DEPRECATED);	
		MonsterClass_DEPRECATED.Reset();
	}
	for (const auto& Reference : AdditionalMonsterClasses_DEPRECATED)
	{
		if (!Reference.IsNull())
		{
			MonsterClasses.AddUnique(Reference);
		}
	}
	AdditionalMonsterClasses_DEPRECATED.Reset();
}

ATGMonsterSpawnPool::ATGMonsterSpawnPool()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SpawnPoint")));

	SpawnBox = CreateDefaultSubobject<UBoxComponent>(TEXT("SpawnBox"));
	SpawnBox->SetupAttachment(GetRootComponent());
	SpawnBox->InitBoxExtent(FVector(450.0, 450.0, 200.0));
	SpawnBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpawnBox->SetGenerateOverlapEvents(false);
	SpawnBox->SetCanEverAffectNavigation(false);
	SpawnBox->SetHiddenInGame(true);

	QuestTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(
		TEXT("/Game/Taegeuk/Quest/DT_HuntQuests.DT_HuntQuests")));
	SpawnTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(
		TEXT("/Game/Taegeuk/AI/MonsterSpawn/DT_MonsterSpawnOffsets.DT_MonsterSpawnOffsets")));
}

void ATGMonsterSpawnPool::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() == NM_Client || !GetGameInstance())
	{
		return;
	}

	const UDataTable* Table = SpawnTable.LoadSynchronous();
	if (!Table || Table->GetRowStruct() != FTGMonsterSpawnRow::StaticStruct())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s needs a TGMonsterSpawnRow table."), *GetPathName());
		return;
	}

	UTGSpawnHistory* History = GetGameInstance()->GetSubsystem<UTGSpawnHistory>();
	if (const UDataTable* Definitions = QuestTable.LoadSynchronous())
	{
		History->RegisterQuests(*Definitions, Table);
	}
	else
	{
		History->RegisterQuests(*Table);
	}
	for (const FName RowId : Table->GetRowNames())
	{
		const FTGMonsterSpawnRow* Row = Table->FindRow<FTGMonsterSpawnRow>(RowId, TEXT("BeginPlay"));
		if (!Row || !Row->bEnabled || Row->PoolId.IsNone() || Row->SpawnCount <= 0 || Row->MonsterClasses.IsEmpty())
		{
			continue;
		}

		const bool bMatchesPool = PoolId.IsNone() ? ActorHasTag(Row->PoolId) : PoolId == Row->PoolId;
		if (bMatchesPool)
		{
			WaitingRows.Add(RowId);
		}
	}
	History->OnQuestChanged.AddUniqueDynamic(this, &ATGMonsterSpawnPool::OnRoundQuestChanged);
	CheckRoundStarts();
}

void ATGMonsterSpawnPool::OnRoundQuestChanged(FName QuestId, FTGHuntQuestProgress Progress)
{
	if (Progress.State == ETGHuntQuestState::Completed || Progress.State == ETGHuntQuestState::Active)
	{
		CheckRoundStarts();
	}
}

void ATGMonsterSpawnPool::CheckRoundStarts()
{
	const UDataTable* Table = SpawnTable.Get();
	UTGSpawnHistory* History = GetGameInstance()->GetSubsystem<UTGSpawnHistory>();
	if (!Table || !History)
	{
		return;
	}
	for (const FName RowId : WaitingRows.Array())
	{
		const FTGMonsterSpawnRow* Row = Table->FindRow<FTGMonsterSpawnRow>(RowId, TEXT("CheckRoundStarts"));
		if (!Row || !WaitingRows.Contains(RowId))
		{
			continue;
		}
		FTGHuntQuestProgress Current;
		if (History->GetQuestProgress(RowId, Current) && Current.State != ETGHuntQuestState::Active)
		{
			continue;
		}
		FTGHuntQuestProgress Previous;
		if (!Row->PrerequisiteQuest.IsNone() && (!History->GetQuestProgress(Row->PrerequisiteQuest, Previous)
			|| Previous.State != ETGHuntQuestState::Completed))
		{
			continue;
		}
		WaitingRows.Remove(RowId);
		const UDataTable* Definitions = QuestTable.Get();
		const FTGHuntQuestRow* Quest = Definitions ? Definitions->FindRow<FTGHuntQuestRow>(RowId, TEXT("RoundDelay"), false) : nullptr;
		if (Row->PrerequisiteQuest.IsNone() && (!Quest || Quest->PrerequisiteQuest.IsNone()))
		{
			StartRow(RowId);
		}
		else
		{
			FTimerHandle Timer;
			GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateUObject(this, &ATGMonsterSpawnPool::StartRow, RowId), 5.0f, false);
		}
	}
}

void ATGMonsterSpawnPool::StartRow(FName RowId)
{
	const UDataTable* Table = SpawnTable.Get();
	const FTGMonsterSpawnRow* Row = Table ? Table->FindRow<FTGMonsterSpawnRow>(RowId, TEXT("StartRow")) : nullptr;
	UTGSpawnHistory* History = GetGameInstance()->GetSubsystem<UTGSpawnHistory>();
	FTGHuntQuestProgress Progress;
	if (History && History->GetQuestProgress(RowId, Progress) && Progress.State != ETGHuntQuestState::Active)
	{
		return;
	}
	if (Row && History && History->Consume(*this, *Table, RowId))
	{
		SpawnGroup(RowId, *Row);
	}
}

bool ATGMonsterSpawnPool::ContainsCapsule(const FVector& Center, float Radius, float HalfHeight) const
{
	const FTransform Transform = SpawnBox->GetComponentTransform();
	const FVector Scale = Transform.GetScale3D().GetAbs();
	const FVector LocalCenter = Transform.InverseTransformPosition(Center);
	const FVector Extent = SpawnBox->GetUnscaledBoxExtent();
	const FVector LocalUp = Transform.InverseTransformVectorNoScale(FVector::UpVector);
	const double Segment = FMath::Max(0.f, HalfHeight - Radius);

	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		const double NormalZ = LocalUp[Axis];
		const double Clearance = (Extent[Axis] - FMath::Abs(LocalCenter[Axis])) * Scale[Axis];
		if (Clearance < Radius + Segment * FMath::Abs(NormalZ))
		{
			return false;
		}
	}
	return true;
}

void ATGMonsterSpawnPool::SpawnGroup(FName RowId, const FTGMonsterSpawnRow& Row)
{
	TArray<UClass*> Classes;
	for (const auto& Reference : Row.MonsterClasses)
	{
		UClass* Class = Reference.LoadSynchronous();
		if (Class && !Class->HasAnyClassFlags(CLASS_Abstract))
		{
			Classes.AddUnique(Class);
		}
	}
	if (Classes.IsEmpty())
	{
		return;
	}

	const FBox Bounds = SpawnBox->CalcBounds(SpawnBox->GetComponentTransform()).GetBox();

	const FRotator Facing(0.f, GetActorRotation().Yaw, 0.f);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(MonsterSpawnGround), false, this);
	FActorSpawnParameters Params;
	Params.bDeferConstruction = true;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
	TArray<AEnemyCharacter*> Spawned;

	auto TrySpawn = [&](UClass* EnemyClass, double X, double Y, float Radius, float HalfHeight)
	{
		FHitResult Ground;
		if (!GetWorld()->LineTraceSingleByChannel(Ground, FVector(X, Y, Bounds.Max.Z), FVector(X, Y, Bounds.Min.Z), ECC_Pawn, Query)
			|| Ground.ImpactNormal.Z < 0.7f || Cast<APawn>(Ground.GetActor()))
		{
			return;
		}

		const FVector Position = Ground.ImpactPoint + FVector::UpVector * (HalfHeight + 2.f);
		if (!ContainsCapsule(Position, Radius, HalfHeight))
		{
			return;
		}

		AEnemyCharacter* Enemy = GetWorld()->SpawnActor<AEnemyCharacter>(EnemyClass, Position, Facing, Params);
		if (!IsValid(Enemy))
		{
			return;
		}

		UTGMonsterLevelComponent* Level = NewObject<UTGMonsterLevelComponent>(Enemy);
		const int32 MinLevel = FMath::Max(1, Row.MinMonsterLevel);
		const int32 MaxLevel = FMath::Max(MinLevel, Row.MaxMonsterLevel);
		Level->MonsterLevel = FMath::RandRange(MinLevel, MaxLevel);
		Enemy->AddInstanceComponent(Level);
		Level->RegisterComponent();
		Enemy->FinishSpawning(FTransform(Facing, Position));
		if (!IsValid(Enemy))
		{
			return;
		}

		const UCapsuleComponent* SpawnedCapsule = Enemy->GetCapsuleComponent();
		if (!ContainsCapsule(SpawnedCapsule->GetComponentLocation(), SpawnedCapsule->GetScaledCapsuleRadius(), SpawnedCapsule->GetScaledCapsuleHalfHeight()))
		{
			Enemy->Destroy();
			return;
		}

		Spawned.Add(Enemy);
		Query.AddIgnoredActor(Enemy);
		if (!Enemy->GetController())
		{
			Enemy->SpawnDefaultController();
		}
	};

	for (int32 Index = 0; Index < Row.SpawnCount; ++Index)
	{
		UClass* EnemyClass = Classes[FMath::RandRange(0, Classes.Num() - 1)];
		const UCapsuleComponent* Capsule = EnemyClass->GetDefaultObject<AEnemyCharacter>()->GetCapsuleComponent();
		const int32 PreviousCount = Spawned.Num();
		for (int32 Attempt = 0; Attempt < 96 && Spawned.Num() == PreviousCount; ++Attempt)
		{
			const double X = FMath::FRandRange(Bounds.Min.X, Bounds.Max.X);
			const double Y = FMath::FRandRange(Bounds.Min.Y, Bounds.Max.Y);
			TrySpawn(EnemyClass, X, Y, Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
		}
	}

	if (Spawned.Num() < Row.SpawnCount)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: %s spawned %d/%d inside the spawn box."), *GetPathName(), *RowId.ToString(), Spawned.Num(), Row.SpawnCount);
	}
	for (AEnemyCharacter* Enemy : Spawned)
	{
		if (IsValid(Enemy))
		{
			OnPoolMonsterSpawned(RowId, Enemy);
		}
	}
}
