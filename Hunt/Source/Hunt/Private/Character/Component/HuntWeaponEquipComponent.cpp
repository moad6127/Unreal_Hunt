// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Component/HuntWeaponEquipComponent.h"
#include "Character/HuntCharacter.h"
#include "Character/Component/HuntWeaponActionComponent.h"
#include "Character/Component/HuntScopeViewComponent.h"
#include "Hunt/Hunt.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/World.h"
#include "Weapon/HuntWeapon.h"
#include "Weapon/Attachment/Data/AttachmentDefinition.h"
#include "Weapon/Attachment/WeaponAttachmentComponent.h"
#include "Weapon/Data/WeaponDefinition.h"

bool UHuntWeaponEquipComponent::ApplyLoadout(const FHuntWeaponLoadout& NewLoadout)
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	if (!NewLoadout.Weapon)
	{
		return false;
	}
	// 동작 애님이 DA 안의 애님 주소(PendingFireAnims)를 들고 있고 탄 상태가 중간이라 바꾸지 않는다
	if (Character->GetWeaponAction()->IsWeaponActionPlaying())
	{
		UE_LOG(LogHunt, Warning, TEXT("총 동작(재장전·볼트 조작·넣기·꺼내기) 중이라 로드아웃을 바꾸지 않음"));
		return false;
	}

	const UOpticAttachmentDefinition* PreviousOptic = EquippedWeapon ? EquippedWeapon->GetOptic() : nullptr;
	if (!EquippedWeapon || EquippedWeapon->Definition != NewLoadout.Weapon)
	{
		SpawnWeapons(NewLoadout.Weapon);
	}

	// 1인칭 총이 실제로 단 결과(거부된 것은 빠짐)를 원본으로 적고, 나머지 두 총은 그 결과대로 단다
	EquippedWeapon->GetAttachments()->EquipLoadout(NewLoadout);
	Loadout = EquippedWeapon->GetAttachments()->MakeLoadout();
	BodyWeapon->GetAttachments()->EquipLoadout(Loadout);
	LensWeapon->GetAttachments()->EquipLoadout(Loadout);

	if (EquippedWeapon->GetOptic() != PreviousOptic)
	{
		EquippedWeapon->ResetScopeSettings();
	}
	// 개조는 기지(작업대)에서 하고 예비 탄약은 무한이라 바꿀 때마다 채운다
	EquippedWeapon->Refill();
	EquippedWeapon->ChamberRound();
	// 다 쏴서 열린 채 멈춘 노리쇠를 닫는다(애님이 없으면 처음 자세)
	EquippedWeapon->GetMesh()->SetAnimation(nullptr);
	BodyWeapon->GetMesh()->SetAnimation(nullptr);

	// 오른손 기준점(Socket_Grip)이 총몸·권총 손잡이에 있을 수 있어 부품을 단 뒤 손 자리를 맞춘다. 전신 총의 대기 손 자리도 여기서 0으로 돌아간다
	AttachFirstPersonWeapon();
	AttachBodyWeapon();
	Character->GetScopeView()->SetupLensWeapon();
	ResetSlings();
	Character->GetScopeView()->ApplyScopeReticle();
	UpdateWeaponVisibility();
	LinkWeaponAnimLayers();
	return true;
}

bool UHuntWeaponEquipComponent::TryEquipAttachment(UAttachmentDefinition* Attachment)
{
	if (!Attachment || !Loadout.Weapon)
	{
		return false;
	}
	const FHuntWeaponLoadout Previous = Loadout;
	FHuntWeaponLoadout NewLoadout = Loadout;
	NewLoadout.Attachments.Add(Attachment->Slot, Attachment);
	if (!ApplyLoadout(NewLoadout))
	{
		return false;
	}
	// 거부되면 그 슬롯의 원래 부착물까지 빠진 상태라 되돌린다
	if (Loadout.Attachments.FindRef(Attachment->Slot) != Attachment)
	{
		ApplyLoadout(Previous);
		return false;
	}
	return true;
}

bool UHuntWeaponEquipComponent::TryRemoveAttachment(EHuntAttachmentSlot Slot)
{
	if (!EquippedWeapon || !EquippedWeapon->GetAttachments()->CanEmptySlot(Slot))
	{
		return false;
	}
	FHuntWeaponLoadout NewLoadout = Loadout;
	NewLoadout.Attachments.Remove(Slot);
	return ApplyLoadout(NewLoadout);
}

void UHuntWeaponEquipComponent::ApplyHolsteredState()
{
	AttachFirstPersonWeapon();
	AttachBodyWeapon();
	UpdateWeaponVisibility();
	LinkWeaponAnimLayers();
}

