#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Components/WidgetComponent.h"
#include "MonsterSpawn/TGPracticeYard.h"
#include "Engine/StaticMesh.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "Kismet/GameplayStatics.h"
#include "MonsterSpawn/TGSpawnHistory.h"

namespace
{
class FQuestGuideCheck : public IAutomationLatentCommand
{
public:
	explicit FQuestGuideCheck(FAutomationTestBase& InTest) : Test(InTest) {}
	virtual bool Update() override
	{
		if (FPlatformTime::Seconds() - Started > 60)
		{
			Test.AddError(TEXT("Quest guide timed out"));
			return true;
		}
		UWorld* World = nullptr;
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
		}
		if (!World || !World->GetGameInstance() || !UGameplayStatics::GetPlayerPawn(World, 0)) { return false; }
		if (UGameplayStatics::GetCurrentLevelName(World) != TEXT("L_VillageWorld"))
		{
			Test.AddError(TEXT("Requires village map"));
			return true;
		}
		if (World->GetTimeSeconds() < NextCheck) { return false; }
		UInstancedStaticMeshComponent* Rings = nullptr;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			UInstancedStaticMeshComponent* Candidate = It->FindComponentByClass<UInstancedStaticMeshComponent>();
			if (Candidate && Candidate->GetFName() == TEXT("QuestGuideRings")) { Rings = Candidate; break; }
		}
		if (!Rings || Rings->GetInstanceCount() == 0) { return false; }
		UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(World);
		if (!Test.TestNotNull(TEXT("Walkable ground exists"), Nav)) { return true; }
		for (int32 Index = 0; Index < Rings->GetInstanceCount(); ++Index)
		{
			FTransform Transform;
			Rings->GetInstanceTransform(Index, Transform, true);
			FNavLocation Floor;
			if (!Test.TestTrue(TEXT("Every light is within 40 cm of walkable ground"),
				Nav->ProjectPointToNavigation(Transform.GetLocation(), Floor, FVector(150, 150, 1200))
				&& FMath::Abs(Transform.GetLocation().Z - Floor.Location.Z) <= 40.f)) { return true; }
		}
		Test.AddInfo(FString::Printf(TEXT("Guide phase %d: %d ground markers"), Phase, Rings->GetInstanceCount()));
		if (!Test.TestTrue(TEXT("Firefly mesh replaces plane"), Rings->GetStaticMesh() && Rings->GetStaticMesh()->GetName() == TEXT("Sphere"))) { return true; }
		if (Phase > 0)
		{
			int32 Targets = 0;
			for (TActorIterator<ATGPracticeYard> It(World); It; ++It)
			{
				++Targets;
				UWidgetComponent* Marker = It->FindComponentByClass<UWidgetComponent>();
				if (!Test.TestTrue(TEXT("Practice triangle follows tutorial state"), Marker && Marker->IsVisible() == (Phase == 1))) { return true; }
			}
			if (!Test.TestEqual(TEXT("All three practice targets"), Targets, 3)) { return true; }
		}
		if (Phase == 2) { return true; }
		UTGSpawnHistory* History = World->GetGameInstance()->GetSubsystem<UTGSpawnHistory>();
		if (Phase == 0)
		{
			if (!Test.TestTrue(TEXT("Chief dialogue advances"), History->RecordPracticeAction(TEXT("PracticeTalk")))) { return true; }
		}
		else
		{
			History->SkipPractice();
		}
		++Phase;
		NextCheck = World->GetTimeSeconds() + 1.0;
		return false;
	}
private:
	FAutomationTestBase& Test;
	int32 Phase = 0;
	double NextCheck = 1.0;
	double Started = FPlatformTime::Seconds();
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTGQuestGuideTest, "TaeGeuk.Quest.Guidance", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FTGQuestGuideTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FQuestGuideCheck(*this));
	return true;
}
#endif
