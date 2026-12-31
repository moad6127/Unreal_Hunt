// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Chaos/ChaosEngineInterface.h"
#include "GameFramework/Actor.h"
#include "HuntProjectile.generated.h"

class UAmmoDefinition;
class UMaterialInterface;
class UNiagaraSystem;
class USoundBase;
class USphereComponent;
class UProjectileMovementComponent;

// 표면 하나에 맞았을 때 나오는 것
USTRUCT(BlueprintType)
struct FHuntImpact
{
	GENERATED_BODY()

	// +X가 표면 바깥쪽, +Z가 탄이 가던 쪽
	UPROPERTY(EditDefaultsOnly, Category = "Impact")
	TObjectPtr<UNiagaraSystem> Effect;

	UPROPERTY(EditDefaultsOnly, Category = "Impact")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditDefaultsOnly, Category = "Impact")
	TObjectPtr<UMaterialInterface> HoleDecal;

	// 정면으로 맞았을 때 탄흔 그림 한 변(cm). 비스듬히 맞으면 탄이 가던 쪽으로 길어진다
	UPROPERTY(EditDefaultsOnly, Category = "Impact")
	float HoleSize = 8.f;
};

UCLASS()
class HUNT_API AHuntProjectile : public AActor
{
	GENERATED_BODY()

public:
	AHuntProjectile();
	virtual void Tick(float DeltaSeconds) override;

	UProjectileMovementComponent* GetProjectileMovement() const { return ProjectileMovement; }

	// 총알의 탄속을 넣고, 낙차는 이 BP의 기준값 그대로가 되게 중력 배율을 맞춘다. FinishSpawning 전에 한 번 부른다
	void InitFromAmmo(const UAmmoDefinition& AmmoType);

	// 이 총알의 탄피가 이 표면에 떨어질 때 나는 소리
	USoundBase* GetCaseLandSound(EPhysicalSurface Surface) const;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	// 표면(머티리얼의 Phys Material)별 탄착. 표에 없는 표면은 Default 줄을 쓴다
	UPROPERTY(EditDefaultsOnly, Category = "Impact")
	TMap<TEnumAsByte<EPhysicalSurface>, FHuntImpact> Impacts;

	// 탄흔이 남는 시간(초). 마지막 3초 동안 흐려진다
	UPROPERTY(EditDefaultsOnly, Category = "Impact", meta = (ClampMin = "3"))
	float HoleLifeSpan = 25.f;

	// 표면별 탄피 떨어지는 소리. 표에 없는 표면은 Default 줄을 쓴다
	UPROPERTY(EditDefaultsOnly, Category = "Case")
	TMap<TEnumAsByte<EPhysicalSurface>, TObjectPtr<USoundBase>> CaseLandSounds;

private:
	UFUNCTION()
	void OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	// 충돌용 단순 모양에 맞은 자리를 눈에 보이는 메시 표면의 자리·법선·재질로 바꾼다. 못 찾으면 Hit 그대로
	FHitResult FindVisibleSurface(UPrimitiveComponent* OtherComp, const FHitResult& Hit) const;
	// Direction: 탄이 가던 방향
	void SpawnImpactEffect(const FHuntImpact& Impact, const FHitResult& Surface, const FVector& Direction) const;
	void SpawnHole(const FHuntImpact& Impact, const FHitResult& Surface, const FVector& Direction) const;
	// 거리만큼 늦게 들리게 한다
	void PlayImpactSound(USoundBase* Sound, const FVector& Location) const;

	// 궤적 디버그 선을 이어 그릴 직전 위치
	FVector LastTrailLocation = FVector::ZeroVector;
};
