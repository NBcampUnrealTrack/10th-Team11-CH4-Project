// 맵 최적화용으로 추가한 코드
#include "UI/TGMapOptimizeLibrary.h"

#if WITH_EDITOR
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FoliageType.h"
#include "InstancedFoliage.h"
#include "InstancedFoliageActor.h"

FString UTGMapOptimizeLibrary::RemoveUnseenFoliage(UObject* WorldContextObject, FVector2D AreaMin, FVector2D AreaMax, float MarginCm, bool bDryRun)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (!World)
	{
		return TEXT("월드 없음");
	}

	struct FCount
	{
		int64 Total = 0;
		int64 Removed = 0;
	};
	TMap<FString, FCount> Counts;
	int32 ChangedActors = 0;

	for (TActorIterator<AInstancedFoliageActor> It(World); It; ++It)
	{
		AInstancedFoliageActor* FoliageActor = *It;
		bool bChanged = false;
		FoliageActor->ForEachFoliageInfo([&](UFoliageType* FoliageType, FFoliageInfo& Info)
		{
			const UObject* Source = FoliageType ? FoliageType->GetSource() : nullptr;
			FCount& Count = Counts.FindOrAdd(Source ? Source->GetName() : (FoliageType ? FoliageType->GetName() : TEXT("?")));
			Count.Total += Info.Instances.Num();

			const int32 CullCm = FoliageType ? FoliageType->CullDistance.Max : 0;
			if (CullCm <= 0)
			{
				return true;
			}
			const double Limit = static_cast<double>(CullCm) + MarginCm;

			TArray<int32> ToRemove;
			for (int32 Index = 0; Index < Info.Instances.Num(); ++Index)
			{
				const FVector& Location = Info.Instances[Index].Location;
				const double DX = FMath::Max3(AreaMin.X - Location.X, 0.0, Location.X - AreaMax.X);
				const double DY = FMath::Max3(AreaMin.Y - Location.Y, 0.0, Location.Y - AreaMax.Y);
				if (DX * DX + DY * DY > Limit * Limit)
				{
					ToRemove.Add(Index);
				}
			}
			Count.Removed += ToRemove.Num();

			if (!bDryRun && ToRemove.Num() > 0)
			{
				if (!bChanged)
				{
					FoliageActor->Modify();
					bChanged = true;
				}
				Info.RemoveInstances(ToRemove, true);
			}
			return true;
		});
		if (bChanged)
		{
			++ChangedActors;
		}
	}

	int64 Total = 0;
	int64 Removed = 0;
	TArray<FString> Lines;
	for (const TPair<FString, FCount>& Pair : Counts)
	{
		Total += Pair.Value.Total;
		Removed += Pair.Value.Removed;
		Lines.Add(FString::Printf(TEXT("%s %lld/%lld"), *Pair.Key, Pair.Value.Removed, Pair.Value.Total));
	}
	Lines.Sort();
	Lines.Insert(FString::Printf(TEXT("합계 %lld/%lld, 바뀐 폴리지 액터 %d개%s"), Removed, Total, ChangedActors, bDryRun ? TEXT(" (세기만 함)") : TEXT("")), 0);
	return FString::Join(Lines, TEXT("\n"));
}
#endif
