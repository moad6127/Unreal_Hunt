// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Component/HuntWeaponMotionComponent.h"
#include "Character/HuntCharacter.h"
#include "GameFramework/Controller.h"
#include "HAL/IConsoleManager.h"
#include "Weapon/HuntWeapon.h"
#include "Weapon/Data/WeaponDefinition.h"
#include "Weapon/Attachment/WeaponAttachmentComponent.h"

// 카메라 펀치 켜고 끄기·크기 비교용. 화면 흔들림 옵션을 만들면 그 값으로 쓴다
static TAutoConsoleVariable<float> CVarHuntCameraPunch(TEXT("hunt.CameraPunch"), 1.f, TEXT("카메라 펀치 크기 배율(0 = 끔, 1 = 기본)"));

void UHuntWeaponMotionComponent::AddRecoil(const FRotator& Kick)
{
	const UWeaponDefinition* Definition = GetOwner<AHuntCharacter>()->GetWeaponDefinition();
	PendingRecoil += Kick;
	RecoilToRecover += Kick * (Definition ? Definition->RecoilRecovery : 0.f);
}

void UHuntWeaponMotionComponent::AddWeaponKick()
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	const UWeaponDefinition* Definition = Character->GetWeaponDefinition();
	if (!Definition)
	{
		return;
	}

	// 카메라 기준: -X = 뒤(얼굴 쪽), Pitch + = 총구 위
	const FHuntAttachmentStats Stats = Character->GetEquippedWeapon()->GetAttachments()->ComputeFinalStats();
	const float KickYaw = Definition->KickYaw * Stats.HorizontalRecoil;
	KickTargetLocation.X -= Definition->KickBack * Stats.VerticalRecoil;
	KickTargetRotation += FRotator(Definition->KickPitch * Stats.VerticalRecoil, FMath::FRandRange(-KickYaw, KickYaw), 0.f);
}

void UHuntWeaponMotionComponent::AddCameraPunch()
{
	// 매 발 크기를 이 범위에서 무작위로 바꾼다(연사가 기계적으로 느껴지지 않게)
	constexpr float MinRandomScale = 0.8f;
	constexpr float MaxRandomScale = 1.2f;

	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	const UWeaponDefinition* Definition = Character->GetWeaponDefinition();
	if (!Definition)
	{
		return;
	}

	const FHuntAttachmentStats Stats = Character->GetEquippedWeapon()->GetAttachments()->ComputeFinalStats();
	const float AimScale = FMath::Lerp(1.f, Definition->AimKickScale, Character->GetAimBlend());
	const float Scale = CVarHuntCameraPunch.GetValueOnGameThread() * AimScale * FMath::FRandRange(MinRandomScale, MaxRandomScale);

	// 현재 각도의 최고점은 목표에 더한 값의 2/e²배다. DA 값이 곧 최고점이 되게 거꾸로 곱한다
	constexpr float TargetPerPeak = UE_EULERS_NUMBER * UE_EULERS_NUMBER * 0.5f;
	PunchTargetPitch += Definition->PunchPitch * Stats.VerticalRecoil * Scale * TargetPerPeak;
}

void UHuntWeaponMotionComponent::Update(float DeltaSeconds)
{
	ApplyRecoil(DeltaSeconds);
	UpdateCameraPunch(DeltaSeconds);
	// 반동을 적용한 뒤의 시선으로 잰다
	UpdateWeaponSway(DeltaSeconds);
	UpdateWeaponKick(DeltaSeconds);
}

void UHuntWeaponMotionComponent::ApplyRecoil(float DeltaSeconds)
{
	AController* Controller = GetOwner<AHuntCharacter>()->GetController();
	if (!Controller)
	{
		return;
	}

	// 반동: 남은 반동을 RecoilSmoothTime에 걸쳐 조준선에 더하고, 다 적용됐고 연사 중이 아니면 되돌릴 몫을 천천히 뺀다
	const FRotator KickStep = ConsumePendingRecoil(DeltaSeconds);
	const FRotator RecoverStep = ConsumeRecoilRecovery(DeltaSeconds);
	AppliedRecoil = KickStep - RecoverStep;
	if (!AppliedRecoil.IsZero())
	{
		Controller->SetControlRotation(Controller->GetControlRotation() + AppliedRecoil);
	}
}

FRotator UHuntWeaponMotionComponent::ConsumePendingRecoil(float DeltaSeconds)
{
	const UWeaponDefinition* Definition = GetOwner<AHuntCharacter>()->GetWeaponDefinition();
	const float SmoothTime = Definition ? Definition->RecoilSmoothTime : 0.f;
	const FRotator KickStep = SmoothTime > 0.f ? PendingRecoil * FMath::Min(1.f, DeltaSeconds / SmoothTime) : PendingRecoil;
	PendingRecoil -= KickStep;
	return KickStep;
}

