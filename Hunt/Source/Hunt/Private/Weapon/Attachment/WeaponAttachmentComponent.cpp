// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/Attachment/WeaponAttachmentComponent.h"
#include "Hunt/Hunt.h"
#include "Weapon/Data/AmmoDefinition.h"
#include "Weapon/HuntWeapon.h"
#include "Weapon/Data/WeaponDefinition.h"
#include "Weapon/Attachment/Data/ChassisAttachmentDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

void UWeaponAttachmentComponent::EquipAttachment(UAttachmentDefinition* Attachment)
{
	const AHuntWeapon* Weapon = GetOwner<AHuntWeapon>();
	const UWeaponDefinition* WeaponDefinition = Weapon ? Weapon->Definition.Get() : nullptr;
	if (!Attachment || !WeaponDefinition)
	{
		return;
	}

	FString Reason;
	if (!CanEquipByTags(*WeaponDefinition, EquippedAttachments, Attachment, Reason))
	{
		UE_LOG(LogHunt, Warning, TEXT("%s: %s 장착하지 않음"), *Attachment->GetName(), *Reason);
		return;
	}

	const FName SocketName = GetSlotSocketName(Attachment->Slot);
	USceneComponent* ParentMesh = FindParentMesh(Attachment, SocketName);
	if (!ParentMesh)
	{
		UE_LOG(LogHunt, Warning, TEXT("%s: %s 소켓이 없어 장착하지 않음"), *Attachment->GetName(), *SocketName.ToString());
		return;
	}

	AttachSlotMesh(Attachment, ParentMesh, SocketName);
	// 이 부착물이 대신하는 총 바디의 기본 부품 뼈(예: 탄창 뼈)를 숨긴다
	if (!Attachment->HiddenBone.IsNone())
	{
		Weapon->GetMesh()->HideBoneByName(Attachment->HiddenBone, PBO_None);
	}
	EquippedAttachments.Add(Attachment->Slot, Attachment);
}

bool UWeaponAttachmentComponent::CanEquip(const UAttachmentDefinition* Attachment) const
{
	FString Reason;
	return CanEquipByTags(*GetOwner<AHuntWeapon>()->Definition, EquippedAttachments, Attachment, Reason) && FindParentMesh(Attachment, GetSlotSocketName(Attachment->Slot));
}

bool UWeaponAttachmentComponent::CanEmptySlot(EHuntAttachmentSlot Slot) const
{
	return !GetOwner<AHuntWeapon>()->Definition->IsRequiredSlot(Slot) && !FindDefaultPart(EquippedAttachments, Slot);
}

UAttachmentDefinition* UWeaponAttachmentComponent::FindDefaultPart(const TMap<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Equipped, EHuntAttachmentSlot Slot)
{
	const UChassisAttachmentDefinition* Chassis = Cast<UChassisAttachmentDefinition>(Equipped.FindRef(EHuntAttachmentSlot::Chassis));
	return Chassis ? Chassis->FindDefaultPart(Slot) : nullptr;
}

void UWeaponAttachmentComponent::EquipInOrder(const FHuntWeaponLoadout& Loadout, const TMap<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Equipped, TFunctionRef<void(UAttachmentDefinition*)> Equip)
{
	const auto EquipDefaultPart = [&Equipped, &Equip](EHuntAttachmentSlot Slot)
	{
		UAttachmentDefinition* Part = FindDefaultPart(Equipped, Slot);
		if (Part && !Equipped.Contains(Slot))
		{
			Equip(Part);
		}
	};

	for (const EHuntAttachmentSlot Slot : UWeaponDefinition::BaseSlotOrder)
	{
		if (UAttachmentDefinition* Part = Loadout.Attachments.FindRef(Slot))
		{
			Equip(Part);
		}
		// 핸드가드의 레일이 있어야 하부 장비가 달리므로, 비었으면 나머지를 달기 전에 채운다
		EquipDefaultPart(Slot);
	}
	for (const TPair<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Pair : Loadout.Attachments)
	{
		if (Pair.Value && !UWeaponDefinition::IsBaseSlot(Pair.Key))
		{
			Equip(Pair.Value);
		}
	}
	if (const UChassisAttachmentDefinition* Chassis = Cast<UChassisAttachmentDefinition>(Equipped.FindRef(EHuntAttachmentSlot::Chassis)))
	{
		for (const UAttachmentDefinition* Part : Chassis->DefaultParts)
		{
			if (Part)
			{
				EquipDefaultPart(Part->Slot);
			}
		}
	}
}

