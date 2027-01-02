// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/Attachment/Data/OpticAttachmentDefinition.h"

float UOpticAttachmentDefinition::GetFieldOfViewAt100m(float Magnification) const
{
	if (MagnificationSteps.Num() < 2)
	{
		return FieldOfViewAt100mAtMin;
	}
	const float MinMagnification = MagnificationSteps[0];
	const float Alpha = FMath::Loge(Magnification / MinMagnification) / FMath::Loge(MagnificationSteps.Last() / MinMagnification);
	return FieldOfViewAt100mAtMin * FMath::Pow(FieldOfViewAt100mAtMax / FieldOfViewAt100mAtMin, Alpha);
}
