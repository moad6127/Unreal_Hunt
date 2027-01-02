// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Workbench/HuntWorkbenchStatRow.h"
#include "Components/TextBlock.h"

void UHuntWorkbenchStatRow::SetLabel(const FText& Name)
{
	Label->SetText(Name);
}

void UHuntWorkbenchStatRow::SetValues(const FText& Value, const FText& PreviewValue, float Gain)
{
	CurrentText->SetText(Value);
	PreviewText->SetText(PreviewValue);
	PreviewText->SetColorAndOpacity(Gain > 0.f ? BetterColor : Gain < 0.f ? WorseColor : ChangedColor);
	PreviewBox->SetVisibility(Value.EqualTo(PreviewValue) ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
}
