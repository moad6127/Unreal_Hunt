// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/HuntWorkbenchButton.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void UHuntWorkbenchButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	NormalStyle = Button->GetStyle();
	Button->OnClicked.AddDynamic(this, &UHuntWorkbenchButton::HandleClicked);
}

void UHuntWorkbenchButton::Setup(const FText& InCaption, const FText& Name, const FSimpleDelegate& InOnPicked)
{
	Caption->SetText(InCaption);
	Caption->SetVisibility(InCaption.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Label->SetText(Name);
	OnPicked = InOnPicked;
}

void UHuntWorkbenchButton::SetSelected(bool bSelected)
{
	Button->SetStyle(bSelected ? SelectedStyle : NormalStyle);
}

void UHuntWorkbenchButton::HandleClicked()
{
	OnPicked.ExecuteIfBound();
}
