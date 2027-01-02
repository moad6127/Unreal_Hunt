// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Weapon/Attachment/Data/AttachmentDefinition.h"
#include "OpticAttachmentDefinition.generated.h"

class UTexture2D;

/**
 * 조준경(Optic) 부착물. 달고 조준하면 시야가 지금 배율만큼 좁아진다
 * 기본값은 확대 없는 중립 값이라 어느 제품의 사양도 아니다. 새 조준경은 배율·시야·렌즈 값을 모두 적는다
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
	TArray<float> MagnificationSteps = { 1.f };

	// 최소 배율일 때 100m에서 렌즈 원에 보이는 폭(m, 제품 사양의 시야). 조준 중 접안렌즈 원이 정확히 이 폭을 보이도록 세상 FOV를 정한다
	// 기본값 55 = 조준경 없이 조준할 때(AimFOV 70도)와 같은 시야
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "0.1", Units = "m"))
	float FieldOfViewAt100mAtMin = 55.f;

	// 최대 배율일 때 100m에서 렌즈 원에 보이는 폭(m). 고정 배율이면 쓰지 않는다
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "0.1", Units = "m"))
	float FieldOfViewAt100mAtMax = 55.f;

	// 이 배율일 때 100m에서 렌즈 원에 보이는 폭(m). 최소·최대 시야 사이를 배율의 로그 비율로 잇는다
	float GetFieldOfViewAt100m(float Magnification) const;

	// 접안렌즈 유리 반지름(cm). 조준 중 Socket_Sight(접안렌즈 중심)에서 이 반지름 원 안의 조준경 메시를 잘라 너머 세상이 보이게 한다
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "0.1", Units = "cm"))
	float EyepieceRadius = 1.f;

	// 앞 렌즈 지름(mm, 제품 이름의 x 뒤 숫자. 5-25x56이면 56). 배율로 나눈 값이 작을수록 조준 그림자가 또렷하고 예민하다
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "1.0", Units = "mm"))
	float ObjectiveDiameter = 1.f;

	// 최소 영점 거리(m)이자 시작 영점. 탄이 영점 거리에서 조준선(화면 중앙)을 지나도록 총구 각도를 고정한다. 더 가까우면 조준선 아래(조준경 높이만큼), 더 멀면 낙차만큼 아래에 맞는다
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "1.0", Units = "m"))
	float ZeroDistance = 100.f;

	// 위·아래 화살표로 올릴 수 있는 최대 영점 거리(m). ZeroDistance와 같으면 영점 조절이 안 된다
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "1.0", Units = "m"))
	float MaxZeroDistance = 100.f;

	// 레티클 모양(FFP): Tools/WeaponAutomation/make_reticles.py가 만든 SDF 3채널 텍스처를 배율에 맞춰 늘려 눈금 = 실제 mil. 비우면 레티클 없음
	UPROPERTY(EditDefaultsOnly, Category = "Optic")
	TObjectPtr<UTexture2D> Reticle;

	// 레티클 텍스처가 중심에서 그리는 반지름(mil). make_reticles.py의 RETICLES에 적은 값과 같게. 0이면 레티클을 그리지 않는다
	UPROPERTY(EditDefaultsOnly, Category = "Optic", meta = (ClampMin = "0.0"))
	float ReticleRadiusMil = 0.f;
};
