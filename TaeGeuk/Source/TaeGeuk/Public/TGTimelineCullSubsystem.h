// 맵 최적화용으로 추가한 코드
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TGTimelineCullSubsystem.generated.h"

class UTimelineComponent;
struct FConvexVolume;

UCLASS()
class TAEGEUK_API UTGTimelineCullSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	struct FTarget
	{
		TWeakObjectPtr<AActor> Owner;
		TArray<TWeakObjectPtr<UTimelineComponent>> Timelines;
		TArray<TWeakObjectPtr<UTimelineComponent>> LightTimelines;
		FVector Center = FVector::ZeroVector;
		float Radius = 0.f;
		FVector LightCenter = FVector::ZeroVector;
		float LightDrawDistance = 0.f;
	};

	void RefreshTargets();
	bool GatherViews(TArray<FConvexVolume, TInlineAllocator<2>>& OutFrustums, TArray<FVector, TInlineAllocator<2>>& OutOrigins) const;
	void SetPaused(UTimelineComponent* Timeline, bool bPause);
	void ResumeAll();

	TSet<FName> TargetClassNames;
	TArray<FTarget> Targets;
	TSet<TWeakObjectPtr<UTimelineComponent>> PausedTimelines;
	float RefreshTimer = 0.f;
};
