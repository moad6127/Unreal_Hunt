// Fill out your copyright notice in the Description page of Project Settings.


#include "Range/HuntRangeTargetComponent.h"
#include "Interaction/HuntInteractableComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// 렌더 타깃 해상도. 종이 1m = 1024px(약 1mm/px)
	constexpr int32 HoleTextureSize = 1024;
}

void UHuntRangeTargetComponent::BeginPlay()
{
	Super::BeginPlay();

	HoleTexture = UKismetRenderingLibrary::CreateRenderTarget2D(this, HoleTextureSize, HoleTextureSize, RTF_RG8, FLinearColor::Black);
	ApplyHoleTexture(GetBoard());
	if (!MonitorScreen)
	{
		return;
	}
	ApplyHoleTexture(MonitorScreen->FindComponentByClass<UStaticMeshComponent>());
	if (UHuntInteractableComponent* Interactable = MonitorScreen->FindComponentByClass<UHuntInteractableComponent>())
	{
		Interactable->OnInteract.AddDynamic(this, &UHuntRangeTargetComponent::ClearHoles);
	}
}

void UHuntRangeTargetComponent::AddHit(const FVector& WorldPoint)
{
	// 엔진 Cube 메시의 한 변(로컬 단위). 과녁판 종이 전체
	constexpr float BoardMeshSize = 100.f;
	// 도장(형광 테두리) 지름(cm). M_Range_HoleStamp의 구멍 비율(16% = 8mm)과 외곽선 폭이 이 크기 기준이라 따로 바꾸지 않는다
	constexpr float HoleStampSizeCm = 5.f;

	const UStaticMeshComponent* Board = GetBoard();
	if (!Board || !HoleTexture || !HoleStampMaterial)
	{
		return;
	}
	// 앞면(-X)에서 보면 +Y가 오른쪽, +Z가 위. UV는 왼쪽 위가 (0, 0)
	const FVector Local = Board->GetComponentTransform().InverseTransformPosition(WorldPoint);
	const FVector2D UV(0.5f + Local.Y / BoardMeshSize, 0.5f - Local.Z / BoardMeshSize);

	const float StampPixels = HoleStampSizeCm / BoardMeshSize * HoleTextureSize;
	UCanvas* Canvas = nullptr;
	FVector2D CanvasSize;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, HoleTexture, Canvas, CanvasSize, Context);
	Canvas->K2_DrawMaterial(HoleStampMaterial, UV * CanvasSize - FVector2D(StampPixels * 0.5f), FVector2D(StampPixels), FVector2D::ZeroVector);
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
}

void UHuntRangeTargetComponent::ClearHoles(AHuntCharacter* Interactor)
{
	UKismetRenderingLibrary::ClearRenderTarget2D(this, HoleTexture, FLinearColor::Black);
}

UStaticMeshComponent* UHuntRangeTargetComponent::GetBoard() const
{
	return GetOwner()->FindComponentByClass<UStaticMeshComponent>();
}

void UHuntRangeTargetComponent::ApplyHoleTexture(UStaticMeshComponent* Mesh) const
{
	// 과녁 종이 머티리얼·모니터 화면 머티리얼의 렌더 타깃 파라미터 이름
	static const FName HoleTextureParameterName(TEXT("HoleTexture"));

	if (Mesh)
	{
		Mesh->CreateAndSetMaterialInstanceDynamic(0)->SetTextureParameterValue(HoleTextureParameterName, HoleTexture);
	}
}
