// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "HuntPlayerController.generated.h"

class UHuntInteractableComponent;
class UInputAction;
class UInputMappingContext;

// 바라보는 상호작용 대상이 바뀌면 알린다(없어지면 nullptr). 오버레이 위젯이 안내 문구를 바꾼다
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHuntInteractFocusChangedSignature, UHuntInteractableComponent*, Interactable);

// 캐릭터의 몸·총 동작이 아닌 플레이어의 일: 바라보는 대상과 상호작용, 개발용 콘솔 명령
UCLASS()
class HUNT_API AHuntPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void PlayerTick(float DeltaTime) override;

	// 개발용 콘솔 명령(PIE ~ 콘솔). 경로 예: /Game/Data/Attachments/Optic/DA_Scope_25x56
	UFUNCTION(Exec)
	void HuntEquip(const FString& AttachmentPath);

	// 슬롯 이름 예: Optic, Underbarrel
	UFUNCTION(Exec)
	void HuntUnequip(const FString& SlotName);

	// 경로 예: /Game/Data/Ammo/DA_Ammo_243
	UFUNCTION(Exec)
	void HuntEquipAmmo(const FString& AmmoPath);

	// 총 종류를 출고 상태로 바꾼다. 경로 예: /Game/Data/Weapons/DA_M4
	UFUNCTION(Exec)
	void HuntEquipWeapon(const FString& WeaponPath);

	UPROPERTY(BlueprintAssignable, Category = "Interact")
	FHuntInteractFocusChangedSignature OnInteractFocusChanged;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	// 바라보는 상호작용 대상(UHuntInteractableComponent)을 쓴다
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

	// 카메라에서 상호작용 대상을 찾는 거리(cm)
	UPROPERTY(EditDefaultsOnly, Category = "Interact", meta = (ClampMin = "0.0", Units = "cm"))
	float InteractDistance = 250.f;

private:
	void Interact();
	// 바라보는 상호작용 대상을 FocusedInteractable에 두고, 바뀌면 OnInteractFocusChanged
	void UpdateInteractFocus();
	// 1인칭 카메라 정면 InteractDistance 안에서 처음 맞은 액터의 켜진 상호작용 컴포넌트
	UHuntInteractableComponent* FindInteractable() const;

	// 바라보는 상호작용 대상. 매 틱 UpdateInteractFocus가 정한다
	UPROPERTY(Transient)
	TObjectPtr<UHuntInteractableComponent> FocusedInteractable;
};
