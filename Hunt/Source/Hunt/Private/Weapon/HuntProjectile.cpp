// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/HuntProjectile.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "DrawDebugHelpers.h"
#include "Weapon/AmmoDefinition.h"
#include "Range/HuntRangeTargetComponent.h"

AHuntProjectile::AHuntProjectile()
{
	// 궤적 디버그 선을 매 프레임 이어 그린다
	PrimaryActorTick.bCanEverTick = true;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(1.f);
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	SetRootComponent(Collision);

	// 모든 총알이 같이 쓰는 기준 낙차(800m/s, 중력 1). 총알별 탄속은 InitFromAmmo가 넣는다
	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->InitialSpeed = 80000.f;
	ProjectileMovement->bRotationFollowsVelocity = true;

	InitialLifeSpan = 3.f;
}

void AHuntProjectile::InitFromAmmo(const UAmmoDefinition& AmmoType)
{
	// 낙차 = ½·g·중력 배율·(거리 ÷ 탄속)²이므로, 중력 배율에 (탄속 ÷ 기준 탄속)²을 곱하면 탄속이 지워진다
	const float Speed = AmmoType.MuzzleSpeed * 100.f;
	ProjectileMovement->ProjectileGravityScale *= FMath::Square(Speed / ProjectileMovement->InitialSpeed);
	ProjectileMovement->InitialSpeed = Speed;
}

void AHuntProjectile::BeginPlay()
{
	Super::BeginPlay();

	// 쏜 사람과 총에 바로 부딪히지 않게
	Collision->IgnoreActorWhenMoving(GetOwner(), true);
	Collision->IgnoreActorWhenMoving(GetInstigator(), true);
	Collision->OnComponentHit.AddDynamic(this, &AHuntProjectile::OnHit);

	LastTrailLocation = GetActorLocation();
}

void AHuntProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// shortcut: 탄도 확인용 디버그 선, 예광탄 이펙트가 필요해지면 나이아가라로 교체
	const FVector Location = GetActorLocation();
	DrawDebugLine(GetWorld(), LastTrailLocation, Location, FColor::Yellow, false, 5.f);
	LastTrailLocation = Location;
}

void AHuntProjectile::OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// shortcut: 명중 확인용 디버그 표시뿐, M4에서 부위별 데미지로 교체
	DrawDebugSphere(GetWorld(), Hit.ImpactPoint, 1.f, 12, FColor::Red, false, 5.f);
	// 마지막 Tick 이후 명중 지점까지 남은 궤적
	DrawDebugLine(GetWorld(), LastTrailLocation, Hit.ImpactPoint, FColor::Yellow, false, 5.f);
	if (UHuntRangeTargetComponent* RangeTarget = OtherActor ? OtherActor->FindComponentByClass<UHuntRangeTargetComponent>() : nullptr)
	{
		RangeTarget->AddHit(Hit.ImpactPoint);
	}

	Destroy();
}
