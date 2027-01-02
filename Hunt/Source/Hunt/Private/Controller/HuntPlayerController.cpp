// Fill out your copyright notice in the Description page of Project Settings.


#include "Controller/HuntPlayerController.h"
#include "Camera/CameraComponent.h"
#include "Character/HuntCharacter.h"
#include "Character/Component/HuntWeaponEquipComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Hunt/Hunt.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Interaction/HuntInteractableComponent.h"
#include "Weapon/Attachment/Data/AttachmentDefinition.h"
#include "Weapon/Data/AmmoDefinition.h"
#include "Weapon/Data/WeaponDefinition.h"

void AHuntPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(DefaultMappingContext, 0);
	}
}

void AHuntPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* EnhancedInput = CastChecked<UEnhancedInputComponent>(InputComponent);
	EnhancedInput->BindAction(InteractAction, ETriggerEvent::Started, this, &AHuntPlayerController::Interact);
}

void AHuntPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	UpdateInteractFocus();
}

void AHuntPlayerController::Interact()
{
	AHuntCharacter* HuntCharacter = GetPawn<AHuntCharacter>();
	if (HuntCharacter && FocusedInteractable)
	{
		FocusedInteractable->Interact(HuntCharacter);
	}
}

void AHuntPlayerController::UpdateInteractFocus()
{
	UHuntInteractableComponent* Previous = FocusedInteractable;
	FocusedInteractable = FindInteractable();
	// shortcut: 바뀔 때만 알려서 오버레이 위젯이 구독하기 전(시작 첫 프레임)부터 보던 대상은 문구가 안 뜬다, 스폰이 대상을 보게 되면 BlueprintPure 게터로 위젯이 구독 직후 한 번 갱신
	if (FocusedInteractable != Previous)
	{
		OnInteractFocusChanged.Broadcast(FocusedInteractable);
	}
}

UHuntInteractableComponent* AHuntPlayerController::FindInteractable() const
{
	const AHuntCharacter* HuntCharacter = GetPawn<AHuntCharacter>();
	if (!HuntCharacter)
	{
		return nullptr;
	}
	const FVector Start = HuntCharacter->GetFirstPersonCamera()->GetComponentLocation();
	const FVector End = Start + GetControlRotation().Vector() * InteractDistance;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HuntInteract), false, HuntCharacter);
	FHitResult Hit;
	// 처음 맞은 것만 본다: 벽 너머 대상은 벽에 막혀 고를 수 없다
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) || !Hit.GetActor())
	{
		return nullptr;
	}
	UHuntInteractableComponent* Interactable = Hit.GetActor()->FindComponentByClass<UHuntInteractableComponent>();
	return Interactable && Interactable->bEnabled ? Interactable : nullptr;
}

void AHuntPlayerController::HuntEquip(const FString& AttachmentPath)
{
	AHuntCharacter* HuntCharacter = GetPawn<AHuntCharacter>();
	UAttachmentDefinition* Attachment = LoadObject<UAttachmentDefinition>(nullptr, *AttachmentPath);
	UE_LOG(LogHunt, Display, TEXT("HuntEquip %s: %s"), *AttachmentPath, !Attachment ? TEXT("에셋 없음") : HuntCharacter && HuntCharacter->GetWeaponEquip()->TryEquipAttachment(Attachment) ? TEXT("장착") : TEXT("거부"));
}

void AHuntPlayerController::HuntUnequip(const FString& SlotName)
{
	AHuntCharacter* HuntCharacter = GetPawn<AHuntCharacter>();
	const int64 SlotValue = StaticEnum<EHuntAttachmentSlot>()->GetValueByNameString(SlotName);
	const bool bRemoved = HuntCharacter && SlotValue != INDEX_NONE && HuntCharacter->GetWeaponEquip()->TryRemoveAttachment(static_cast<EHuntAttachmentSlot>(SlotValue));
	UE_LOG(LogHunt, Display, TEXT("HuntUnequip %s: %s"), *SlotName, bRemoved ? TEXT("뗌") : TEXT("거부(슬롯 이름·비울 수 없는 슬롯·동작 중 확인)"));
}

void AHuntPlayerController::HuntEquipAmmo(const FString& AmmoPath)
{
	AHuntCharacter* HuntCharacter = GetPawn<AHuntCharacter>();
	if (!HuntCharacter)
	{
		return;
	}
	FHuntWeaponLoadout NewLoadout = HuntCharacter->GetWeaponEquip()->GetLoadout();
	NewLoadout.Ammo = LoadObject<UAmmoDefinition>(nullptr, *AmmoPath);
	// 못 쏘는 총알을 적용하면 기본 총알로 바뀌므로(EquipLoadout) 먼저 거른다
	const bool bEquipped = NewLoadout.Weapon && NewLoadout.Weapon->AmmoTypes.Contains(NewLoadout.Ammo) && HuntCharacter->GetWeaponEquip()->ApplyLoadout(NewLoadout);
	UE_LOG(LogHunt, Display, TEXT("HuntEquipAmmo %s: %s"), *AmmoPath, bEquipped ? TEXT("장착") : TEXT("거부(경로·총에 맞는 총알·동작 중 확인)"));
}

void AHuntPlayerController::HuntEquipWeapon(const FString& WeaponPath)
{
	AHuntCharacter* HuntCharacter = GetPawn<AHuntCharacter>();
	UWeaponDefinition* Weapon = LoadObject<UWeaponDefinition>(nullptr, *WeaponPath);
	UE_LOG(LogHunt, Display, TEXT("HuntEquipWeapon %s: %s"), *WeaponPath, !Weapon ? TEXT("에셋 없음") : HuntCharacter && HuntCharacter->GetWeaponEquip()->ApplyLoadout(Weapon->MakeDefaultLoadout()) ? TEXT("장착") : TEXT("거부"));
}
