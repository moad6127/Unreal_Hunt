// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weapon/Data/WeaponTypes.h"
#include "HuntWeaponEquipComponent.generated.h"

class AHuntWeapon;
class UAnimInstance;
class UAttachmentDefinition;
class UWeaponDefinition;

/**
 * 총 조립(AHuntCharacter 소유): 로드아웃대로 총 3개(1인칭·전신·렌즈 속)를 만들어 손이나 등에 붙이고, 끈·보이기·애님 레이어를 맞춘다.
 * 총을 넣었는지는 캐릭터가, 총 동작 중인지는 UHuntWeaponActionComponent가 정한다
 */
UCLASS()
class HUNT_API UHuntWeaponEquipComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// 총을 붙이는 뼈(1인칭 팔·전신 공통). 손 IK 목표도 이 뼈 기준으로 계산한다
	// 1인칭: LPSP 애니메이션은 총을 ik_hand_gun(SOCKET_Weapon)으로 움직이고 손은 그 총을 잡는다
	static inline const FName WeaponBoneName = FName(TEXT("ik_hand_gun"));

	AHuntWeapon* GetEquippedWeapon() const { return EquippedWeapon; }
	AHuntWeapon* GetBodyWeapon() const { return BodyWeapon; }
	AHuntWeapon* GetLensWeapon() const { return LensWeapon; }

	// 지금 총의 개조 상태(실제로 달린 것)
	const FHuntWeaponLoadout& GetLoadout() const { return Loadout; }

	// 로드아웃대로 총을 조립한다. 시작·개조 모두 이 함수: 총 종류가 다르면 총 3개(1인칭·전신·렌즈 속)를 새로 스폰하고,
	// 같으면 부착물만 처음부터 다시 단 뒤 손 자리·렌즈 속 총·레티클·애님 레이어를 다시 맞추고 탄을 채운다.
	// 총 동작(재장전·볼트 조작·넣기·꺼내기) 중이면 바꾸지 않고 false
	bool ApplyLoadout(const FHuntWeaponLoadout& NewLoadout);

	// 지금 로드아웃의 그 슬롯을 이 부착물로 바꾼다. 거부되면(호환 안 됨) 원래대로 두고 false. 다른 부착물이 빠질 수 있다(예: 레일 없는 핸드가드 → 손잡이)
	bool TryEquipAttachment(UAttachmentDefinition* Attachment);

	// 그 슬롯을 비운다. 비울 수 없는 슬롯(필수 부품이나 총몸의 기본 부품이 있는 슬롯)이면 그대로 두고 false
	bool TryRemoveAttachment(EHuntAttachmentSlot Slot);

	// 캐릭터의 넣은 상태(IsWeaponHolstered)대로 총을 손↔등으로 옮기고 보이기·애님 레이어를 바꾼다. 캐릭터가 상태를 바꾼 뒤 부른다
	void ApplyHolsteredState();

	// 총 3개의 보이기를 캐릭터의 숨김·빙의·넣은 상태에 맞춘다. 총이 없으면 아무것도 하지 않는다
	void UpdateWeaponVisibility();

	// 지금 쓸 애님 레이어. 넣은 상태면 맨손, 아니면 장착된 총몸의 것(없으면 총 DA의 것)
	TSubclassOf<UAnimInstance> GetThirdPersonAnimLayers() const;
	TSubclassOf<UAnimInstance> GetFirstPersonAnimLayers() const;

	// 전신 총을 손(ik_hand_gun)에 붙이는 자리. 0 = HandGrip_R 기준(허리 사격 손), 1 = 총의 대기 오른손 소켓(Socket_RightHand_Relaxed) 기준
	// 전신 애님이 매 프레임 대기 오른손 가중치로 부른다
	void SetBodyWeaponRelaxedGrip(float RelaxedHandAlpha);

protected:
	// 총을 넣은 동안(맨손) 총 계열 대신 연결하는 애님 레이어
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TSubclassOf<UAnimInstance> UnarmedThirdPersonLayers;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TSubclassOf<UAnimInstance> UnarmedFirstPersonLayers;

	// 장착 중인 총(발사용). 1인칭 팔에 붙고 내 화면에만 보인다. 없으면 맨손
	UPROPERTY(Transient)
	TObjectPtr<AHuntWeapon> EquippedWeapon;

	// 전신 손에 든 같은 총. 다른 사람에게 보이고 내 화면에는 그림자만 남는다
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Weapon")
	TObjectPtr<AHuntWeapon> BodyWeapon;

	// 1인칭 총에 겹친 복제 총. 조준경 렌즈 원 안에서만, 세상과 같은 FOV(배율)로 보여 렌즈로 본 총열이 된다. 내 화면에만 보인다
	UPROPERTY(Transient)
	TObjectPtr<AHuntWeapon> LensWeapon;

	// 개조 상태의 원본. 총 3개는 이대로 조립한다(ApplyLoadout). 시작할 때 캐릭터 DefaultWeapon의 출고 상태
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Weapon")
	FHuntWeaponLoadout Loadout;

	// 지금 연결된 애님 레이어(바꿀 때 끊기 위해)
	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> LinkedThirdPersonLayers;

	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> LinkedFirstPersonLayers;

private:
	// 전신 메시(SKM_Manny_Simple)의 등 소켓(spine_05). 넣은 총의 원점이 여기에 오고 +Y가 총열, 모든 총이 같은 자리를 쓴다
	static inline const FName SlingSocketName = FName(TEXT("Socket_Sling"));

	// 있던 총 3개를 지우고 이 종류로 1인칭 팔용(EquippedWeapon)·전신용(BodyWeapon)·렌즈 속(LensWeapon)을 스폰한다(부착물 없이)
	void SpawnWeapons(UWeaponDefinition* Definition);
	AHuntWeapon* SpawnWeapon(UWeaponDefinition* Definition);
	// 1인칭 총을 붙인다. 넣은 상태면 가슴 뼈의 등 자리(전신 Socket_Sling과 같은 값), 아니면 ik_hand_gun
	void AttachFirstPersonWeapon();
	// 전신 총을 붙인다. 넣은 상태면 등 소켓(Socket_Sling), 아니면 ik_hand_gun. ABP가 ik_hand_gun에 weapon_r을 복사한다(평소엔 손 자리, 손이 총을 놓는 클립은 weapon_r에 총 위치를 구움)
	void AttachBodyWeapon();
	// SetBodyWeaponRelaxedGrip의 자리(ik_hand_gun 기준 총의 상대 트랜스폼)를 계산만 한다
	FTransform GetBodyWeaponGrip(float RelaxedHandAlpha) const;
	// 총을 든 동안의 끈 모양(넣기 끈 애님의 첫 모양)으로 둔다. 넣은 상태면 넣기 끈 애님의 끝 모양
	void ResetSlings();
	// 애님 레이어(총몸 → 총 DA, 넣은 상태면 맨손)를 전신·1인칭 팔 애님에 연결한다. 이전에 연결한 레이어가 다르면 먼저 끊는다
	void LinkWeaponAnimLayers();
};
