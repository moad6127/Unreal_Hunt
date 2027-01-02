// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weapon/Attachment/Data/AttachmentDefinition.h"
#include "WeaponAttachmentComponent.generated.h"

class UAmmoDefinition;
class UStaticMeshComponent;
class UWeaponDefinition;

/**
 * 총(AHuntWeapon)의 장착 상태. 장착은 EquipLoadout 하나로만 바꾼다
 */
UCLASS()
class HUNT_API UWeaponAttachmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// 달린 부착물을 모두 떼고 로드아웃대로 처음부터 단다: 틀 부품(총몸 → 핸드가드 → 탄창) 먼저, 그다음 나머지, 끝까지 빈 슬롯은 총몸의 기본 부품.
	// 매번 같은 순서로 다시 달아 결과가 로드아웃만으로 정해진다. 호환 안 되는 부착물은 경고 로그를 남기고 빠진다(실제 결과는 MakeLoadout)
	void EquipLoadout(const FHuntWeaponLoadout& Loadout);

	// 지금 실제로 달린 상태(거부된 것은 빠지고, 총몸의 기본 부품과 총알은 들어 있다)
	FHuntWeaponLoadout MakeLoadout() const;

	// 지금 구성에 이 부착물을 달 수 있는지(태그와 소켓). 같은 슬롯에 달린 것은 이 부착물로 바뀐다고 본다
	bool CanEquip(const UAttachmentDefinition* Attachment) const;

	// 이 부착물의 RequiredTags 중 지금 구성에 없는 것. 비어 있으면 태그는 모두 맞다
	FGameplayTagContainer GetMissingTags(const UAttachmentDefinition* Attachment) const;

	// Equipped가 달린 총의 태그로 RequiredTags·BlockedTags를 검사한다. 거부하면 OutReason에 이유. 총 DA의 출고 구성 검사도 같이 쓴다
	static bool CanEquipByTags(const UWeaponDefinition& Weapon, const TMap<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Equipped, const UAttachmentDefinition* Attachment, FString& OutReason);

	// 로드아웃의 부품을 장착 순서대로 Equip에 넘긴다: 틀 부품(UWeaponDefinition::BaseSlotOrder) → 나머지 → 끝까지 빈 슬롯은 총몸의 기본 부품
	// Equip은 달린 부품을 Equipped에 넣는다(거부하면 넣지 않는다). 실제 장착과 총 DA의 출고 구성 검사가 같이 써서 순서가 어긋나지 않는다
	static void EquipInOrder(const FHuntWeaponLoadout& Loadout, const TMap<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Equipped, TFunctionRef<void(UAttachmentDefinition*)> Equip);

	// 그 슬롯을 비울 수 있는지. 총의 필수 부품이나 총몸의 기본 부품이 있는 슬롯은 비울 수 없다
	bool CanEmptySlot(EHuntAttachmentSlot Slot) const;

	// 슬롯이 붙는 소켓 이름(Socket_<슬롯>). 소켓이 어디에도 없으면 그 총에는 이 슬롯이 없다
	static FName GetSlotSocketName(EHuntAttachmentSlot Slot);

	// 그 슬롯에 달린 부착물 메시에 이 소켓이 있으면 그 메시, 없으면 nullptr (총 소켓을 쓰면 된다)
	const UStaticMeshComponent* FindAttachmentSocketMesh(EHuntAttachmentSlot Slot, FName SocketName) const;

	// 이 소켓이 있는 메시: 그 슬롯 부착물 → 틀 부품(예: 핸드가드, 총몸) → 총 메시. 소켓이 어디에도 없으면 총 메시(DoesSocketExist로 확인)
	// 발사 위치·손 위치가 이 순서를 쓴다. 부착물이 붙는 자리는 FindParentMesh가 정한다
	const USceneComponent* FindSocketComponent(EHuntAttachmentSlot Slot, FName SocketName) const;

	// 그 슬롯에 달린 부착물의 메시 (없으면 nullptr)
	UStaticMeshComponent* GetAttachmentMesh(EHuntAttachmentSlot Slot) const { return AttachmentMeshes.FindRef(Slot); }

	// 그 슬롯에 달린 부착물 (없으면 nullptr)
	const UAttachmentDefinition* GetEquippedAttachment(EHuntAttachmentSlot Slot) const { return EquippedAttachments.FindRef(Slot); }

	// 지금 쓰는 총알 (총 DA에 총알이 하나도 없으면 nullptr)
	const UAmmoDefinition* GetAmmoType() const { return AmmoType; }

	// 지금 총의 태그: 바디 + 장착된 부착물 전체(종류 태그 Attachment.<슬롯> 포함)
	FGameplayTagContainer GetWeaponTags() const;

	// 장착된 부착물 전체(핸드가드 자식 포함)의 스탯 배율과 총알의 반동 배율을 곱한 값
	FHuntAttachmentStats ComputeFinalStats() const;

private:
	// 총의 태그가 부착물 조건(Required·Blocked)에 맞고 그 슬롯 소켓이 있으면 메시를 붙인다. 슬롯이 비어 있을 때만 부른다. 거부하면 경고 로그만 남긴다
	void EquipAttachment(UAttachmentDefinition* Attachment);

	// Equipped의 총몸이 주는 기본 부품(DefaultParts) 중 그 슬롯의 것 (없으면 nullptr)
	static UAttachmentDefinition* FindDefaultPart(const TMap<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Equipped, EHuntAttachmentSlot Slot);

	// 장착 기록을 비우고 숨긴 뼈를 되돌린다. 메시 컴포넌트는 다시 쓰려고 메시만 비운다(쓰지 않게 된 것은 EquipLoadout 끝에서 지움)
	void ClearAttachments();

	// Equipped가 달린 총의 태그를 모은다: OutWeaponTags = 바디 + 장착된 부착물 전체, OutBaseTags = 바디 + 틀 부품(UWeaponDefinition::IsBaseSlot). ExcludedSlot(교체될 슬롯)이 있으면 뺀다
	static void GatherWeaponTags(const UWeaponDefinition& Weapon, const TMap<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Equipped, TOptional<EHuntAttachmentSlot> ExcludedSlot, FGameplayTagContainer& OutWeaponTags, FGameplayTagContainer& OutBaseTags);

	// RequiredTags 중 바디·틀 부품이 주지 않는 것
	static FGameplayTagContainer FindMissingTags(const UAttachmentDefinition& Attachment, const FGameplayTagContainer& BaseTags);

	// 부착물 메시가 붙을 메시: 그 소켓이 있는 다른 틀 부품 메시 → 총 메시. 소켓이 없으면 nullptr
	USceneComponent* FindParentMesh(const UAttachmentDefinition* Attachment, FName SocketName) const;

	// 슬롯의 메시 컴포넌트(없으면 만든다)를 Parent의 소켓에 붙이고 부착물 메시로 바꾼다
	void AttachSlotMesh(const UAttachmentDefinition* Attachment, USceneComponent* Parent, FName SocketName);

	// 이 소켓이 있는 틀 부품(UWeaponDefinition::IsBaseSlot)의 메시 (없으면 nullptr)
	UStaticMeshComponent* FindBasePartSocketMesh(FName SocketName) const;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Attachment")
	TMap<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>> EquippedAttachments;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Attachment")
	TObjectPtr<UAmmoDefinition> AmmoType;

	UPROPERTY(Transient)
	TMap<EHuntAttachmentSlot, TObjectPtr<UStaticMeshComponent>> AttachmentMeshes;
};
