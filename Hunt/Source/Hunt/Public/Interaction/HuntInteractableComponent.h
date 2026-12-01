// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HuntInteractableComponent.generated.h"

class AHuntCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHuntInteractSignature, AHuntCharacter*, Interactor);

// 바라보고 E를 누를 수 있는 액터 표시. 보이는 메시 액터(모니터·작업대·상점)에 붙이고, 기능을 가진 쪽이 OnInteract를 구독한다
UCLASS(ClassGroup = (Hunt), meta = (BlueprintSpawnableComponent))
class HUNT_API UHuntInteractableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// 캐릭터가 E를 누르면 부른다
	void Interact(AHuntCharacter* Interactor);

	// 화면에 "E <PromptText>"로 보인다
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interact")
	FText PromptText;

	// 꺼 두면 바라봐도 문구가 안 뜨고 E도 무시한다
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interact")
	bool bEnabled = true;

	UPROPERTY(BlueprintAssignable, Category = "Interact")
	FHuntInteractSignature OnInteract;
};
