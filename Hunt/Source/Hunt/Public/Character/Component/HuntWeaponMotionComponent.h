// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HuntWeaponMotionComponent.generated.h"

/**
 * 쏘거나 시선을 돌릴 때 조준선·총·화면이 움직이는 양(AHuntCharacter 소유). 조준선 반동은 직접 적용하고,
 * 총 킥·흔들림·카메라 펀치는 계산만 해서 캐릭터가 팔과 카메라에 적용한다
 */
UCLASS()
class HUNT_API UHuntWeaponMotionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// 매 프레임 값을 갱신한다. 적용 순서가 정해져 있어 컴포넌트 Tick 대신 캐릭터 Tick이 카메라·팔을 옮기기 전에 부른다
	void Update(float DeltaSeconds);

	// 발사 반동. Kick만큼 조준선을 RecoilSmoothTime 동안 올리고, 사격을 멈추면 RecoilRecovery 비율만큼 되돌린다
	void AddRecoil(const FRotator& Kick);

	// 장착한 총의 킥(화면에 보이는 총 반동)을 한 발 더한다. 연사하면 쌓이고 KickRecoverySpeed로 돌아온다
	void AddWeaponKick();

	// 카메라 펀치(쏠 때 화면만 짧게 튀는 연출)를 한 발 더한다. 조준점·탄착은 바뀌지 않고 PunchDuration 안에 제자리로 돌아온다
	void AddCameraPunch();

	// 무기 흔들림과 총 킥(카메라 기준)
	const FRotator& GetSway() const { return WeaponSway; }
	const FVector& GetKickLocation() const { return KickLocation; }
	const FRotator& GetKickRotation() const { return KickRotation; }

	// 카메라 펀치 각도(위로, 도). 배율 보정 전
	float GetPunchPitch() const { return PunchPitch; }

	// 이번 프레임에 플레이어가 직접 돌린 시선(반동은 뺀 값). 조준경 그림자가 쓴다
	const FRotator& GetPlayerLookDelta() const { return PlayerLookDelta; }

private:
	// 조준선 반동. 이번 프레임에 적용할 몫을 꺼내고 남은 양을 줄인다
	void ApplyRecoil(float DeltaSeconds);
	FRotator ConsumePendingRecoil(float DeltaSeconds);
	FRotator ConsumeRecoilRecovery(float DeltaSeconds);
	void UpdateCameraPunch(float DeltaSeconds);
	void UpdateWeaponSway(float DeltaSeconds);
	void UpdateWeaponKick(float DeltaSeconds);

	// 총 킥(카메라 기준). 목표는 매 발 더해지고 0으로 돌아가며, 현재 값이 목표를 빠르게 따라간다
	FVector KickTargetLocation = FVector::ZeroVector;
	FRotator KickTargetRotation = FRotator::ZeroRotator;
	FVector KickLocation = FVector::ZeroVector;
	FRotator KickRotation = FRotator::ZeroRotator;

	// 카메라 펀치(위로, 도). 목표는 매 발 더해지고 0으로 줄어들며, 현재 각도가 스프링으로 목표를 따라간다
	float PunchTargetPitch = 0.f;
	float PunchPitch = 0.f;
	float PunchPitchVelocity = 0.f;

	// 현재 무기 흔들림(카메라 기준 회전)과 회전 속도 계산용 직전 컨트롤 회전
	FRotator WeaponSway = FRotator::ZeroRotator;
	FRotator PrevControlRotation = FRotator::ZeroRotator;

	// 이번 프레임에 조준선에 적용한 반동(되돌린 몫 포함)
	FRotator AppliedRecoil = FRotator::ZeroRotator;
	FRotator PlayerLookDelta = FRotator::ZeroRotator;

	// 아직 조준선에 적용하지 않은 반동과, 사격을 멈추면 되돌릴 반동
	FRotator PendingRecoil = FRotator::ZeroRotator;
	FRotator RecoilToRecover = FRotator::ZeroRotator;
};