FRotator UHuntWeaponMotionComponent::ConsumeRecoilRecovery(float DeltaSeconds)
{
	// 사격을 멈춘 뒤 반동이 원래 조준점으로 돌아오는 속도. 높을수록 빨리 돌아온다
	constexpr float RecoilRecoverySpeed = 6.f;

	const AHuntWeapon* EquippedWeapon = GetOwner<AHuntCharacter>()->GetEquippedWeapon();
	if (!PendingRecoil.IsNearlyZero(0.01f) || (EquippedWeapon && EquippedWeapon->IsAutoFiring()))
	{
		return FRotator::ZeroRotator;
	}

	const FRotator RecoverStep = RecoilToRecover * FMath::Min(1.f, DeltaSeconds * RecoilRecoverySpeed);
	RecoilToRecover -= RecoverStep;
	return RecoverStep;
}

void UHuntWeaponMotionComponent::UpdateCameraPunch(float DeltaSeconds)
{
	// 펀치 곡선은 (각속도 × 시간)이 2일 때 최고점, 이 값일 때 최고점의 10%로 줄어든다
	constexpr float SettleAngle = 6.7f;
	// 총이 없을 때(남은 펀치를 마저 되돌릴 때) 쓰는 시간(초)
	constexpr float UnarmedDuration = 0.1f;

	// 줄어드는 목표를 스프링이 따라가서 첫 프레임에 확 튀지 않고 부드럽게 출발해 올라간다. 감쇠 1(임계 감쇠): 떨지 않고 한 번에 돌아온다
	const UWeaponDefinition* Definition = GetOwner<AHuntCharacter>()->GetWeaponDefinition();
	const float AngularSpeed = SettleAngle / (Definition ? Definition->PunchDuration : UnarmedDuration);
	// 목표를 스프링 앞뒤로 반씩 줄여 프레임 속도가 달라도 최고점이 거의 같게 한다
	const float HalfStepDecay = FMath::Exp(-AngularSpeed * DeltaSeconds * 0.5f);
	PunchTargetPitch *= HalfStepDecay;
	FMath::SpringDamper(PunchPitch, PunchPitchVelocity, PunchTargetPitch, 0.f, DeltaSeconds, AngularSpeed / UE_TWO_PI, 1.f);
	PunchTargetPitch *= HalfStepDecay;
}

void UHuntWeaponMotionComponent::UpdateWeaponSway(float DeltaSeconds)
{
	// 무기 흔들림: 시선 회전 속도(도/초)에 곱해 총을 반대로 기울이는 비율
	constexpr float SwayAmount = 0.02f;
	// 흔들림 최대 각도(도)
	constexpr float MaxSwayAngle = 10.f;
	// 흔들림이 목표를 따라가고 제자리로 돌아오는 속도. 낮을수록 총이 늦게 따라온다
	constexpr float SwayInterpSpeed = 8.f;

	// 무기 흔들림: 시선을 돌린 반대 방향으로 총을 기울였다가 보간으로 제자리로 돌린다
	const FRotator ControlRotation = GetOwner<AHuntCharacter>()->GetControlRotation();
	const FRotator Turn = ControlRotation - PrevControlRotation;
	PlayerLookDelta = (Turn - AppliedRecoil).GetNormalized();
	if (DeltaSeconds > 0.f)
	{
		const FRotator LookSpeed = Turn.GetNormalized() * (1.f / DeltaSeconds);
		const float TargetPitch = FMath::Clamp(-LookSpeed.Pitch * SwayAmount, -MaxSwayAngle, MaxSwayAngle);
		const float TargetYaw = FMath::Clamp(-LookSpeed.Yaw * SwayAmount, -MaxSwayAngle, MaxSwayAngle);
		// 좌우로 돌릴 때 살짝 기울여 무게감을 준다
		WeaponSway = FMath::RInterpTo(WeaponSway, FRotator(TargetPitch, TargetYaw, TargetYaw * 0.5f), DeltaSeconds, SwayInterpSpeed);
	}
	PrevControlRotation = ControlRotation;
}

void UHuntWeaponMotionComponent::UpdateWeaponKick(float DeltaSeconds)
{
	// 총 킥이 목표 위치로 튀어 나가는 속도. 높을수록 한 발이 날카롭게 튄다
	constexpr float KickSnapSpeed = 30.f;

	// 목표는 KickRecoverySpeed로 0으로 돌아가고, 현재 값은 KickSnapSpeed로 목표를 빠르게 따라간다
	const UWeaponDefinition* Definition = GetOwner<AHuntCharacter>()->GetWeaponDefinition();
	const float KickRecoverySpeed = Definition ? Definition->KickRecoverySpeed : 0.f;
	KickTargetLocation = FMath::VInterpTo(KickTargetLocation, FVector::ZeroVector, DeltaSeconds, KickRecoverySpeed);
	KickTargetRotation = FMath::RInterpTo(KickTargetRotation, FRotator::ZeroRotator, DeltaSeconds, KickRecoverySpeed);
	KickLocation = FMath::VInterpTo(KickLocation, KickTargetLocation, DeltaSeconds, KickSnapSpeed);
	KickRotation = FMath::RInterpTo(KickRotation, KickTargetRotation, DeltaSeconds, KickSnapSpeed);
}
