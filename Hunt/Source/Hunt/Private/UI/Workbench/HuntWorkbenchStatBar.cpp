// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Workbench/HuntWorkbenchStatBar.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"

void UHuntWorkbenchStatBar::SetLabel(const FText& Name)
{
	Label->SetText(Name);
}

void UHuntWorkbenchStatBar::SetFill(float Fill, float PreviewFill)
{
	FillBar->SetPercent(FMath::Min(Fill, PreviewFill));
	ChangeBar->SetPercent(FMath::Max(Fill, PreviewFill));
	ChangeBar->SetFillColorAndOpacity(PreviewFill > Fill ? BetterColor : WorseColor);
}
