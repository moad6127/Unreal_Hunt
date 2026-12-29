// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weapon/Attachment/AttachmentDefinition.h"
#include "WeaponAttachmentComponent.generated.h"

class UStaticMeshComponent;

/**
 * 총(AHuntWeapon)의 장착 상태. 장착은 EquipLoadout 하나로만 바꾼다
 */
UCLASS()
class HUNT_API UWeaponAttachmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// 달린 부착물을 모두 떼고 로드아웃대로 처음부터 단다: 필수 부품(총몸 → 핸드가드 → 탄창) 먼저, 그다음 나머지.
	// 매번 같은 순서로 다시 달아 결과가 로드아웃만으로 정해진다. 호환 안 되는 부착물은 경고 로그를 남기고 빠진다(실제 결과는 MakeLoadout)
	void EquipLoadout(const FHuntWeaponLoadout& Loadout);

	// 지금 실제로 달린 상태(거부된 것은 빠지고, 총몸 기본 권총 손잡이는 들어 있다)
	FHuntWeaponLoadout MakeLoadout() const;

	// 그 슬롯에 달린 부착물 메시에 이 소켓이 있으면 그 메시, 없으면 nullptr (총 소켓을 쓰면 된다)
	const UStaticMeshComponent* FindAttachmentSocketMesh(EHuntAttachmentSlot Slot, FName SocketName) const;

	// 이 소켓이 있는 메시: 그 슬롯 부착물 → 필수 부품(예: 핸드가드, 총몸) → 총 메시. 소켓이 어디에도 없으면 총 메시(DoesSocketExist로 확인)
	// 발사 위치·손 위치가 이 순서를 쓴다. 부착물이 붙는 자리는 FindParentMesh가 정한다
	const USceneComponent* FindSocketComponent(EHuntAttachmentSlot Slot, FName SocketName) const;

	// 그 슬롯에 달린 부착물의 메시 (없으면 nullptr)
	UStaticMeshComponent* GetAttachmentMesh(EHuntAttachmentSlot Slot) const { return AttachmentMeshes.FindRef(Slot); }

	// 그 슬롯에 달린 부착물 (없으면 nullptr)
	const UAttachmentDefinition* GetEquippedAttachment(EHuntAttachmentSlot Slot) const { return EquippedAttachments.FindRef(Slot); }

	// 지금 총의 태그: 바디 + 장착된 부착물 전체(종류 태그 Attachment.<슬롯> 포함)
	FGameplayTagContainer GetWeaponTags() const;

	// 장착된 부착물 전체(핸드가드 자식 포함)의 스탯 배율과 총알의 반동 배율을 곱한 값
	FHuntAttachmentStats ComputeFinalStats() const;

private:
	// 총의 태그가 부착물 조건(Required·Blocked)에 맞고 그 슬롯 소켓이 있으면 메시를 붙인다(같은 슬롯의 이전 부착물은 교체). 거부하면 false와 경고 로그
	bool EquipAttachment(UAttachmentDefinition* Attachment);

	// 장착 기록을 비우고 숨긴 뼈를 되돌린다. 메시 컴포넌트는 다시 쓰려고 메시만 비운다(쓰지 않게 된 것은 EquipLoadout 끝에서 지움)
	void ClearAttachments();

	// 총의 태그로 RequiredTags·BlockedTags를 검사한다. 거부하면 OutReason에 이유
	bool CanEquipByTags(const UAttachmentDefinition* Attachment, FString& OutReason) const;

	// 총의 태그를 모은다: OutWeaponTags = 바디 + 장착된 부착물 전체, OutBaseTags = 바디 + 필수 부품. ExcludedSlot(교체될 슬롯)이 있으면 뺀다
	void GatherWeaponTags(TOptional<EHuntAttachmentSlot> ExcludedSlot, FGameplayTagContainer& OutWeaponTags, FGameplayTagContainer& OutBaseTags) const;

	// 부착물 메시가 붙을 메시: 그 소켓이 있는 다른 필수 부품 메시 → 총 메시. 소켓이 없으면 nullptr
	USceneComponent* FindParentMesh(const UAttachmentDefinition* Attachment, FName SocketName) const;

	// 슬롯의 메시 컴포넌트(없으면 만든다)를 Parent의 소켓에 붙이고 부착물 메시로 바꾼다
	void AttachSlotMesh(const UAttachmentDefinition* Attachment, USceneComponent* Parent, FName SocketName);

	// 같은 슬롯의 이전 부착물이 숨긴 뼈를 보이고, 이 부착물이 정한 뼈를 숨긴다
	void SwapHiddenBone(const UAttachmentDefinition* Attachment) const;

	// 이 소켓이 있는 필수 부품 메시 (없으면 nullptr)
	UStaticMeshComponent* FindRequiredPartSocketMesh(FName SocketName) const;

	// 부착물이 숨겼던 총 바디 뼈를 다시 보이게 한다(떼거나 교체할 때)
	void ShowHiddenBone(const UAttachmentDefinition* Attachment) const;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Attachment")
	TMap<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>> EquippedAttachments;

	UPROPERTY(Transient)
	TMap<EHuntAttachmentSlot, TObjectPtr<UStaticMeshComponent>> AttachmentMeshes;
};
