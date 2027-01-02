// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Component/HuntWeaponActionComponent.h"
#include "Character/HuntCharacter.h"
#include "Character/Component/HuntWeaponEquipComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Weapon/HuntWeapon.h"
#include "Weapon/Data/WeaponDefinition.h"

void UHuntWeaponActionComponent::StartFire()
{
	AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	AHuntWeapon* EquippedWeapon = Character->GetEquippedWeapon();
	bFireHeld = true;
	// 볼트 조작이 끝나기 전이나 총을 넣은 동안에는 쏘지 않는다
	if (!EquippedWeapon || CurrentAction != EHuntWeaponAction::None || Character->IsWeaponHolstered())
	{
		return;
	}
	if (Character->GetStance() == EHuntWeaponStance::Relaxed)
	{
		Character->EnterReadyStance();
	}
	// 총이 아직 내려가 있으면 다 든 뒤 FireAfterRaise에서 쏜다
	if (Character->GetRelaxedProgress() > 0.f)
	{
		bFireAfterRaise = true;
		return;
	}
	EquippedWeapon->StartFire();
}

void UHuntWeaponActionComponent::StopFire()
{
	AHuntWeapon* EquippedWeapon = GetOwner<AHuntCharacter>()->GetEquippedWeapon();
	bFireHeld = false;
	if (EquippedWeapon)
	{
		EquippedWeapon->StopFire();
	}
	// 기다리는 시간이 이미 지났으면 발사키를 뗀 지금 볼트 조작을 시작한다
	if (CurrentAction == EHuntWeaponAction::FirePending && !GetWorld()->GetTimerManager().IsTimerActive(FireActionDelayTimer))
	{
		StartFireAction();
	}
}

void UHuntWeaponActionComponent::FireAfterRaise()
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	AHuntWeapon* EquippedWeapon = Character->GetEquippedWeapon();
	// 내린 채 누른 발사: 다 들고 나서 쏜다. 그사이 버튼을 뗐으면(짧게 클릭) 한 발만
	if (bFireAfterRaise && Character->GetRelaxedProgress() <= 0.f && EquippedWeapon)
	{
		bFireAfterRaise = false;
		EquippedWeapon->StartFire();
		if (!bFireHeld)
		{
			EquippedWeapon->StopFire();
		}
	}
}

void UHuntWeaponActionComponent::StartReload()
{
	AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	AHuntWeapon* EquippedWeapon = Character->GetEquippedWeapon();
	if (!EquippedWeapon || CurrentAction == EHuntWeaponAction::Reloading || bBoltOpen || !Character->IsWeaponInHands())
	{
		return;
	}
	// 탄창이 가득이면 재장전하지 않는다. 약실만 비었으면(볼트 조작 중이 아닐 때) 볼트 조작으로 장전만 한다
	if (EquippedWeapon->GetAmmo() >= EquippedWeapon->GetMagazineCapacity())
	{
		if (!EquippedWeapon->IsChambered() && EquippedWeapon->GetAmmo() > 0 && CurrentAction == EHuntWeaponAction::None)
		{
			StartChamberAction();
		}
		return;
	}
	CancelFireAction();
	CurrentAction = EHuntWeaponAction::Reloading;
	bFireAfterRaise = false;
	EquippedWeapon->StopFire();
	// 조준 중이면 풀고 총을 든 준비 자세로 재장전한다
	Character->EnterReadyStance();

	bEmptyReload = EquippedWeapon->GetAmmo() == 0 && !EquippedWeapon->IsChambered();
	const float Duration = PlayWeaponActionAnims(EquippedWeapon->GetActionAnims(bEmptyReload ? &FHuntWeaponActionAnimSet::ReloadEmptyAnims : &FHuntWeaponActionAnimSet::ReloadAnims));
	// 1인칭 재장전 애니메이션이 없는 총은 바로 채운다(지금은 모든 총에 일반·빈 탄창 재장전이 있음)
	if (Duration > 0.f)
	{
		FTimerHandle ReloadTimer;
		GetWorld()->GetTimerManager().SetTimer(ReloadTimer, this, &UHuntWeaponActionComponent::FinishReload, Duration);
	}
	else
	{
		FinishReload();
	}
}

void UHuntWeaponActionComponent::CompleteReload()
{
	AHuntWeapon* EquippedWeapon = GetOwner<AHuntCharacter>()->GetEquippedWeapon();
	if (CurrentAction == EHuntWeaponAction::Reloading && EquippedWeapon)
	{
		EquippedWeapon->Refill();
	}
}

