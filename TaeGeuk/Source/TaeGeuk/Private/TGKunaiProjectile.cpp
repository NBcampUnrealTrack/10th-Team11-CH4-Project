#include "TGKunaiProjectile.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "CheonmaHealthComponent.h"
#include "TGPlayerCharacter.h"
#include "Enemy/EnemyCharacter.h"
#include "Sound/SoundBase.h"
// 기본값 설정
ATGKunaiProjectile::ATGKunaiProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	// 충돌 컴포넌트 생성 및 루트 설정
	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionComponent"));
	SetRootComponent(CollisionComponent);

	// 충돌 범위 설정
	CollisionComponent->SetSphereRadius(30.f);

	// 쿠나이 충돌 설정
	CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionComponent->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollisionComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	CollisionComponent->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	CollisionComponent->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	CollisionComponent->SetGenerateOverlapEvents(true);

	// 메시 컴포넌트 생성
	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	MeshComponent->SetupAttachment(CollisionComponent);

	// 메시 자체의 충돌은 비활성화
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 투사체 이동 컴포넌트 생성
	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));

	// 초기 이동 속도
	ProjectileMovement->InitialSpeed = 2000.f;
	ProjectileMovement->MaxSpeed = 2000.f;

	// 중력 영향 제거
	ProjectileMovement->ProjectileGravityScale = 0.f;

	// 이동 방향을 일정하게 유지
	ProjectileMovement->bRotationFollowsVelocity = true;

	// 쿠나이 충돌 이벤트 연결
	CollisionComponent->OnComponentHit.AddDynamic(
		this,
		&ATGKunaiProjectile::OnKunaiHit
	);

	// 쿠나이 오버랩 이벤트 연결
	CollisionComponent->OnComponentBeginOverlap.AddDynamic(
		this,
		&ATGKunaiProjectile::OnKunaiBeginOverlap
	);
}

void ATGKunaiProjectile::BeginPlay()
{
	Super::BeginPlay();

	// 쿠나이 생성 후 3초 뒤 자동 소멸
	SetLifeSpan(3.f);
}

void ATGKunaiProjectile::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

// 쿠나이 충돌 처리
void ATGKunaiProjectile::OnKunaiHit(
	UPrimitiveComponent* HitComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	FVector NormalImpulse,
	const FHitResult& Hit
)
{
	if (!OtherActor || OtherActor == this ||
		OtherActor == GetOwner() || OtherActor == GetInstigator())
	{
		return;
	}

	// 적 또는 보스에게 피해 적용
	bool bHitTarget = ApplyKunaiDamage(OtherActor);
	// 벽 · 바닥에 맞을 때도 적중과 같은 음량 · 피치로 틂
	// 적에게 맞으면 ApplyKunaiDamage 안에서 이미 틀었으므로 다시 틀지 않음
	if (!bHitTarget)
	{
		PlayKunaiHitSound();
	}
	// 맵 오브젝트에 충돌하거나 일반 쿠나이가 적중하면 소멸
	if (!bHitTarget || !bCanPierce)
	{
		Destroy();
	}
}
// 쿠나이 오버랩 처리
void ATGKunaiProjectile::OnKunaiBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult
)
{
	if (!OtherActor || OtherActor == this ||
		OtherActor == GetOwner() || OtherActor == GetInstigator())
	{
		return;
	}

	// 적 또는 보스에게 피해 적용
	bool bHitTarget = ApplyKunaiDamage(OtherActor);

	// 일반 쿠나이는 적중 시 소멸, 각성 쿠나이는 적 관통
	// 피해를 줄 수 없는 맵 오브젝트와 겹치면 소멸
	if (!bHitTarget || !bCanPierce)
	{
		Destroy();
	}
}

// 쿠나이 피해 적용
bool ATGKunaiProjectile::ApplyKunaiDamage(AActor* OtherActor)
{
	if (!IsValid(OtherActor) || OtherActor == this ||
		OtherActor == GetOwner() || OtherActor == GetInstigator())
	{
		return false;
	}

	// 이미 피해를 준 대상은 중복 처리하지 않음
	if (HitActors.Contains(OtherActor))
	{
		return false;
	}

	// 일반 적에게 피해 적용
	if (AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(OtherActor))
	{
		if (Enemy->IsDead())
		{
			return false;
		}

		HitActors.Add(OtherActor);

		UGameplayStatics::ApplyDamage(
			OtherActor,
			Damage,
			GetInstigatorController(),
			this,
			nullptr
		);
		if (ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(GetOwner()))
		{
			Player->AddQi(Player->GetKunaiQiGain());
			Player->PlayHitFeedback(OtherActor, this);
		}
		PlayKunaiHitSound();
		return true;
	}
	// 보스에게 피해 적용
	if (UCheonmaHealthComponent* HealthComponent =
		OtherActor->FindComponentByClass<UCheonmaHealthComponent>())
	{
		if (HealthComponent->IsDead() || HealthComponent->IsTransitionPending())
		{
			return false;
		}

		HitActors.Add(OtherActor);

		UGameplayStatics::ApplyDamage(
			OtherActor,
			Damage,
			GetInstigatorController(),
			this,
			nullptr
		);

		if (ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(GetOwner()))
		{
			Player->AddQi(Player->GetKunaiQiGain());
			Player->PlayHitFeedback(OtherActor, this);
		}
		PlayKunaiHitSound();
		return true;
	}

	return false;
}

//쿠나이 피격음 재생
void ATGKunaiProjectile::PlayKunaiHitSound() const
{
	if (!KunaiHitSound) return;

	const float RandomOffset = FMath::FRandRange(-KunaiHitRandomPitch, KunaiHitRandomPitch);
	const float FinalPitch = KunaiHitPitch + RandomOffset;

	UGameplayStatics::PlaySoundAtLocation(this, KunaiHitSound, GetActorLocation(), KunaiHitVolume, FinalPitch);
}