void UHuntWeaponEquipComponent::SpawnWeapons(UWeaponDefinition* Definition)
{
	for (AHuntWeapon* Old : { EquippedWeapon.Get(), BodyWeapon.Get(), LensWeapon.Get() })
	{
		if (Old)
		{
			Old->Destroy();
		}
	}

	// 부착물 메시가 총의 1인칭 렌더 설정을 따르므로 부착물을 달기 전에 붙인다
	EquippedWeapon = SpawnWeapon(Definition);
	AttachFirstPersonWeapon();

	BodyWeapon = SpawnWeapon(Definition);
	BodyWeapon->AttachLooseMagazineToHand();
	AttachBodyWeapon();

	LensWeapon = SpawnWeapon(Definition);
}

AHuntWeapon* UHuntWeaponEquipComponent::SpawnWeapon(UWeaponDefinition* Definition)
{
	AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	// shortcut: 서버·클라이언트가 각자 로컬로 스폰한다(복제 안 함), M1-④ 멀티 점검 때 서버 스폰 + 복제로 교체
	AHuntWeapon* Weapon = GetWorld()->SpawnActorDeferred<AHuntWeapon>(AHuntWeapon::StaticClass(), FTransform::Identity, Character, Character);
	Weapon->Definition = Definition; // OnConstruction(FinishSpawning)에서 메시가 적용되도록 먼저 설정
	Weapon->FinishSpawning(FTransform::Identity);
	return Weapon;
}

void UHuntWeaponEquipComponent::AttachFirstPersonWeapon()
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	// 1인칭 오른손 기준점: ik_hand_gun 기준 위치(회전 없음). 총의 Socket_Grip이 여기에 온다. 총과 무관하게 손에 대해 한 번 정하는 값
	const FVector FirstPersonWeaponOffset(-2.03f, -7.11f, 1.88f);
	// 1인칭 총은 1인칭 FOV로 그리지만 화면 밖 컬링은 세상 FOV로 해서, 고배율 조준(FOV 몇 도)이면 조준선 아래 총몸이 잘린다. 30배에서 확인한 값
	constexpr float FirstPersonWeaponBoundsScale = 10.f;

	EquippedWeapon->GetMesh()->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	EquippedWeapon->GetMesh()->SetBoundsScale(FirstPersonWeaponBoundsScale);
	EquippedWeapon->GetSling()->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	EquippedWeapon->GetSling()->SetBoundsScale(FirstPersonWeaponBoundsScale);
	if (Character->IsWeaponHolstered())
	{
		// 1인칭 팔 메시에는 등 소켓이 없어 전신 소켓 값을 같은 뼈에 쓴다(소켓이 없는 메시면 팔 원점). 총은 카메라 뒤에 있고 어깨에 걸친 끈만 보인다
		const USkeletalMeshSocket* SlingSocket = Character->GetMesh()->GetSocketByName(SlingSocketName);
		EquippedWeapon->AttachToComponent(Character->GetFirstPersonArms(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, SlingSocket ? SlingSocket->BoneName : NAME_None);
		EquippedWeapon->GetRootComponent()->SetRelativeTransform(SlingSocket ? SlingSocket->GetSocketLocalTransform() : FTransform::Identity);
		return;
	}
	EquippedWeapon->AttachToComponent(Character->GetFirstPersonArms(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponBoneName);
	// 총의 Socket_Grip이 손 기준점에 오게 옮긴다. 회전은 그대로 둬야 총 축이 시선과 평행하다
	EquippedWeapon->GetRootComponent()->SetRelativeLocationAndRotation(FirstPersonWeaponOffset - EquippedWeapon->GetRightHandGripOffset(), FRotator::ZeroRotator);
}

void UHuntWeaponEquipComponent::AttachBodyWeapon()
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	// 다른 사람이 보는 전신 총은 ik_hand_gun 뼈에 붙인다(ABP가 weapon_r을 복사해 두고, 손잡이가 다른 총은 오른손을 IK로 총에 맞춘다).
	// weapon_r은 ABP가 평소 hand_r에 고정하므로 아래 자리는 손 기준이고, 손이 총을 놓는 클립은 weapon_r에 총 위치를 굽는다
	// 손 소켓(HandGrip_R)의 손 기준 위치·회전을 그대로 옮겨 와 손 IK가 없는 총은 손에 붙일 때와 같다

	// 전신 메시 설정을 따른다: 기본은 내 화면에서 숨기고 그림자만 남김, 3인칭 테스트 BP(None)에서는 보임
	BodyWeapon->GetMesh()->SetFirstPersonPrimitiveType(Character->GetMesh()->FirstPersonPrimitiveType);
	BodyWeapon->GetSling()->SetFirstPersonPrimitiveType(Character->GetMesh()->FirstPersonPrimitiveType);
	if (Character->IsWeaponHolstered())
	{
		BodyWeapon->AttachToComponent(Character->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, SlingSocketName);
		return;
	}
	BodyWeapon->AttachToComponent(Character->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponBoneName);
	// 꺼내기 클립은 대기 자세 grip으로 구웠다. 전신 애님이 다음 프레임에 다시 정하기 전에도 총이 어긋나지 않게 한다
	SetBodyWeaponRelaxedGrip(Character->GetWeaponAction()->IsHolsterActionPlaying() ? 1.f : 0.f);
}

