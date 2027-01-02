// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/Attachment/Data/ChassisAttachmentDefinition.h"

UAttachmentDefinition* UChassisAttachmentDefinition::FindDefaultPart(EHuntAttachmentSlot InSlot) const
{
	const TObjectPtr<UAttachmentDefinition>* Part = DefaultParts.FindByPredicate([InSlot](const UAttachmentDefinition* Candidate) { return Candidate && Candidate->Slot == InSlot; });
	return Part ? Part->Get() : nullptr;
}
