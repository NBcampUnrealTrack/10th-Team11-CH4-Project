#pragma once

#include "CoreMinimal.h"
#include "Boss/Cheonma/CheonmaSkill.h"
#include "CheonmaSkill_Geom.generated.h"

class ACheonmaSwordWave;

// 검기 한 발. 몽타주에서 검을 한 번 휘두를 때마다 하나씩 둔다.
USTRUCT(BlueprintType)
struct FCheonmaSwordWaveShot
{
	GENERATED_BODY()

	// 시전 시작부터 검기가 나가는 순간까지(초). 몽타주에서 검이 가장 빠르게 지나가는 순간에 맞춘다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cheonma|Geom")
	float Time = 0.f;

	// 보스 정면 기준으로 검기가 날아가는 방향(도). 오른쪽이 +, 뒤는 180.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cheonma|Geom")
	float Yaw = 0.f;
};

// 천마검: 검을 휘두르는 방향마다 검기를 날린다.
// BT 조건: 2페이즈, 쿨 15초, DistanceToTarget 1500 이하.
// Waves 기본값은 HD_08 몽타주에서 검이 지나가는 시점과 방향을 잰 값이다. 몽타주를 바꾸면 같이 바꾼다.
UCLASS()
class TAEGEUK_API UCheonmaSkill_Geom : public UCheonmaSkill
{
	GENERATED_BODY()

public:
	UCheonmaSkill_Geom();

protected:
	virtual void OnActivated() override;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Geom")
	TArray<FCheonmaSwordWaveShot> Waves;

	// 비어 있으면 검기가 나가지 않는다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Geom")
	TSubclassOf<ACheonmaSwordWave> WaveClass;

	// 검기 하나의 피해량. 여러 발을 맞으면 그만큼 겹친다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Geom")
	float WaveDamage = 10.f;

	// 검기에 맞으면 검기가 날아가는 방향으로 밀려난다. 0이면 밀치지 않는다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Geom")
	float WaveKnockback = 400.f;

	// 검기가 날아가는 거리.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Geom")
	float WaveRange = 1500.f;

	// 보스 중심에서 이만큼 나간 자리에서 출발한다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Geom")
	float WaveStartOffset = 150.f;

	// 바닥에서 검기 중심까지의 높이.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Geom")
	float WaveHeight = 100.f;

	// 몽타주가 루트 모션 없이 메시만 앞으로 옮기므로, 액터 위치가 아니라 이 소켓 위치에서 쏜다.
	// 소켓이 없으면 액터 위치에서 쏜다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Geom")
	FName OriginSocketName = TEXT("FX_Root");

	UPROPERTY(EditAnywhere, Category = "Cheonma|Geom")
	TSubclassOf<UDamageType> DamageTypeClass;

private:
	void FireWave(int32 WaveIndex);
};
