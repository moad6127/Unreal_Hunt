// Fill out your copyright notice in the Description page of Project Settings.


#include "Interaction/HuntInteractableComponent.h"

void UHuntInteractableComponent::Interact(AHuntCharacter* Interactor)
{
	OnInteract.Broadcast(Interactor);
}
