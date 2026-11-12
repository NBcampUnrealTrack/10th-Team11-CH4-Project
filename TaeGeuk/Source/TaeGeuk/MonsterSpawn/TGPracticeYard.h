#pragma once

#include "CoreMinimal.h"
#include "Enemy/EnemyCharacter.h"
#include "TGPracticeYard.generated.h"

class ATGPlayerCharacter;
class UTGSpawnHistory;
class USkeletalMeshComponent;
class SWidget;
class STextBlock;

// 기존 연습목의 중심에 배치하는 적중 판정. 일반 적의 사망·보상 처리에 들어가지 않는다.
UCLASS()
class TAEGEUK_API ATGPracticeYard : public AEnemyCharacter
{
	GENERATED_BODY()
public:
	ATGPracticeYard();
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, Category = "Practice")
	TObjectPtr<USkeletalMeshComponent> Elder;

	UPROPERTY(EditAnywhere, Category = "Practice", meta = (ClampMin = "200"))
	float YardRadius = 1000.f;

private:
	bool IsActive(FName Id) const;
	void ShowBoard(const FString& Text);
	void HideBoard();
	void TrainDefense(ATGPlayerCharacter& Player, FName Id, float DeltaSeconds);
	UPROPERTY()
	TObjectPtr<UTGSpawnHistory> History;
	UPROPERTY(EditDefaultsOnly, Category = "Practice")
	TSoftObjectPtr<UDataTable> QuestTable;

	TSharedPtr<SWidget> Board;
	TSharedPtr<STextBlock> BoardText;
	FString LastText;
	float StrikeTimer = 0.f;
	bool bCue = false;
	bool bTalking = false;
	bool bEntered = false;
	int32 ComboInstance = INDEX_NONE;
	int32 NextHit = 0;
};
