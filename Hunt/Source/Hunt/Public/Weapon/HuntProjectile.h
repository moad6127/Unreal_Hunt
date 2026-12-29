// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HuntProjectile.generated.h"

class UAmmoDefinition;
class USphereComponent;
class UProjectileMovementComponent;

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

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

private:
	UFUNCTION()
	void OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	// 궤적 디버그 선을 이어 그릴 직전 위치
	FVector LastTrailLocation = FVector::ZeroVector;
};
