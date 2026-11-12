#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TGFieldExitSubsystem.generated.h"

class ABlockingVolume;

UCLASS()
class UTGFieldExitSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;
private:
	void UpdateExit();
	UFUNCTION()
	void Entered(AActor* Exit, AActor* Other);
	TWeakObjectPtr<ABlockingVolume> OpenExit;
	FTimerHandle CheckTimer;
	bool bTravelling = false;
};
