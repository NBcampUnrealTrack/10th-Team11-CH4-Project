#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TGHuntKillSubsystem.generated.h"

class AEnemyCharacter;

UCLASS()
class TAEGEUK_API UTGHuntKillSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	void WatchEnemy(AActor* Actor);

	UFUNCTION()
	void OnDamage(AActor* Actor, float Damage, const UDamageType* Type, AController* InstigatorController, AActor* Causer);

	UFUNCTION()
	void OnDeath(AEnemyCharacter* Enemy);

	FDelegateHandle SpawnHandle;
	TSet<TWeakObjectPtr<AActor>> PlayerDamaged;
};
