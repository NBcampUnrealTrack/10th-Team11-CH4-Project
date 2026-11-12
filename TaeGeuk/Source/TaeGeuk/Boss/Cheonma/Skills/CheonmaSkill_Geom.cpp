#include "Boss/Cheonma/Skills/CheonmaSkill_Geom.h"

#include "Boss/Cheonma/CheonmaSwordWave.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "UObject/ConstructorHelpers.h"

UCheonmaSkill_Geom::UCheonmaSkill_Geom()
{
	SkillType = ECheonmaSkill::Geom;

	// 마지막 검기(4.03초) 뒤 몽타주가 끝나는 6.07초까지 다음 행동을 하지 않게 한다.
	RecoveryTime = 2.f;

	// BP_Cheonma에서 따로 고르지 않아도 검기가 나가게 기본 검기를 넣어 둔다.
	static ConstructorHelpers::FClassFinder<ACheonmaSwordWave> WaveClassFinder(TEXT("/Game/HeavenlyDemon/VFX/BP_CheonmaSwordWave"));
	WaveClass = WaveClassFinder.Class;

	Waves = {
		{ 0.43f, 20.f },
		{ 0.62f, 38.f },
		{ 0.87f, -25.f },
		{ 1.03f, 0.f },
		// 1.2초부터 1.8초까지는 제자리에서 한 바퀴 도는 회전베기라 45도마다 한 발씩 나간다.
		{ 1.225f, 141.f },
		{ 1.3f, -171.f },
		{ 1.375f, -124.f },
		{ 1.45f, -85.f },
		{ 1.525f, -45.f },
		{ 1.6f, -5.f },
		{ 1.675f, 38.f },
		{ 1.75f, 90.f },
		{ 2.17f, 15.f },
		{ 2.6f, -13.f },
		{ 2.82f, 45.f },
		{ 3.2f, 60.f },
		{ 3.3f, -125.f },
		{ 3.5f, 0.f },
		{ 3.67f, 25.f },
		{ 4.03f, 30.f },
	};
}

void UCheonmaSkill_Geom::OnActivated()
{
	float LastTime = 0.f;
	for (int32 Index = 0; Index < Waves.Num(); ++Index)
	{
		LastTime = FMath::Max(LastTime, Waves[Index].Time);
		ScheduleTimer(Waves[Index].Time, [this, Index]() { FireWave(Index); });
	}

	ScheduleTimer(LastTime + RecoveryTime, [this]() { Finish(false); });
}

void UCheonmaSkill_Geom::FireWave(int32 WaveIndex)
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwnerActor();
	if (!World || !Owner || !WaveClass || !Waves.IsValidIndex(WaveIndex))
	{
		return;
	}

	FVector Origin = Owner->GetActorLocation();
	if (const ACharacter* OwnerCharacter = Cast<ACharacter>(Owner))
	{
		Origin.Z += WaveHeight - OwnerCharacter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

		const USkeletalMeshComponent* Mesh = OwnerCharacter->GetMesh();
		if (Mesh && Mesh->DoesSocketExist(OriginSocketName))
		{
			const FVector SocketLocation = Mesh->GetSocketLocation(OriginSocketName);
			Origin.X = SocketLocation.X;
			Origin.Y = SocketLocation.Y;
		}
	}

	const FRotator Rotation(0.f, Owner->GetActorRotation().Yaw + Waves[WaveIndex].Yaw, 0.f);
	const FTransform SpawnTransform(Rotation, Origin + Rotation.Vector() * WaveStartOffset);

	ACheonmaSwordWave* Wave = World->SpawnActorDeferred<ACheonmaSwordWave>(WaveClass, SpawnTransform, Owner, Cast<APawn>(Owner), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Wave)
	{
		Wave->InitWave(WaveDamage, DamageTypeClass, WaveRange, WaveKnockback);
		Wave->FinishSpawning(SpawnTransform);
	}
}