void UHuntWeaponActionComponent::FinishReload()
{
	AHuntWeapon* EquippedWeapon = GetOwner<AHuntCharacter>()->GetEquippedWeapon();
	CurrentAction = EHuntWeaponAction::None;
	// 빈 탄창 재장전 중에 이미 장전됐으면(멈치 치기 노티파이) 새 탄창에서 한 발 뺀 것이라 다시 채우지 않는다
	if (bEmptyReload && EquippedWeapon->IsChambered())
	{
		return;
	}
	// 노티파이가 없거나 재장전 몽타주가 끊겨 못 받았을 때를 위해 끝에서도 채운다(이미 찼으면 그대로)
	EquippedWeapon->Refill();
	if (EquippedWeapon->IsChambered())
	{
		return;
	}
	// 빈 탄창 재장전 애님은 노리쇠 멈춤 풀기까지 하므로 바로, 일반 재장전은 볼트 조작으로 장전한다
	if (bEmptyReload)
	{
		EquippedWeapon->ChamberRound();
	}
	else
	{
		StartChamberAction();
	}
}

void UHuntWeaponActionComponent::ChamberRound()
{
	AHuntWeapon* EquippedWeapon = GetOwner<AHuntCharacter>()->GetEquippedWeapon();
	// 볼트 조작(AN_ChamberRound 0.93초)·빈 탄창 재장전(M4 멈치 치기) 중에만. 재장전이 끊은 볼트 애님은 블렌드 아웃(0.2초)해도
	// 0.93초에 못 닿는다(0.53초부터 R을 막음). 막는 시점·블렌드 시간을 바꾸면 끊긴 애님에서 장전될 수 있다
	if ((CurrentAction == EHuntWeaponAction::FireAction || CurrentAction == EHuntWeaponAction::Reloading) && EquippedWeapon)
	{
		EquippedWeapon->ChamberRound();
		bBoltOpen = false;
	}
}

void UHuntWeaponActionComponent::OpenBolt()
{
	bBoltOpen = CurrentAction == EHuntWeaponAction::FireAction;
}

void UHuntWeaponActionComponent::EjectCase()
{
	AHuntWeapon* EquippedWeapon = GetOwner<AHuntCharacter>()->GetEquippedWeapon();
	if (EquippedWeapon)
	{
		EquippedWeapon->EjectCase();
	}
}

void UHuntWeaponActionComponent::StartChamberAction()
{
	AHuntWeapon* EquippedWeapon = GetOwner<AHuntCharacter>()->GetEquippedWeapon();
	const FHuntWeaponActionAnims& FireAnims = EquippedWeapon->GetActionAnims(&FHuntWeaponActionAnimSet::FireAnims);
	// 팔이 움직이는 볼트 조작이 없는 총(M4)은 바로 장전한다
	if (!FireAnims.FirstPerson)
	{
		EquippedWeapon->ChamberRound();
		return;
	}
	PendingFireAnims = &FireAnims;
	StartFireAction();
}

void UHuntWeaponActionComponent::PlayFireActionAnims(const FHuntWeaponActionAnims& Anims)
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	AHuntWeapon* EquippedWeapon = Character->GetEquippedWeapon();
	// 총만 움직이는 발사 동작(M4 노리쇠)은 바로 재생하고 조준을 그대로 둔다
	if (!Anims.FirstPerson)
	{
		PlayWeaponActionAnims(Anims);
		EquippedWeapon->EjectCase();
		EquippedWeapon->ChamberRound();
		return;
	}
	// 볼트 조작: 쏜 자세를 잠시 유지한다. 발사키를 누르고 있으면 뗄 때까지(StopFire)
	CurrentAction = EHuntWeaponAction::FirePending;
	PendingFireAnims = &Anims;
	FTimerDelegate OnDelayDone = FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (!bFireHeld)
		{
			StartFireAction();
		}
	});
	GetWorld()->GetTimerManager().SetTimer(FireActionDelayTimer, OnDelayDone, Character->GetWeaponDefinition()->FireActionDelay, false);
}

void UHuntWeaponActionComponent::StartFireAction()
{
	const float Duration = PlayWeaponActionAnims(*PendingFireAnims, FirstPersonFireActionSlot);
	CurrentAction = EHuntWeaponAction::FireAction;
	GetOwner<AHuntCharacter>()->EnterReadyStance();
	GetWorld()->GetTimerManager().SetTimer(FireActionTimer, this, &UHuntWeaponActionComponent::FinishFireAction, Duration);
}

void UHuntWeaponActionComponent::FinishFireAction()
{
	AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	CurrentAction = EHuntWeaponAction::None;
	bBoltOpen = false;
	// AN_ChamberRound를 빠뜨린 애님이어도 끝까지 조작했으면 장전한다(이미 장전됐으면 그대로)
	Character->GetEquippedWeapon()->ChamberRound();
	Character->ResumeHeldAim();
}

void UHuntWeaponActionComponent::CancelFireAction()
{
	if (CurrentAction != EHuntWeaponAction::FirePending && CurrentAction != EHuntWeaponAction::FireAction)
	{
		return;
	}
	// 볼트가 닫히기 전(AN_ChamberRound 전)이면 약실이 빈 채로 남아 재장전 뒤 다시 조작한다
	GetWorld()->GetTimerManager().ClearTimer(FireActionDelayTimer);
	GetWorld()->GetTimerManager().ClearTimer(FireActionTimer);
	CurrentAction = EHuntWeaponAction::None;
	// 3인칭 상체·총 메시는 재장전 애님이 덮어쓰고, 1인칭은 슬롯이 달라 직접 멈춘다
	GetOwner<AHuntCharacter>()->GetFirstPersonArms()->GetAnimInstance()->StopSlotAnimation(ActionBlendTime, FirstPersonFireActionSlot);
}

