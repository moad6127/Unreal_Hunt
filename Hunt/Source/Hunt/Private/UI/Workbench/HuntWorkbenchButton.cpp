// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Workbench/HuntWorkbenchButton.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void UHuntWorkbenchButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	NormalStyle = Button->GetStyle();
	Button->OnClicked.AddDynamic(this, &UHuntWorkbenchButton::HandleClicked);
	Button->OnHovered.AddDynamic(this, &UHuntWorkbenchButton::HandleHovered);
	Button->OnUnhovered.AddDynamic(this, &UHuntWorkbenchButton::HandleUnhovered);
}

void UHuntWorkbenchButton::Setup(const FText& InCaption, const FText& Name, const FSimpleDelegate& InOnPicked)
{
	Caption->SetText(InCaption);
	Caption->SetVisibility(InCaption.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Label->SetText(Name);
	OnPicked = InOnPicked;
}

void UHuntWorkbenchButton::SetHover(const FSimpleDelegate& InOnHovered, const FSimpleDelegate& InOnUnhovered)
{
	OnHovered = InOnHovered;
	OnUnhovered = InOnUnhovered;
}

void UHuntWorkbenchButton::SetSelected(bool bSelected)
{
	Button->SetStyle(bSelected ? SelectedStyle : NormalStyle);
}

void UHuntWorkbenchButton::SetLocked()
{
	Button->SetStyle(LockedStyle);
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UHuntWorkbenchButton::HandleClicked()
{
	OnPicked.ExecuteIfBound();
}

void UHuntWorkbenchButton::HandleHovered()
{
	OnHovered.ExecuteIfBound();
}

void UHuntWorkbenchButton::HandleUnhovered()
{
	OnUnhovered.ExecuteIfBound();
}
