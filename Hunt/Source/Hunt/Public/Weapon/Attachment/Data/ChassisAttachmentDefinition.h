// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Weapon/Attachment/Data/AttachmentDefinition.h"
#include "ChassisAttachmentDefinition.generated.h"

class UAnimInstance;

/**
 * 총몸(틀 부품). 오른손 손잡이가 여기 있어서 손 자세(총 계열 애님 레이어)와 오른손 소켓(Socket_Grip, Socket_RightHand…)을 정한다
 */
UCLASS()
class HUNT_API UChassisAttachmentDefinition : public UAttachmentDefinition
{
	GENERATED_BODY()

public:
	UChassisAttachmentDefinition() { Slot = EHuntAttachmentSlot::Chassis; }

	// 비어 있으면 총 DA의 레이어를 쓴다
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TSubclassOf<UAnimInstance> ThirdPersonAnimLayers;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TSubclassOf<UAnimInstance> FirstPersonAnimLayers;

	// 손 자세가 이 총몸에 맞춰진 발사·재장전 동작 애님. 총 DA의 목록보다 먼저 본다(규칙은 FHuntWeaponActionAnimSet)
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TArray<FHuntWeaponActionAnimSet> ActionAnimSets;

	// 이 총몸이 총 모양을 갖추려면 있어야 하는 부품(권총 손잡이·핸드가드·개머리판 등). 그 슬롯이 비었거나 고른 부품이 이 총몸에 안 맞으면 단다.
	// 그래서 이 슬롯들은 바꿀 수는 있어도 비울 수 없다. 모두 일체형인 총몸(나무 몸통)은 비운다
	UPROPERTY(EditDefaultsOnly, Category = "Attachment")
	TArray<TObjectPtr<UAttachmentDefinition>> DefaultParts;

	// 기본 부품 중 그 슬롯의 것 (없으면 nullptr)
	UAttachmentDefinition* FindDefaultPart(EHuntAttachmentSlot InSlot) const;
};
