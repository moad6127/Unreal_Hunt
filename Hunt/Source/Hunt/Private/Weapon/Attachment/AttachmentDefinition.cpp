// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/Attachment/AttachmentDefinition.h"

FGameplayTagContainer UAttachmentDefinition::GetTags() const
{
	FGameplayTagContainer Tags = GrantedTags;
	Tags.AddTag(GetAttachmentSlotTag(Slot));
	return Tags;
}
