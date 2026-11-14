#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TGQuestGuideSubsystem.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UWidgetComponent;

UCLASS()
class TAEGEUK_API UTGQuestGuideSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;

private:
	void UpdateGuide();
	void AddGroundRing(const FVector& Point, float Size);
	void UpdateTargetMarkers();

	UPROPERTY(Transient)
	TObjectPtr<AActor> VisualActor;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Rings;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Glow;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidgetComponent>> TargetMarkers;
	FTimerHandle UpdateTimer;
};
