// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Weapon/Attachment/AttachmentDefinition.h"
#include "OpticAttachmentDefinition.generated.h"

class UTexture2D;

/**
 * 조준경(Optic) 부착물. 달고 조준하면 시야가 지금 배율만큼 좁아진다
 */
UCLASS()
class HUNT_API UOpticAttachmentDefinition : public UAttachmentDefinition
{
	GENERATED_BODY()

public:
	UOpticAttachmentDefinition() { Slot = EHuntAttachmentSlot::Optic; }

	// 조준 중 마우스 휠 한 칸마다 멈추는 배율(맨눈 대비 실제 배율). 작은 값부터 적는다
	// 첫 값 = 최소 배율이자 시작 배율, 마지막 값 = 최대 배율. 하나만 적으면 고정 배율
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "1.0"))
	TArray<float> MagnificationSteps = { 5.f, 6.f, 8.f, 10.f, 12.f, 15.f, 20.f, 25.f };

	// 최소 배율일 때 100m에서 렌즈 원에 보이는 폭(m, 제품 사양의 시야). 조준 중 접안렌즈 원이 정확히 이 폭을 보이도록 세상 FOV를 정한다
	// 기본값 5.3 → 1.5 = S&B PM II 5-25x56
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "0.1", Units = "m"))
	float FieldOfViewAt100mAtMin = 5.3f;

	// 최대 배율일 때 100m에서 렌즈 원에 보이는 폭(m). 고정 배율이면 쓰지 않는다
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "0.1", Units = "m"))
	float FieldOfViewAt100mAtMax = 1.5f;

	// 이 배율일 때 100m에서 렌즈 원에 보이는 폭(m). 최소·최대 시야 사이를 배율의 로그 비율로 잇는다
	float GetFieldOfViewAt100m(float Magnification) const;

	// 접안렌즈 유리 반지름(cm). 조준 중 Socket_Sight(접안렌즈 중심)에서 이 반지름 원 안의 조준경 메시를 잘라 너머 세상이 보이게 한다
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "0.1", Units = "cm"))
	float EyepieceRadius = 1.8f;

	// 최소 영점 거리(m)이자 시작 영점. 탄이 영점 거리에서 조준선(화면 중앙)을 지나도록 총구 각도를 고정한다. 더 가까우면 조준선 아래(조준경 높이만큼), 더 멀면 낙차만큼 아래에 맞는다
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "1.0", Units = "m"))
	float ZeroDistance = 100.f;

	// 위·아래 화살표로 올릴 수 있는 최대 영점 거리(m). ZeroDistance와 같으면 영점 조절이 안 된다
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "1.0", Units = "m"))
	float MaxZeroDistance = 300.f;

	// 레티클 모양. ReticleRadiusMil > 0이면 FFP: Tools/WeaponAutomation/make_reticles.py가 만든 SDF 3채널 텍스처를 배율에 맞춰 늘려 눈금 = 실제 mil
	// ReticleRadiusMil = 0이면 옛 흑백 텍스처(흰색 = 선)를 접안렌즈 원에 맞춰 그린다. 비우면 M_ScopeReticle 기본값(듀플렉스)
	// shortcut: 옛 방식은 FFP 텍스처가 없는 조준경용으로만 남겨 둔다, 모든 조준경이 FFP 레티클을 가지면(Docs/ScopeReticlePlan.md 3단계) 지운다
	UPROPERTY(EditDefaultsOnly, Category = "Optic")
	TObjectPtr<UTexture2D> Reticle;

	// FFP 레티클 텍스처가 중심에서 그리는 반지름(mil). make_reticles.py의 RETICLES에 적은 값과 같게. 0 = 옛 방식(위 Reticle 설명)
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "0.0"))
	float ReticleRadiusMil = 0.f;
};
