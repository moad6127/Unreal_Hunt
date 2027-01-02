// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Weapon/Attachment/Data/AttachmentDefinition.h"
#include "MagazineAttachmentDefinition.generated.h"

/**
 * 탄창(틀 부품). 탄창을 바꾸면 한 번에 쏠 수 있는 탄 수가 바뀐다
 */
UCLASS()
class HUNT_API UMagazineAttachmentDefinition : public UAttachmentDefinition
{
	GENERATED_BODY()

public:
	UMagazineAttachmentDefinition() { Slot = EHuntAttachmentSlot::Magazine; }

	// 탄창에 들어가는 탄 수. 재장전하면 이만큼 채운다(예비 탄약은 무한). 탄창마다 꼭 적는다
	UPROPERTY(EditDefaultsOnly, Category = "Magazine", meta = (ClampMin = "1"))
	int32 Capacity = 1;
};
