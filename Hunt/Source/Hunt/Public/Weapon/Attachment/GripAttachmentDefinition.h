// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Weapon/Attachment/AttachmentDefinition.h"
#include "GripAttachmentDefinition.generated.h"

class UAnimSequence;

/**
 * 손잡이(Underbarrel) 부착물. 달면 1인칭 왼손이 이 그립 포즈로 바뀐다
 */
UCLASS()
class HUNT_API UGripAttachmentDefinition : public UAttachmentDefinition
{
	GENERATED_BODY()

public:
	UGripAttachmentDefinition() { Slot = EHuntAttachmentSlot::Underbarrel; }

	UPROPERTY(EditDefaultsOnly, Category = "Grip")
	FHuntGripPoses FirstPersonGripPoses;

	// 손잡이를 쥔 손 모양. 3인칭은 상태 애니메이션 위에 손가락 뼈만 이 포즈로 덮고, 손목 위치·방향은 손잡이 Socket_LeftHand가 정한다
	UPROPERTY(EditDefaultsOnly, Category = "Grip")
	TObjectPtr<UAnimSequence> HandPose;

	// 3인칭 대기 자세(서기·걷기 포즈)와 앞 달리기 팔. 대기 자세에서 기본 포즈로는 손잡이를 쥘 수 없을 때만 둔다(총 기울기·왼팔이 손잡이에 맞춰져 있음)
	// 비어 있으면 기본 대기 포즈를 쓴다
	UPROPERTY(EditDefaultsOnly, Category = "Grip")
	TObjectPtr<UAnimSequence> ThirdPersonRelaxedPose;

	UPROPERTY(EditDefaultsOnly, Category = "Grip")
	TObjectPtr<UAnimSequence> ThirdPersonRelaxedRunArms;

	// 이 손잡이를 달았을 때 총 DA의 1인칭 재장전 애님 대신 쓴다(왼손이 손잡이에서 떠나 손잡이로 돌아옴). 비어 있으면 총 DA의 것
	// 총 동작·길이는 총 DA 애님과 같아야 한다(총 메시 애님은 총 DA 것을 그대로 씀)
	UPROPERTY(EditDefaultsOnly, Category = "Grip")
	TObjectPtr<UAnimSequence> FirstPersonReload;

	UPROPERTY(EditDefaultsOnly, Category = "Grip")
	TObjectPtr<UAnimSequence> FirstPersonReloadEmpty;

	// 3인칭(전신) 재장전. 1인칭 칸과 같은 규칙(총 DA에 3인칭 재장전이 있을 때만 바꿔 씀, 전신 총 애님은 총 DA 것)
	UPROPERTY(EditDefaultsOnly, Category = "Grip")
	TObjectPtr<UAnimSequence> ThirdPersonReload;

	UPROPERTY(EditDefaultsOnly, Category = "Grip")
	TObjectPtr<UAnimSequence> ThirdPersonReloadEmpty;
};
