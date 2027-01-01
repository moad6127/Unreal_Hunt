// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Weapon/Attachment/AttachmentTypes.h"
#include "AmmoDefinition.generated.h"

class AHuntProjectile;
class UStaticMesh;

/**
 * 총알 데이터. 총알 한 종류당 에셋 하나 (DA_Ammo_556 등). 새 총알은 에셋만 추가한다
 */
UCLASS()
class HUNT_API UAmmoDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display", meta = (ShowOnlyInnerProperties))
	FHuntDisplayInfo Display;

	// 모든 총알이 같은 발사체 BP(BP_HuntProjectile)를 쓴다. 낙차는 이 BP의 기준 속도·중력이 정한다
	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	TSubclassOf<AHuntProjectile> ProjectileClass;

	// 탄속(m/s). 바꿔도 낙차와 영점은 그대로이고 도착 시간만 달라진다(AHuntProjectile::InitFromAmmo)
	UPROPERTY(EditDefaultsOnly, Category = "Ammo", meta = (ClampMin = "1.0"))
	float MuzzleSpeed = 800.f;

	// 반동 배율. 조준선 반동·총 킥·카메라 펀치에 부착물 배율과 함께 곱한다. 1 = 총 DA 값 그대로
	UPROPERTY(EditDefaultsOnly, Category = "Ammo", meta = (ClampMin = "0.0"))
	float RecoilMultiplier = 1.f;

	// 쏜 뒤 총에서 튀어나오는 빈 탄피. 비우면 탄피가 나오지 않는다
	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	TObjectPtr<UStaticMesh> CaseMesh;
};