FName UWeaponAttachmentComponent::GetSlotSocketName(EHuntAttachmentSlot Slot)
{
	return FName(*FString::Printf(TEXT("Socket_%s"), *StaticEnum<EHuntAttachmentSlot>()->GetNameStringByValue(static_cast<int64>(Slot))));
}

USceneComponent* UWeaponAttachmentComponent::FindParentMesh(const UAttachmentDefinition* Attachment, FName SocketName) const
{
	// 틀 부품 메시(예: 총몸의 핸드가드 소켓, 핸드가드의 하부 소켓)에 같은 소켓이 있으면 거기에, 없으면 총 메시에 붙는다.
	// 틀 부품도 먼저 단 다른 틀 부품에 붙을 수 있다(자기 메시는 제외)
	const AHuntWeapon* Weapon = GetOwner<AHuntWeapon>();
	USceneComponent* Parent = Weapon->GetMesh();
	UStaticMeshComponent* PartMesh = FindBasePartSocketMesh(SocketName);
	if (PartMesh && PartMesh != AttachmentMeshes.FindRef(Attachment->Slot))
	{
		Parent = PartMesh;
	}
	return Parent->DoesSocketExist(SocketName) ? Parent : nullptr;
}

void UWeaponAttachmentComponent::AttachSlotMesh(const UAttachmentDefinition* Attachment, USceneComponent* Parent, FName SocketName)
{
	TObjectPtr<UStaticMeshComponent>& MeshComponent = AttachmentMeshes.FindOrAdd(Attachment->Slot);
	if (!MeshComponent)
	{
		MeshComponent = NewObject<UStaticMeshComponent>(GetOwner());
		MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MeshComponent->RegisterComponent();
	}
	// 틀 부품이 바뀌면 하위 부착물의 부모 메시도 바뀌므로 장착할 때마다 다시 붙인다
	MeshComponent->AttachToComponent(Parent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SocketName);
	// 1인칭 팔 총이면 1인칭 렌더, 전신 총이면 내 화면에서 그림자만 남게 총 메시를 따른다
	MeshComponent->SetFirstPersonPrimitiveType(GetOwner<AHuntWeapon>()->GetMesh()->FirstPersonPrimitiveType);
	// 1인칭 총의 고배율 조준 컬링 방지용 바운드 배율도 따른다(AHuntCharacter::AttachFirstPersonWeapon)
	MeshComponent->SetBoundsScale(GetOwner<AHuntWeapon>()->GetMesh()->BoundsScale);
	MeshComponent->SetStaticMesh(Attachment->Mesh);
	// 레일 슬롯 소켓은 +Y가 총 앞이다(M4·AR4 모두). AR4 총구 소켓은 축이 달라 총구 부착물은 0으로 둔다
	MeshComponent->SetRelativeLocation(FVector(0.f, Attachment->MountOffset, 0.f));
}

void UWeaponAttachmentComponent::GatherWeaponTags(const UWeaponDefinition& Weapon, const TMap<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Equipped, TOptional<EHuntAttachmentSlot> ExcludedSlot, FGameplayTagContainer& OutWeaponTags, FGameplayTagContainer& OutBaseTags)
{
	OutWeaponTags = Weapon.GrantedTags;
	OutBaseTags = Weapon.GrantedTags;
	for (const TPair<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Pair : Equipped)
	{
		if (ExcludedSlot != Pair.Key)
		{
			const FGameplayTagContainer PartTags = Pair.Value->GetTags();
			OutWeaponTags.AppendTags(PartTags);
			if (UWeaponDefinition::IsBaseSlot(Pair.Key))
			{
				OutBaseTags.AppendTags(PartTags);
			}
		}
	}
}

