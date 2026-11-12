#include "MonsterSpawn/TGMonsterSpawnPool.h"

#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Enemy/EnemyCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "MonsterSpawn/TGMonsterLevelComponent.h"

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
		History->RegisterQuests(*Definitions);
	}
	History->RegisterQuests(*Table);
	for (const FName RowId : Table->GetRowNames())
	{
		const FTGMonsterSpawnRow* Row = Table->FindRow<FTGMonsterSpawnRow>(RowId, TEXT("BeginPlay"));
		if (!Row || !Row->bEnabled || Row->PoolId.IsNone() || Row->SpawnCount <= 0 || Row->MonsterClass.IsNull())
		{
			continue;
		}

		const bool bMatchesPool = PoolId.IsNone() ? ActorHasTag(Row->PoolId) : PoolId == Row->PoolId;
		if (bMatchesPool && History->Consume(*this, RowId))
		{
			SpawnGroup(RowId, *Row, *History);
		}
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

void ATGMonsterSpawnPool::SpawnGroup(FName RowId, const FTGMonsterSpawnRow& Row, UTGSpawnHistory& History)
{
	UClass* EnemyClass = Row.MonsterClass.LoadSynchronous();
	if (!EnemyClass || EnemyClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return;
	}

	const UCapsuleComponent* Capsule = EnemyClass->GetDefaultObject<AEnemyCharacter>()->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const float Spacing = 2.f * Radius + 12.f;
	const FBox Bounds = SpawnBox->CalcBounds(SpawnBox->GetComponentTransform()).GetBox();
	const FVector Center = Bounds.GetCenter();
	const FVector Extent = Bounds.GetExtent();
	const FRotator Facing(0.f, GetActorRotation().Yaw, 0.f);
	const FName ObjectiveId = Row.ObjectiveId.IsNone() ? RowId : Row.ObjectiveId;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(MonsterSpawnGround), false, this);
	FActorSpawnParameters Params;
	Params.bDeferConstruction = true;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
	TArray<AEnemyCharacter*> Spawned;

	auto TrySpawn = [&](double X, double Y)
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

		History.TrackEnemy(*Enemy, ObjectiveId);
		Spawned.Add(Enemy);
		Query.AddIgnoredActor(Enemy);
		if (!Enemy->GetController())
		{
			Enemy->SpawnDefaultController();
		}
	};

	TrySpawn(Center.X, Center.Y);
	const double MaxDistance = FVector2D(Extent.X, Extent.Y).Size();
	for (double Distance = Spacing; Distance <= MaxDistance && Spawned.Num() < Row.SpawnCount; Distance += Spacing)
	{
		const int32 Slots = FMath::FloorToInt(PI / FMath::Asin(Spacing / (2.0 * Distance)));
		for (int32 Index = 0; Index < Slots && Spawned.Num() < Row.SpawnCount; ++Index)
		{
			const double Angle = 2.0 * PI * Index / Slots;
			TrySpawn(Center.X + Distance * FMath::Cos(Angle), Center.Y + Distance * FMath::Sin(Angle));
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