void UHuntWeaponEquipComponent::SetBodyWeaponRelaxedGrip(float RelaxedHandAlpha)
{
	BodyWeapon->GetRootComponent()->SetRelativeTransform(GetBodyWeaponGrip(RelaxedHandAlpha));
}

FTransform UHuntWeaponEquipComponent::GetBodyWeaponGrip(float RelaxedHandAlpha) const
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	static const FName WeaponSocketName(TEXT("HandGrip_R"));

	// HandGrip_R 소켓이 오른손 기준점이다
	const USkeletalMeshSocket* HandSocket = Character->GetMesh()->GetSocketByName(WeaponSocketName);
	const FTransform HandSocketTransform = HandSocket ? HandSocket->GetSocketLocalTransform() : FTransform::Identity;
	FTransform Grip = FTransform(-BodyWeapon->GetRightHandGripOffset()) * HandSocketTransform;
	FTransform RelaxedHand;
	if (RelaxedHandAlpha > 0.f && BodyWeapon->GetRightHandRelaxedTransform(RelaxedHand))
	{
		// 대기 손 소켓 = 총 공간의 손이므로 그 역이 손 공간의 총이다
		Grip.BlendWith(RelaxedHand.Inverse(), RelaxedHandAlpha);
	}
	return Grip;
}

void UHuntWeaponEquipComponent::ResetSlings()
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	const FHuntWeaponActionAnims& Anims = EquippedWeapon->GetActionAnims(&FHuntWeaponActionAnimSet::HolsterAnims);
	const TPair<USkeletalMeshComponent*, UAnimSequenceBase*> SlingAnims[] = { { EquippedWeapon->GetSling(), Anims.Sling }, { BodyWeapon->GetSling(), Anims.BodySling } };
	for (const TPair<USkeletalMeshComponent*, UAnimSequenceBase*>& Pair : SlingAnims)
	{
		// 끈 애님이 없는 구성은 늘어진 모양을 모르므로 숨긴다
		Pair.Key->SetVisibility(Pair.Value != nullptr);
		if (Pair.Value)
		{
			Pair.Key->PlayAnimation(Pair.Value, false);
			Pair.Key->SetPosition(Character->IsWeaponHolstered() ? Pair.Value->GetPlayLength() : 0.f);
			Pair.Key->Stop();
		}
	}
}

void UHuntWeaponEquipComponent::UpdateWeaponVisibility()
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	if (!EquippedWeapon)
	{
		return;
	}

	// 1인칭 팔의 총은 내 캐릭터에서만 보인다. 다른 사람 캐릭터는 전신 손의 총(BodyWeapon)만 보인다
	// 팔을 숨기면(3인칭 테스트 BP) 붙어 있는 총 액터는 같이 숨겨지지 않으므로 따로 숨긴다
	// 캐릭터를 숨기면(작업대) 총도 모두 숨긴다
	EquippedWeapon->SetActorHiddenInGame(Character->IsHidden() || !Character->IsLocallyControlled() || Character->GetFirstPersonArms()->bHiddenInGame);
	BodyWeapon->SetActorHiddenInGame(Character->IsHidden());
	LensWeapon->SetActorHiddenInGame(EquippedWeapon->IsHidden() || Character->IsWeaponHolstered());
}

void UHuntWeaponEquipComponent::LinkWeaponAnimLayers()
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	auto Relink = [](USkeletalMeshComponent* TargetMesh, TSubclassOf<UAnimInstance>& Linked, TSubclassOf<UAnimInstance> NewLayers)
	{
		if (Linked == NewLayers)
		{
			return;
		}
		if (Linked)
		{
			TargetMesh->UnlinkAnimClassLayers(Linked);
		}
		if (NewLayers)
		{
			TargetMesh->LinkAnimClassLayers(NewLayers);
		}
		Linked = NewLayers;
	};
	Relink(Character->GetMesh(), LinkedThirdPersonLayers, GetThirdPersonAnimLayers());
	Relink(Character->GetFirstPersonArms(), LinkedFirstPersonLayers, GetFirstPersonAnimLayers());
}

TSubclassOf<UAnimInstance> UHuntWeaponEquipComponent::GetThirdPersonAnimLayers() const
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	if (Character->IsWeaponHolstered())
	{
		return UnarmedThirdPersonLayers;
	}
	return EquippedWeapon ? EquippedWeapon->GetThirdPersonAnimLayers() : nullptr;
}

TSubclassOf<UAnimInstance> UHuntWeaponEquipComponent::GetFirstPersonAnimLayers() const
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	if (Character->IsWeaponHolstered())
	{
		return UnarmedFirstPersonLayers;
	}
	return EquippedWeapon ? EquippedWeapon->GetFirstPersonAnimLayers() : nullptr;
}