void UHuntWeaponActionComponent::ToggleHolster()
{
	AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	AHuntWeapon* EquippedWeapon = Character->GetEquippedWeapon();
	// 동작 중에는 막으므로 넣은 상태에서 다른 동작이 끝나(FinishReload·FinishFireAction) 자세를 바꾸는 일은 없다
	if (!EquippedWeapon || CurrentAction != EHuntWeaponAction::None)
	{
		return;
	}
	const bool bDraw = Character->IsWeaponHolstered();
	if (!bDraw)
	{
		// 조준·준비를 풀고 대기 자세로 두면 조준은 평소 속도로 풀린다. 연사와 총을 든 뒤 쏘기로 한 발사도 끊는다
		Character->EnterRelaxedStance();
		EquippedWeapon->StopFire();
		bFireAfterRaise = false;
	}
	CurrentAction = bDraw ? EHuntWeaponAction::Drawing : EHuntWeaponAction::Holstering;

	const float Duration = PlayWeaponActionAnims(EquippedWeapon->GetActionAnims(bDraw ? &FHuntWeaponActionAnimSet::DrawAnims : &FHuntWeaponActionAnimSet::HolsterAnims));
	// 동작 애니메이션이 없는 구성은 바로 바꾼다
	if (Duration > 0.f)
	{
		FTimerHandle HolsterTimer;
		GetWorld()->GetTimerManager().SetTimer(HolsterTimer, this, &UHuntWeaponActionComponent::FinishHolsterAction, Duration);
	}
	else
	{
		FinishHolsterAction();
	}
}

void UHuntWeaponActionComponent::SwapHolsteredWeapon()
{
	if (IsHolsterActionPlaying())
	{
		GetOwner<AHuntCharacter>()->SetWeaponHolstered(CurrentAction == EHuntWeaponAction::Holstering);
	}
}

void UHuntWeaponActionComponent::FinishHolsterAction()
{
	// 노티파이가 없거나 몽타주가 끊겨 못 받았을 때를 위해 끝에서도 바꾼다(이미 바꿨으면 그대로)
	SwapHolsteredWeapon();
	CurrentAction = EHuntWeaponAction::None;
}

float UHuntWeaponActionComponent::PlayWeaponActionAnims(const FHuntWeaponActionAnims& Anims, FName FirstPersonSlot)
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	AHuntWeapon* EquippedWeapon = Character->GetEquippedWeapon();
	// 3인칭 총 동작의 블렌드 인(초). 몽타주가 상체를 덮는 동안 위아래 시선(AO)이 빠지므로, 위아래를 보다 들어갈 때 상체가 확 끌려오지 않게 늦춘다(12-09)
	constexpr float ThirdPersonActionBlendInTime = 0.35f;

	const float Duration = Anims.FirstPerson ? Anims.FirstPerson->GetPlayLength() : 0.f;
	// 다른 애니메이션은 1인칭 길이에 맞춰 재생 속도를 바꾼다(1인칭이 없으면 원래 속도)
	auto RateFor = [Duration](const UAnimSequenceBase* Anim) { return Duration > 0.f ? Anim->GetPlayLength() / Duration : 1.f; };

	if (Anims.FirstPerson)
	{
		Character->GetFirstPersonArms()->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(Anims.FirstPerson, FirstPersonSlot, ActionBlendTime, ActionBlendTime);
	}
	if (Anims.ThirdPerson)
	{
		Character->GetMesh()->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(Anims.ThirdPerson, ThirdPersonActionSlot, ThirdPersonActionBlendInTime, ActionBlendTime, RateFor(Anims.ThirdPerson));
	}
	const AHuntWeapon* BodyWeapon = Character->GetWeaponEquip()->GetBodyWeapon();
	// shortcut: 렌즈 속 복제 총(LensWeapon)은 재생하지 않는다(재장전 중에는 조준하지 않음), 저배율 렌즈로 노리쇠가 보여 어색하면 같이 재생
	const TPair<USkeletalMeshComponent*, UAnimSequenceBase*> WeaponAnims[] = { { EquippedWeapon->GetMesh(), Anims.Weapon }, { BodyWeapon->GetMesh(), Anims.BodyWeapon },
		{ EquippedWeapon->GetSling(), Anims.Sling }, { BodyWeapon->GetSling(), Anims.BodySling } };
	for (const TPair<USkeletalMeshComponent*, UAnimSequenceBase*>& Pair : WeaponAnims)
	{
		if (Pair.Value)
		{
			Pair.Key->PlayAnimation(Pair.Value, false);
			Pair.Key->SetPlayRate(RateFor(Pair.Value));
		}
	}
	return Duration;
}