FGameplayTagContainer UWeaponAttachmentComponent::GetWeaponTags() const
{
	FGameplayTagContainer WeaponTags;
	FGameplayTagContainer BaseTags;
	GatherWeaponTags(*GetOwner<AHuntWeapon>()->Definition, EquippedAttachments, NullOpt, WeaponTags, BaseTags);
	return WeaponTags;
}

FGameplayTagContainer UWeaponAttachmentComponent::GetMissingTags(const UAttachmentDefinition* Attachment) const
{
	FGameplayTagContainer WeaponTags;
	FGameplayTagContainer BaseTags;
	GatherWeaponTags(*GetOwner<AHuntWeapon>()->Definition, EquippedAttachments, Attachment->Slot, WeaponTags, BaseTags);
	return FindMissingTags(*Attachment, BaseTags);
}

FGameplayTagContainer UWeaponAttachmentComponent::FindMissingTags(const UAttachmentDefinition& Attachment, const FGameplayTagContainer& BaseTags)
{
	FGameplayTagContainer MissingTags;
	for (const FGameplayTag& Tag : Attachment.RequiredTags)
	{
		if (!BaseTags.HasTag(Tag))
		{
			MissingTags.AddTag(Tag);
		}
	}
	return MissingTags;
}

bool UWeaponAttachmentComponent::CanEquipByTags(const UWeaponDefinition& Weapon, const TMap<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Equipped, const UAttachmentDefinition* Attachment, FString& OutReason)
{
	// 같은 슬롯에서 교체될 부착물은 뺀다.
	// RequiredTags는 바디·틀 부품 태그로만 판단한다(하위 부착물이 준 태그로 붙으면 장착 순서에 따라 결과가 달라진다)
	FGameplayTagContainer WeaponTags;
	FGameplayTagContainer BaseTags;
	GatherWeaponTags(Weapon, Equipped, Attachment->Slot, WeaponTags, BaseTags);

	const FGameplayTagContainer MissingTags = FindMissingTags(*Attachment, BaseTags);
	if (!MissingTags.IsEmpty())
	{
		OutReason = FString::Printf(TEXT("총 바디·틀 부품에 %s 태그가 없어"), *MissingTags.ToStringSimple());
		return false;
	}
	if (WeaponTags.HasAny(Attachment->BlockedTags))
	{
		OutReason = FString::Printf(TEXT("총의 태그가 BlockedTags(%s)에 걸려"), *Attachment->BlockedTags.ToStringSimple());
		return false;
	}
	// 이미 달린 부착물이 이 부착물의 태그를 막는지(양방향)
	const FGameplayTagContainer NewTags = Attachment->GetTags();
	for (const TPair<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Pair : Equipped)
	{
		if (Pair.Key != Attachment->Slot && NewTags.HasAny(Pair.Value->BlockedTags))
		{
			OutReason = FString::Printf(TEXT("%s의 BlockedTags에 걸려"), *Pair.Value->GetName());
			return false;
		}
	}
	return true;
}

void UWeaponAttachmentComponent::ClearAttachments()
{
	USkeletalMeshComponent* WeaponMesh = GetOwner<AHuntWeapon>()->GetMesh();
	for (const TPair<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Pair : EquippedAttachments)
	{
		if (!Pair.Value->HiddenBone.IsNone())
		{
			WeaponMesh->UnHideBoneByName(Pair.Value->HiddenBone);
		}
	}
	EquippedAttachments.Empty();
	// 메시를 비워 두면 다시 다는 동안 옛 부품 소켓을 부모로 찾지 않는다
	for (const TPair<EHuntAttachmentSlot, TObjectPtr<UStaticMeshComponent>>& Pair : AttachmentMeshes)
	{
		Pair.Value->SetStaticMesh(nullptr);
	}
}

