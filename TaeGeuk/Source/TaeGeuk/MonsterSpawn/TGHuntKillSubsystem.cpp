#include "MonsterSpawn/TGHuntKillSubsystem.h"

#include "Enemy/EnemyCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "MonsterSpawn/TGSpawnHistory.h"

void UTGHuntKillSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &ThisClass::WatchEnemy));
	for (TActorIterator<AEnemyCharacter> It(&InWorld); It; ++It)
	{
		WatchEnemy(*It);
	}
}

void UTGHuntKillSubsystem::WatchEnemy(AActor* Actor)
{
	if (AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Actor))
	{
		Enemy->OnTakeAnyDamage.AddUniqueDynamic(this, &ThisClass::OnDamage);
		Enemy->OnDied.AddUniqueDynamic(this, &ThisClass::OnDeath);
	}
}

void UTGHuntKillSubsystem::OnDamage(AActor* Actor, float Damage, const UDamageType* Type, AController* InstigatorController, AActor* Causer)
{
	AController* Controller = InstigatorController ? InstigatorController : (Causer ? Causer->GetInstigatorController() : nullptr);
	const APawn* Pawn = Cast<APawn>(Causer);
	if ((Controller && Controller->IsPlayerController()) || (Pawn && Pawn->IsPlayerControlled()))
	{
		PlayerDamaged.Add(Actor);
	}
	else
	{
		PlayerDamaged.Remove(Actor);
	}
}

void UTGHuntKillSubsystem::OnDeath(AEnemyCharacter* Enemy)
{
	if (PlayerDamaged.Remove(Enemy))
	{
		if (UTGSpawnHistory* History = GetWorld()->GetGameInstance()->GetSubsystem<UTGSpawnHistory>())
		{
			History->RecordHuntKill(*Enemy);
		}
	}
}

void UTGHuntKillSubsystem::Deinitialize()
{
	if (SpawnHandle.IsValid())
	{
		GetWorld()->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	Super::Deinitialize();
}
