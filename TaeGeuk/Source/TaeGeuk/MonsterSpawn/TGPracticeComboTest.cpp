#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "MonsterSpawn/TGPracticeYard.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTGPracticeComboTest, "TaeGeuk.Practice.ComboTransitions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTGPracticeComboTest::RunTest(const FString& Parameters)
{
	FTGPracticeComboProgress Combo;
	TestFalse(TEXT("First hit is not completion"), Combo.RecordHit(0, 10, 0.0, 2.0));
	TestFalse(TEXT("Duplicate first hit is ignored"), Combo.RecordHit(0, 10, 0.1, 2.0));
	TestFalse(TEXT("Dash to basic montage preserves first hit"), Combo.RecordHit(1, 11, 0.5, 2.5));
	TestTrue(TEXT("Third hit on a new montage completes"), Combo.RecordHit(2, 12, 1.0, 3.0));
	TestFalse(TEXT("Duplicate final hit cannot complete twice"), Combo.RecordHit(2, 12, 1.1, 3.0));

	Combo = {};
	Combo.RecordHit(0, 20, 0.0, 2.0);
	Combo.RecordHit(1, 20, 0.5, 2.5);
	TestTrue(TEXT("Sections in one montage still complete"), Combo.RecordHit(2, 20, 1.0, 3.0));

	Combo = {};
	Combo.RecordHit(0, 30, 0.0, 1.0);
	TestFalse(TEXT("Missing second hit cannot complete"), Combo.RecordHit(2, 31, 0.5, 2.0));
	Combo = {};
	Combo.RecordHit(0, 40, 0.0, 1.0);
	Combo.RecordHit(1, 41, 2.0, 3.0);
	TestFalse(TEXT("Expired chain cannot complete"), Combo.RecordHit(2, 42, 2.5, 4.0));
	Combo = {};
	Combo.RecordHit(0, 50, 0.0, 2.0);
	Combo.RecordHit(1, 51, 0.5, 2.5);
	Combo.RecordHit(0, 52, 1.0, 3.0);
	TestFalse(TEXT("New first hit resets prior chain"), Combo.RecordHit(2, 53, 1.5, 3.5));
	TestFalse(TEXT("Invalid attack is ignored"), Combo.RecordHit(INDEX_NONE, 54, 1.6, 3.5));
	return true;
}
#endif