void UWeaponAttachmentComponent::EquipLoadout(const FHuntWeaponLoadout& Loadout)
{
	ClearAttachments();

	AmmoType = Loadout.Ammo;
	const TArray<TObjectPtr<UAmmoDefinition>>& AmmoTypes = GetOwner<AHuntWeapon>()->Definition->AmmoTypes;
	if (!AmmoTypes.Contains(AmmoType))
	{
		AmmoType = AmmoTypes.IsEmpty() ? nullptr : AmmoTypes[0].Get();
	}

	EquipInOrder(Loadout, EquippedAttachments, [this](UAttachmentDefinition* Part) { EquipAttachment(Part); });

	// 이번에 달리지 않은 슬롯의 메시 컴포넌트는 지운다
	for (auto It = AttachmentMeshes.CreateIterator(); It; ++It)
	{
		if (!EquippedAttachments.Contains(It.Key()))
		{
			It.Value()->DestroyComponent();
			It.RemoveCurrent();
		}
	}
}

FHuntWeaponLoadout UWeaponAttachmentComponent::MakeLoadout() const
{
	FHuntWeaponLoadout Loadout;
	Loadout.Weapon = GetOwner<AHuntWeapon>()->Definition;
	Loadout.Attachments = EquippedAttachments;
	Loadout.Ammo = AmmoType;
	return Loadout;
}

FHuntAttachmentStats UWeaponAttachmentComponent::ComputeFinalStats() const
{
	// 틀 부품·하위 부착물이 모두 같은 맵에 슬롯별로 들어 있어 한 번만 돈다
	FHuntAttachmentStats Final;
	for (const TPair<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Pair : EquippedAttachments)
	{
		const FHuntAttachmentStats& Stats = Pair.Value->Stats;
		Final.VerticalRecoil *= Stats.VerticalRecoil;
		Final.HorizontalRecoil *= Stats.HorizontalRecoil;
		Final.Spread *= Stats.Spread;
		Final.AimDownSightsTime *= Stats.AimDownSightsTime;
	}
	if (AmmoType)
	{
		Final.VerticalRecoil *= AmmoType->RecoilMultiplier;
		Final.HorizontalRecoil *= AmmoType->RecoilMultiplier;
	}
	return Final;
}

const UStaticMeshComponent* UWeaponAttachmentComponent::FindAttachmentSocketMesh(EHuntAttachmentSlot Slot, FName SocketName) const
{
	const TObjectPtr<UStaticMeshComponent>* MeshComponent = AttachmentMeshes.Find(Slot);
	return MeshComponent && *MeshComponent && (*MeshComponent)->DoesSocketExist(SocketName) ? MeshComponent->Get() : nullptr;
}

UStaticMeshComponent* UWeaponAttachmentComponent::FindBasePartSocketMesh(FName SocketName) const
{
	for (const TPair<EHuntAttachmentSlot, TObjectPtr<UStaticMeshComponent>>& Pair : AttachmentMeshes)
	{
		if (UWeaponDefinition::IsBaseSlot(Pair.Key) && Pair.Value->DoesSocketExist(SocketName))
		{
			return Pair.Value;
		}
	}
	return nullptr;
}

const USceneComponent* UWeaponAttachmentComponent::FindSocketComponent(EHuntAttachmentSlot Slot, FName SocketName) const
{
	if (const UStaticMeshComponent* SlotMesh = FindAttachmentSocketMesh(Slot, SocketName))
	{
		return SlotMesh;
	}
	if (const UStaticMeshComponent* PartMesh = FindBasePartSocketMesh(SocketName))
	{
		return PartMesh;
	}
	return GetOwner<AHuntWeapon>()->GetMesh();
}
