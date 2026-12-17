// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HuntRangeTargetComponent.generated.h"

class AHuntCharacter;
class UMaterialInterface;
class UStaticMeshComponent;
class UTextureRenderTarget2D;

// 사격장 과녁판에 붙인다. 맞은 자리에 구멍 도장을 렌더 타깃(HoleTexture)에 찍고, 과녁판과 사로 모니터 화면 머티리얼이 같은 렌더 타깃을 읽는다
// 렌더 타깃 R = 형광 테두리, G = 구멍. 도장은 Additive라 겹쳐 쏴도 먼저 뚫린 구멍이 덮이지 않는다
// 과녁판 = 소유 액터의 스태틱 메시(엔진 Cube 기준, 로컬 Y·Z -50~50이 종이 전체), 앞면은 로컬 -X
UCLASS(ClassGroup = (Hunt), meta = (BlueprintSpawnableComponent))
class HUNT_API UHuntRangeTargetComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// 탄이 과녁판에 맞으면 부른다
	void AddHit(const FVector& WorldPoint);

	// 종이를 새것으로(구멍을 모두 지운다). 모니터의 Interactable에서 E를 누르면 불린다
	UFUNCTION()
	void ClearHoles(AHuntCharacter* Interactor);

protected:
	virtual void BeginPlay() override;

	// 이 과녁을 보여 주는 사로 모니터 화면 액터. 화면 머티리얼에 같은 렌더 타깃을 넣고, 그 액터의 Interactable로 종이를 바꾼다
	UPROPERTY(EditInstanceOnly, Category = "Range")
	TObjectPtr<AActor> MonitorScreen;

	// 구멍 한 개 도장(Additive). R = 형광 테두리, G = 구멍. 도장 사각형 전체가 지름 5cm(cpp HoleStampSizeCm)
	UPROPERTY(EditAnywhere, Category = "Range")
	TObjectPtr<UMaterialInterface> HoleStampMaterial;

private:
	// 렌더 타깃 해상도. 종이 1m = 1024px(약 1mm/px)
	static constexpr int32 HoleTextureSize = 1024;

	UStaticMeshComponent* GetBoard() const;
	// 메시 슬롯 0을 다이내믹 머티리얼로 바꾸고 HoleTexture를 넣는다
	void ApplyHoleTexture(UStaticMeshComponent* Mesh) const;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> HoleTexture;
};
