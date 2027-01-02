// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/HuntProjectile.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"
#include "Weapon/Data/AmmoDefinition.h"
#include "Range/HuntRangeTargetComponent.h"

static TAutoConsoleVariable<bool> CVarHuntProjectileDebug(TEXT("hunt.ProjectileDebug"), false, TEXT("총알 궤적(노란 선)과 명중 자리(빨간 공)를 5초 동안 그린다"));

AHuntProjectile::AHuntProjectile()
{
	// 궤적 디버그 선만 그리므로 디버그를 켰을 때만 BeginPlay에서 켠다
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(1.f);
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Collision->bReturnMaterialOnMove = true;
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

USoundBase* AHuntProjectile::GetCaseLandSound(EPhysicalSurface Surface) const
{
	const TObjectPtr<USoundBase>* Sound = CaseLandSounds.Find(Surface);
	return Sound ? *Sound : CaseLandSounds.FindRef(SurfaceType_Default);
}

void AHuntProjectile::BeginPlay()
{
	Super::BeginPlay();

	// 쏜 사람과 총에 바로 부딪히지 않게
	Collision->IgnoreActorWhenMoving(GetOwner(), true);
	Collision->IgnoreActorWhenMoving(GetInstigator(), true);
	Collision->OnComponentHit.AddDynamic(this, &AHuntProjectile::OnHit);

	LastTrailLocation = GetActorLocation();
	SetActorTickEnabled(CVarHuntProjectileDebug.GetValueOnGameThread());
}

void AHuntProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const FVector Location = GetActorLocation();
	DrawDebugLine(GetWorld(), LastTrailLocation, Location, FColor::Yellow, false, 5.f);
	LastTrailLocation = Location;
}

void AHuntProjectile::OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// shortcut: 부위별 데미지는 M4에서 여기에 추가
	if (CVarHuntProjectileDebug.GetValueOnGameThread())
	{
		DrawDebugSphere(GetWorld(), Hit.ImpactPoint, 1.f, 12, FColor::Red, false, 5.f);
		// 마지막 Tick 이후 명중 지점까지 남은 궤적
		DrawDebugLine(GetWorld(), LastTrailLocation, Hit.ImpactPoint, FColor::Yellow, false, 5.f);
	}

	const FHitResult Surface = FindVisibleSurface(OtherComp, Hit);
	const FVector Direction = (Hit.TraceEnd - Hit.TraceStart).GetSafeNormal();
	const FHuntImpact* Impact = Impacts.Find(UGameplayStatics::GetSurfaceType(Surface));
	if (!Impact)
	{
		Impact = Impacts.Find(SurfaceType_Default);
	}
	if (Impact)
	{
		SpawnImpactEffect(*Impact, Surface, Direction);
		PlayImpactSound(Impact->Sound, Surface.ImpactPoint);
	}

	// 사격장 표적은 자기 탄흔을 그린다
	if (UHuntRangeTargetComponent* RangeTarget = OtherActor ? OtherActor->FindComponentByClass<UHuntRangeTargetComponent>() : nullptr)
	{
		RangeTarget->AddHit(Hit.ImpactPoint);
	}
	else if (Impact)
	{
		SpawnHole(*Impact, Surface, Direction);
	}

	Destroy();
}

FHitResult AHuntProjectile::FindVisibleSurface(UPrimitiveComponent* OtherComp, const FHitResult& Hit) const
{
	// 단순 모양이 메시보다 튀어나오거나 들어간 만큼을 덮는 거리(cm)
	constexpr float SearchDistance = 50.f;

	const FVector Offset = (Hit.TraceEnd - Hit.TraceStart).GetSafeNormal() * SearchDistance;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HuntImpactSurface), true);
	Params.bReturnPhysicalMaterial = true;
	FHitResult Surface;
	return OtherComp && OtherComp->LineTraceComponent(Surface, Hit.ImpactPoint - Offset, Hit.ImpactPoint + Offset, Params) ? Surface : Hit;
}

void AHuntProjectile::SpawnImpactEffect(const FHuntImpact& Impact, const FHitResult& Surface, const FVector& Direction) const
{
	// Slant: 0 = 정면, 1 = 스침. 파편이 탄이 가던 쪽(+Z)으로 얼마나 기우는지는 이펙트에서 정한다
	static const FName SlantName(TEXT("Slant"));

	const FRotator EffectRotation = FRotationMatrix::MakeFromXZ(Surface.ImpactNormal, Direction).Rotator();
	if (UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Impact.Effect, Surface.ImpactPoint, EffectRotation,
		FVector::OneVector, /*bAutoDestroy*/ true, /*bAutoActivate*/ false, ENCPoolMethod::AutoRelease))
	{
		Effect->SetVariableFloat(SlantName, FVector::VectorPlaneProject(Direction, Surface.ImpactNormal).Size());
		Effect->Activate(true);
	}
}

void AHuntProjectile::SpawnHole(const FHuntImpact& Impact, const FHitResult& Surface, const FVector& Direction) const
{
	// 표면 안팎으로 그림이 닿는 깊이(cm). 울퉁불퉁한 곳에서도 끊기지 않을 만큼만
	constexpr float Depth = 4.f;
	constexpr float FadeSeconds = 3.f;
	// 화면에서 이보다 작으면 그리지 않는다. 300m 밖 탄흔도 조준경으로 보이게 기본값(0.01)보다 낮춘다
	constexpr float MinScreenSize = 0.0005f;
	// 스치듯 맞아도 이 배율까지만 길어진다
	constexpr float MaxStretch = 2.5f;

	// 비스듬히 맞을수록 탄이 지나간 쪽(+Y)으로 길어진다(1 ÷ 표면에 수직인 정도)
	const float Stretch = 1.f / FMath::Max(FMath::Abs(Direction | Surface.ImpactNormal), 1.f / MaxStretch);
	// 데칼은 +X로 비춘다. 표면 안쪽을 보게 해야 빛을 제대로 받는다
	const FRotator Rotation = FRotationMatrix::MakeFromXY(-Surface.ImpactNormal, Direction).Rotator();
	const FVector HalfSize(Depth, Impact.HoleSize * 0.5f * Stretch, Impact.HoleSize * 0.5f);
	if (UDecalComponent* Hole = UGameplayStatics::SpawnDecalAtLocation(this, Impact.HoleDecal, HalfSize, Surface.ImpactPoint, Rotation))
	{
		Hole->SetFadeScreenSize(MinScreenSize);
		Hole->SetFadeOut(HoleLifeSpan - FadeSeconds, FadeSeconds, false);
	}
}

void AHuntProjectile::PlayImpactSound(USoundBase* Sound, const FVector& Location) const
{
	// 소리의 속도(cm/s)
	constexpr float SoundSpeed = 34300.f;

	const APlayerCameraManager* Listener = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Sound || !Listener)
	{
		return;
	}
	// 탄은 곧 사라지므로 월드의 타이머로 늦춘다
	UWorld* World = GetWorld();
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(World, [World, Sound, Location]()
	{
		UGameplayStatics::PlaySoundAtLocation(World, Sound, Location);
	}), FMath::Max(FVector::Dist(Listener->GetCameraLocation(), Location) / SoundSpeed, UE_KINDA_SMALL_NUMBER), false);
}
