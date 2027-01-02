// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/Attachment/Data/AttachmentDefinition.h"

FGameplayTagContainer UAttachmentDefinition::GetTags() const
{
	FGameplayTagContainer Tags = GrantedTags;
	Tags.AddTag(GetAttachmentSlotTag(Slot));
	return Tags;
}

FPrimaryAssetId UAttachmentDefinition::GetPrimaryAssetId() const
{
	return HasAnyFlags(RF_ClassDefaultObject) ? FPrimaryAssetId() : FPrimaryAssetId(StaticClass()->GetFName(), GetFName());
}
