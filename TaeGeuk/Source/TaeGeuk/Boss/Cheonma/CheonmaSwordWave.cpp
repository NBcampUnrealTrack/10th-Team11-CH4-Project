#include "Boss/Cheonma/CheonmaSwordWave.h"

#include "Components/BoxComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"

ACheonmaSwordWave::ACheonmaSwordWave()
{
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;
	SetReplicatingMovement(true);

	Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
	Collision->InitBoxExtent(FVector(40.f, 200.f, 100.f));
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetCanEverAffectNavigation(false);
	RootComponent = Collision;

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->InitialSpeed = 2000.f;
	Movement->MaxSpeed = 2000.f;
	Movement->ProjectileGravityScale = 0.f;
}

void ACheonmaSwordWave::InitWave(float InDamage, TSubclassOf<UDamageType> InDamageTypeClass, float Range, float InKnockbackStrength)
{
	Damage = InDamage;
	KnockbackStrength = InKnockbackStrength;
	DamageTypeClass = InDamageTypeClass;

	// 서버가 없애면 클라이언트에서도 같이 사라진다.
	InitialLifeSpan = Range / FMath::Max(Movement->InitialSpeed, 1.f);
}

void ACheonmaSwordWave::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority())
	{
		return;
	}

	Collision->OnComponentBeginOverlap.AddDynamic(this, &ACheonmaSwordWave::HandleOverlap);

	// 스폰 자리에 이미 서 있던 플레이어는 겹침 이벤트가 연결 전에 지나가므로 직접 확인한다.
	TArray<AActor*> OverlappingActors;
	Collision->GetOverlappingActors(OverlappingActors, APawn::StaticClass());
	for (AActor* OverlappingActor : OverlappingActors)
	{
		HitActor(OverlappingActor);
	}
}

void ACheonmaSwordWave::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	HitActor(OtherActor);
}

void ACheonmaSwordWave::HitActor(AActor* OtherActor)
{
	// 플레이어만 맞는다. 보스 자신과 주변의 다른 적은 지나간다.
	APawn* Victim = Cast<APawn>(OtherActor);
	if (!Victim || !Victim->IsPlayerControlled() || HitActors.Contains(OtherActor))
	{
		return;
	}

	HitActors.Add(OtherActor);
	UGameplayStatics::ApplyDamage(OtherActor, Damage, GetInstigatorController(), GetInstigator(), DamageTypeClass);

	// 보스 쪽이 아니라 검기가 날아가는 방향으로 민다. 살짝 띄워야 바닥 마찰에 바로 멈추지 않는다.
	ACharacter* VictimCharacter = Cast<ACharacter>(Victim);
	if (VictimCharacter && KnockbackStrength > 0.f)
	{
		VictimCharacter->LaunchCharacter(GetActorForwardVector() * KnockbackStrength + FVector(0.f, 0.f, KnockbackStrength * 0.25f), true, true);
	}
}
