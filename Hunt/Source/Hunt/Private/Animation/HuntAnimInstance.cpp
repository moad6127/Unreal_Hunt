// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/HuntAnimInstance.h"
#include "Character/HuntCharacter.h"
#include "Character/Component/HuntWeaponActionComponent.h"
#include "Character/Component/HuntWeaponEquipComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Weapon/HuntWeapon.h"
#include "Animation/WeaponLayer/HuntWeaponLayersAnimInstance.h"
#include "Weapon/Attachment/Data/GripAttachmentDefinition.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Curves/CurveVector.h"

void UHuntAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	Character = Cast<AHuntCharacter>(TryGetPawnOwner());
	if (Character)
	{
		PrevActorYaw = Character->GetActorRotation().Yaw;
	}
}

void UHuntAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	// 에디터 프리뷰에는 캐릭터가 없으므로 값을 덮어쓰지 않는다
	if (!Character)
	{
		return;
	}

	UpdateVelocity();
	UpdateLandRecovery(DeltaSeconds);
	UpdateShouldMove(DeltaSeconds);
	UpdateLean(DeltaSeconds);
	UpdateFoldedDirections(DeltaSeconds);
	UpdateGaitBlend();
	UpdateMovingBackward(DeltaSeconds);
	UpdateSprintBlend(DeltaSeconds);
	UpdateStanceAlphas();
	UpdateAimTransition();
	ActionSlotWeight = CalcSlotMontageLocalWeight(UHuntWeaponActionComponent::ThirdPersonActionSlot);
	ActionMontageWeight = GetSlotMontageGlobalWeight(UHuntWeaponActionComponent::ThirdPersonActionSlot);
	// 오른손이 먼저: 대기 손 기준으로 총이 붙는 위치를 바꾸므로, 왼손 목표는 그 뒤의 총 위치로 계산해야 한다
	UpdateRightHandIK();
	UpdateLeftHandIK();
	UpdateAimPitch();
	UpdateTurnInPlace(DeltaSeconds);
	UpdateLegStance(DeltaSeconds);
	UpdatePlantTimes();
	UpdateFootLock(DeltaSeconds);
}

FVector UHuntAnimInstance::GetFootLocal(int32 Side) const
{
	static const FName FootBones[2] = {TEXT("foot_l"), TEXT("foot_r")};

	// 컴포넌트 공간 발 위치(+X = 캐릭터 왼쪽). 지난 프레임 최종 포즈 기준
	return GetOwningComponent()->GetBoneLocation(FootBones[Side], EBoneSpaces::ComponentSpace);
}

bool UHuntAnimInstance::TryPlayGaitStop(float DeltaSeconds)
{
	// 다리가 몸 기준 앞·뒤·옆 걸음에서 이 각도(도) 안일 때만. 대각선으로 갈 때는 몸이 돌아(RootYawOffset) 앞걸음·뒷걸음이 되므로 앞·뒤 클립을 쓴다
	constexpr float MaxSideLegAngle = 15.f;
	// 뒤 대각선 걷기는 몸이 덜 돌아 다리가 원래 12도쯤 비스듬하다. 그만큼 앞·뒤는 넓게 잡는다
	constexpr float MaxForwardLegAngle = 25.f;
	// 실제 이동 방향은 이만큼(도)까지 달라도 된다. 대각선에서 두 키를 조금 차이 나게 떼면 방향이 먼저 돌고 다리는 아직 원래 걸음이다
	constexpr float MaxMoveAngle = 40.f;
	// 클립 속도와의 비율 범위. 이보다 느리면 걸음도 재생 속도 대신 보폭이 바뀌고(UpdateGaitBlend), 빠르면 질주에서 줄어드는 중이다
	const FVector2D SpeedRange(0.85f, 1.05f);
	// 뒤 대각선은 같은 뒷걸음을 정뒤보다 빠르게 걷고, 뒤 키를 먼저 떼면 1.5배까지 빨라진다. 뒤로는 질주가 없어 넓혀도 된다
	constexpr float MaxBackwardSpeedRatio = 1.5f;

	// 클립은 두 발을 나란히 두고 끝난다. 준비·조준은 사격 자세로 서야 하므로 쓰지 않는다
	if (ShootingLegsAlpha > 0.f || !Character->GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}
	// 키를 뗀 프레임에는 이미 한 번 제동됐으므로 지난 프레임 속도를 쓴다
	const float Speed = PrevVelocity.Size2D();
	for (const FHuntGaitStop& Stop : GaitStops)
	{
		const float StopAngle = FMath::Abs(Stop.MoveDirection);
		const bool bBackwardStop = StopAngle > 90.f;
		const float MaxLegAngle = StopAngle == 90.f ? MaxSideLegAngle : MaxForwardLegAngle;
		const float MaxSpeedRatio = bBackwardStop ? MaxBackwardSpeedRatio : SpeedRange.Y;
		const float LegAngle = FMath::Abs(FRotator::NormalizeAxis(GetLegDirection() - Stop.MoveDirection));
		const float MoveAngle = FMath::Abs(FRotator::NormalizeAxis(Direction - Stop.MoveDirection));
		// 골반이 뒤를 향한 옆걸음(LB·RB)은 다리 모양이 옆 클립(LF·RF)과 달라 뒤 클립만 쓴다
		if (bMovingBackward == bBackwardStop && LegAngle <= MaxLegAngle && MoveAngle <= MaxMoveAngle && Speed >= Stop.Speed * SpeedRange.X && Speed <= Stop.Speed * MaxSpeedRatio)
		{
			return PlayGaitStopClip(Stop, Speed, DeltaSeconds);
		}
	}
	return false;
}

bool UHuntAnimInstance::GetStepPhase(float& OutPhase) const
{
	const FMarkerSyncAnimPosition Step = GetSyncGroupPosition(TEXT("Locomotion"));
	if (!Step.IsValid())
	{
		return false;
	}
	OutPhase = (Step.PreviousMarkerName == TEXT("Foot_R") ? 0.5f : 0.f) + Step.PositionBetweenMarkers * 0.5f;
	return true;
}

bool UHuntAnimInstance::PlayGaitStopClip(const FHuntGaitStop& Stop, float Speed, float DeltaSeconds)
{
	// 클립에서 키를 떼는 시각(초). 그 앞에는 원래 걸음이 들어 있다(make_tracks.py의 PRE)
	constexpr float ReleaseTime = 0.2f;
	// 클립 시작은 지금 걸음과 거의 같은 자세라 짧게 섞고, 끝은 대기 자세로 길게 섞는다
	constexpr float BlendInTime = 0.1f;
	constexpr float BlendOutTime = 0.3f;
	// 이보다 빨리 재생하면 서두르는 것처럼 보인다
	constexpr float MaxPlayRate = 1.25f;

	float StepPhase = 0.f;
	if (!GetStepPhase(StepPhase) || Stop.Clips.IsEmpty())
	{
		return false;
	}
	// 걸음 위치는 지난 프레임 값이라 한 프레임을 더한다
	const float PlayRate = FMath::Min(Speed / Stop.Speed, MaxPlayRate);
	const float Phase = StepPhase + DeltaSeconds * PlayRate / Stop.CycleTime;
	// 바로 다음 시점의 클립을 고르고, 거기까지 모자란 만큼은 그 클립의 뗌 이전 걸음부터 재생해 자세를 잇는다
	const float Slot = FMath::Frac(Phase - Stop.FirstPhase) * Stop.Clips.Num();
	const int32 Index = FMath::CeilToInt32(Slot);
	const float Wait = (Index - Slot) / Stop.Clips.Num() * Stop.CycleTime;
	UAnimSequenceBase* Clip = Stop.Clips[Index % Stop.Clips.Num()];
	if (!Clip)
	{
		return false;
	}
	GaitStopEndTime = Clip->GetPlayLength() - BlendOutTime;
	GaitStopMontage = PlaySlotAnimationAsDynamicMontage(Clip, TEXT("DefaultSlot"), BlendInTime, BlendOutTime, PlayRate, 1, BlendOutTime / PlayRate, ReleaseTime - Wait);
	// 디딘 발이 밀리지 않게 몸(루트)이 향한 쪽을 기준으로 간다. 메시는 Y축이 앞이라 90도를 뺀다
	GaitStopWorldYaw = Character->GetActorRotation().Yaw + RootYawOffset - 90.f;
	GaitStopLocation = Character->GetActorLocation();
	Character->GetCharacterMovement()->ProcessRootMotionPreConvertToWorld.BindUObject(this, &UHuntAnimInstance::OrientGaitStopRootMotion);
	return GaitStopMontage != nullptr;
}

FTransform UHuntAnimInstance::OrientGaitStopRootMotion(const FTransform& LocalRootMotion, UCharacterMovementComponent* Movement, float DeltaSeconds)
{
	// 이번 프레임에 끊은 클립도 이미 뽑힌 루트 모션이 한 번 더 온다. 돌리지 않으면 남은 속도가 시선 쪽으로 튄다
	if (!IsGaitStopPlaying())
	{
		return LocalRootMotion;
	}
	const FVector Move = LocalRootMotion.GetTranslation();
	FTransform Oriented = LocalRootMotion;
	GaitStopLocation += FRotator(0.f, GaitStopWorldYaw, 0.f).RotateVector(Move);
	Oriented.SetTranslation(FRotator(0.f, GaitStopWorldYaw - GetOwningComponent()->GetComponentRotation().Yaw, 0.f).RotateVector(Move));
	return Oriented;
}

bool UHuntAnimInstance::IsGaitStopPlaying() const
{
	return GaitStopMontage && GetInstanceForMontage(GaitStopMontage);
}

bool UHuntAnimInstance::AreHipsSettled() const
{
	return bHipsBackwardTarget == bMovingBackward && TimeSinceHipsSwitch >= HipsBlendTime;
}

void UHuntAnimInstance::RequestStopFoot(int32 Side, bool bPlant)
{
	if (bSkipStopFeet)
	{
		bSkipStopFeet = false;
		return;
	}
	Feet[Side].bLockRequested = true;
	// ALS Plant 전환 크로스페이드가 0.1초라 다리가 디딘 포즈로 옮겨진 뒤에 고정한다
	Feet[Side].LockDelay = bPlant ? 0.1f : 0.f;
	if (UAnimSequenceBase* StopDown = Side == 0 ? StopDownAnimL : StopDownAnimR)
	{
		// ALS PlayTransition 값: 블렌드 0.2초, 재생 1.5배
		PlaySlotAnimationAsDynamicMontage(StopDown, TEXT("DefaultSlot"), 0.2f, 0.2f, 1.5f);
	}
}

void UHuntAnimInstance::AnimNotify_HuntStopLockL() { RequestStopFoot(0, false); }
void UHuntAnimInstance::AnimNotify_HuntStopLockR() { RequestStopFoot(1, false); }
void UHuntAnimInstance::AnimNotify_HuntStopPlantL() { RequestStopFoot(0, true); }
void UHuntAnimInstance::AnimNotify_HuntStopPlantR() { RequestStopFoot(1, true); }

void UHuntAnimInstance::UpdateLegStance(float DeltaSeconds)
{
	// 이동 중에는 서 있는 하체가 보이지 않으므로 전환을 이 시간(초)에 끝내 둔다. 멈췄을 때 발을 또 옮기지 않는다
	constexpr float MovingLegStanceTime = 0.4f;

	// 서 있는 자세: 대기가 아니면(준비·조준) Lyra 사격 자세(왼발 앞), 대기면 ALS 기본자세(두 발 나란히)
	// 들기와 내리기는 발 옮기는 순서가 달라 클립이 따로다. 한 자세로 다 선 뒤에만 고르고, 도중에 되돌리면 같은 클립을 거꾸로 지난다
	const bool bShootingLegs = !Character->WantsRelaxedStance();
	if (ShootingLegsAlpha <= 0.f || ShootingLegsAlpha >= 1.f)
	{
		LegTransitionAnim = bShootingLegs ? LegRaiseAnim : LegLowerAnim;
	}
	if (!LegTransitionAnim)
	{
		return;
	}
	// 멈춤 클립이 블렌드 아웃까지 끝날 때는 클립을 고를 때의 자세로 착지한다. 그동안 자세가 바뀌면 전환 애니메이션이 클립에 가려져 발이 끌려간다
	const float ClipLength = LegTransitionAnim->GetPlayLength();
	if (!IsGaitStopPlaying())
	{
		ShootingLegsAlpha = FMath::FInterpConstantTo(ShootingLegsAlpha, bShootingLegs ? 1.f : 0.f, DeltaSeconds, 1.f / (bShouldMove ? MovingLegStanceTime : ClipLength));
	}
	ShootingLegsTime = (LegTransitionAnim == LegRaiseAnim ? ShootingLegsAlpha : 1.f - ShootingLegsAlpha) * ClipLength;
}

void UHuntAnimInstance::UpdatePlantTimes()
{
	// ALS Plant 시간(초, 걷기 사이클 1.133초): {정면, 왼쪽, 오른쪽}. 뒷걸음과 앞걸음이 따로 있고, 사이 방향은 보간한다
	constexpr float PlantSecondsL[2][3] = {{0.133f, 0.2f, 0.233f}, {0.133f, 0.133f, 0.233f}};
	constexpr float PlantSecondsR[2][3] = {{0.7f, 0.8f, 0.766f}, {0.7f, 0.8f, 0.7f}};
	const float LegDirection = GetLegDirection();
	const float SideAlpha = FMath::Clamp((bMovingBackward ? 180.f - FMath::Abs(LegDirection) : FMath::Abs(LegDirection)) / 90.f, 0.f, 1.f);
	const int32 PlantRow = bMovingBackward ? 1 : 0;
	const int32 PlantSide = LegDirection < 0.f ? 1 : 2;
	PlantTimeL = FMath::Lerp(PlantSecondsL[PlantRow][0], PlantSecondsL[PlantRow][PlantSide], SideAlpha) / 1.133f;
	PlantTimeR = FMath::Lerp(PlantSecondsR[PlantRow][0], PlantSecondsR[PlantRow][PlantSide], SideAlpha) / 1.133f;
}

bool UHuntAnimInstance::IsGaitStopBlocked() const
{
	// 클립대로 갔어야 할 자리에서 이만큼(cm) 벗어나면 막힌 것으로 본다. 루트 모션 중에는 막혀도 속도가 줄지 않아 위치로 안다
	constexpr double MaxLocationError = 5.0;
	return bGaitStopActive && FVector::Dist2D(Character->GetActorLocation(), GaitStopLocation) > MaxLocationError;
}

bool UHuntAnimInstance::ShouldLeaveSettledGaitStop() const
{
	// 이 속도(cm/s) 아래면 두 발을 다 딛고 몸도 거의 섰다. 그 뒤 클립에는 숨 고르듯 가라앉는 움직임만 남는다
	constexpr float SettledSpeed = 5.f;
	const bool bWantsTurn = FMath::Abs(RootYawOffset) > TurnStartAngle;
	return bGaitStopActive && GroundSpeed < SettledSpeed && (bWantsTurn || !Character->WantsRelaxedStance());
}

void UHuntAnimInstance::InterruptGaitStop()
{
	// 슬롯 몽타주가 점프·웅크리기·제자리 회전·사격 자세를 덮으므로 끊는다
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	const bool bNewMove = !Movement->GetCurrentAcceleration().IsNearlyZero() || Movement->IsFalling() || Character->bIsCrouched;
	const bool bBlocked = IsGaitStopBlocked();
	if (bNewMove || bBlocked || ShouldLeaveSettledGaitStop())
	{
		// 섞여 나가는 동안 루트 모션이 남으면 다시 움직이는 게 그만큼 늦는다. 바로 꺼서 지금 속도에서 이동 입력을 받게 한다
		if (FAnimMontageInstance* Instance = GetActiveInstanceForMontage(GaitStopMontage))
		{
			Instance->PushDisableRootMotion();
		}
		Montage_Stop(0.2f, GaitStopMontage);
	}
	if (bBlocked)
	{
		// 발을 딛기 전에 끊겼으므로 끝까지 재생했을 때의 발 처리(UpdateGaitStop)를 하지 않고 보통 멈춤으로 넘긴다
		bGaitStopActive = false;
	}
}

void UHuntAnimInstance::UpdateFootLock(float DeltaSeconds)
{
	// 제자리 회전 중이나 하체 전환 중에는 애니메이션이 발을 옮기므로 고정하지 않는다
	// 멈춤 클립 중에도 애니메이션이 발과 몸을 옮긴다. 이번 프레임에 끊은 클립도 아직 섞여 있으므로 재생 중이었던 것으로 본다
	const bool bLegTransition = ShootingLegsAlpha > 0.f && ShootingLegsAlpha < 1.f;
	const bool bGaitStop = GaitStopMontage && Montage_IsActive(GaitStopMontage);
	if (bGaitStop)
	{
		InterruptGaitStop();
	}
	// 웅크린 발은 서 있는 발 높이(StandingFootZ)와 달라 고정하지 않는다
	const bool bStanding = !bShouldMove && !bIsFalling && !bIsCrouched && TurnDirection == 0 && !bLegTransition && !bGaitStop;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		UpdateFootLockSide(Side, bStanding, DeltaSeconds);
	}
}

void UHuntAnimInstance::UpdateFootLockSide(int32 Side, bool bStanding, float DeltaSeconds)
{
	// 서 있는 발의 높이(cm, 대기 자세 ik_foot Z). 발을 고정할 때 이 높이에 둔다
	constexpr float StandingFootZ = 8.9f;
	// 움직이기 시작할 때 고정을 푸는 시간(초)
	constexpr float FootUnlockTime = 0.15f;

	const FTransform& MeshTransform = GetOwningComponent()->GetComponentTransform();
	FFootLock& Foot = Feet[Side];
	FVector Target = Foot.LockedWorld;
	const float FootLockCurve = GetCurveValue(Side == 0 ? TEXT("FootLock_L") : TEXT("FootLock_R"));
	// Stop_Down의 FootLock 커브 +1: 아직 안 디딘 반대쪽 발을 지금 자리에 고정한다
	if (bStanding && !Foot.bLocked && !Foot.bLockRequested && FootLockCurve >= 0.99f)
	{
		Foot.bLockRequested = true;
		Foot.LockDelay = 0.f;
	}
	// 고정은 ABP Stop 상태의 노티파이가 요청한다(ALS (N) Stop States). Plant는 다리가 디딘 포즈로 옮겨진 뒤에 고정한다
	if (Foot.bLockRequested)
	{
		Foot.LockDelay -= DeltaSeconds;
	}
	const bool bLockNow = Foot.bLockRequested && Foot.LockDelay <= 0.f;
	if (!bStanding || (!Foot.bLocked && !bLockNow))
	{
		// 움직이기 시작하면 고정을 짧게 풀어 발이 순간 이동하지 않게 한다
		Foot.bLocked = false;
		Foot.bLockRequested = Foot.bLockRequested && bStanding;
		Foot.Alpha = FMath::FInterpConstantTo(Foot.Alpha, 0.f, DeltaSeconds, 1.f / FootUnlockTime);
	}
	else if (!Foot.bLocked)
	{
		// 지금 자리(지난 프레임 최종 포즈)의 바닥 높이에 고정한다
		FVector FootLocal = GetFootLocal(Side);
		FootLocal.Z = StandingFootZ;
		Foot.LockedWorld = MeshTransform.TransformPosition(FootLocal);
		Foot.Alpha = 1.f;
		Foot.bLocked = true;
		Foot.bLockRequested = false;
		Target = Foot.LockedWorld;
	}
	else
	{
		// ALS SetFootLocking: Stop_Down의 FootLock 커브(-1 = 풀림)만큼 고정을 푼다. 커브가 돌아오면 그 자리에 다시 고정한다
		const float LockCurve = 1.f + FMath::Clamp(FootLockCurve, -1.f, 0.f);
		if (LockCurve < Foot.Alpha)
		{
			Foot.Alpha = LockCurve;
		}
		else if (Foot.Alpha < 1.f && LockCurve >= 0.99f)
		{
			Foot.bLocked = false;
			Foot.bLockRequested = true;
			Foot.LockDelay = 0.f;
		}
	}
	(Side == 0 ? FootLockAlphaL : FootLockAlphaR) = Foot.Alpha;
	(Side == 0 ? FootLockLocationL : FootLockLocationR) = MeshTransform.InverseTransformPosition(Target);
}

void UHuntAnimInstance::UpdateVelocity()
{
	const FVector Velocity = Character->GetVelocity();
	GroundSpeed = Velocity.Size2D();
	VelocityDirection = GroundSpeed > KINDA_SMALL_NUMBER ? FRotator::NormalizeAxis(Velocity.Rotation().Yaw - Character->GetActorRotation().Yaw) : 0.f;
	// 이동 블렌드스페이스는 돌아간 몸 기준 방향으로 고른다(몸이 이동 방향 쪽으로 돌아가 있으면 옆걸음이 대각선 걸음이 된다)
	Direction = GroundSpeed > KINDA_SMALL_NUMBER ? FRotator::NormalizeAxis(VelocityDirection - RootYawOffset) : 0.f;
}

void UHuntAnimInstance::UpdateLandRecovery(float DeltaSeconds)
{
	// UpdateShouldMove 전에 부른다: bIsFalling이 아직 지난 프레임 값이라 착지한 프레임을 알 수 있다
	const bool bLanded = bIsFalling && !Character->GetCharacterMovement()->IsFalling();
	LandRecoveryTime = bLanded ? 0.f : LandRecoveryTime + DeltaSeconds;
}

void UHuntAnimInstance::UpdateShouldMove(float DeltaSeconds)
{
	// 키를 떼고 이 속도(cm/s) 아래가 되면 ABP Stop 상태로 간다(ALS ShouldMove 값 150)
	constexpr float StopBrakeSpeed = 150.f;

	// ALS ShouldMove 방식: 입력이 있거나 멈춤 속도(StopBrakeSpeed)보다 빠르면 이동 중. 그 아래면 ABP Stop 상태로 간다
	// 다른 플레이어 캐릭터(시뮬레이티드 프록시)는 입력(가속)을 모르므로 입력이 있는 것으로 보고 속도로만 판정한다
	const bool bHasMovementInput = Character->GetLocalRole() == ROLE_SimulatedProxy
		|| !Character->GetCharacterMovement()->GetCurrentAcceleration().IsNearlyZero();
	const bool bWantsMove = GroundSpeed > 3.f && (bHasMovementInput || GroundSpeed > StopBrakeSpeed);
	bIsCrouched = Character->bIsCrouched;
	UpdateGaitStop(bHasMovementInput, bWantsMove, DeltaSeconds);
	// 클립 중에는 ABP를 Move에 둔다. 클립이 섞여 들어오는 동안 아래 포즈가 Plant·Idle로 바뀌면 발이 밀리고 흔들린다
	bShouldMove = bWantsMove || bGaitStopActive;
	bIsFalling = Character->GetCharacterMovement()->IsFalling();
}

void UHuntAnimInstance::UpdateGaitStop(bool bHasMovementInput, bool bWantsMove, float DeltaSeconds)
{
	// 이만큼(초) 움직인 뒤에만 멈춤 클립을 쓴다. 그 전에는 다리가 아직 온전한 걸음이 아니라 클립과 이어지지 않고, 톡 눌러도 멀리 간다
	constexpr float MinMoveTime = 0.5f;

	// bShouldMove는 아직 지난 프레임 값이다(움직이다 멈추는 순간을 안다)
	const bool bWasClipActive = bGaitStopActive;
	bGaitStopActive = GaitStopMontage && Montage_IsActive(GaitStopMontage) && Montage_GetPosition(GaitStopMontage) < GaitStopEndTime;
	// 클립은 서 있는 걸음용이라 웅크린 동안은 쓰지 않는다. 맞는 클립이 없으면 ABP의 보통 멈춤으로 선다
	const bool bReleased = !bHasMovementInput && MoveInputTime >= MinMoveTime;
	if (bReleased && bShouldMove && !bIsCrouched && !bGaitStopActive && AreHipsSettled())
	{
		bGaitStopActive = TryPlayGaitStop(DeltaSeconds);
	}
	MoveInputTime = bHasMovementInput ? MoveInputTime + DeltaSeconds : 0.f;
	// 앞·뒤·옆 멈춤은 두 발이 대기 자세보다 좁게 선다. 대기로 섞이는 동안 발이 끌리지 않게 딛은 자리에 고정한다
	if (bWasClipActive && !bGaitStopActive && !bWantsMove)
	{
		for (FFootLock& Foot : Feet)
		{
			Foot.bLockRequested = true;
			Foot.LockDelay = 0.f;
		}
	}
	// 클립이 끝나며 들어가는 Stop 상태에서는 발이 이미 제자리라 발 고정·Stop_Down을 하지 않는다
	bSkipStopFeet = !bWantsMove && (bSkipStopFeet || (bWasClipActive && !bGaitStopActive));
}

void UHuntAnimInstance::UpdateLean(float DeltaSeconds)
{
	// 기울기가 가속 변화를 따라가는 속도(ALS GroundedLeanInterpSpeed = 4)
	constexpr float LeanInterpSpeed = 4.f;

	const FVector Velocity = Character->GetVelocity();
	// 기울기(ALS CalculateRelativeAccelerationAmount + InterpLeanAmount): 속도 변화(가속)를 캐릭터 기준으로 바꿔
	// 가속 중이면 최대 가속, 감속 중이면 최대 제동으로 나눈 비율(-1~1). ABP가 ALS_N_Lean 애디티브로 몸을 그쪽으로 기울인다
	if (DeltaSeconds > KINDA_SMALL_NUMBER)
	{
		const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
		const FVector Accel = (Velocity - PrevVelocity) / DeltaSeconds;
		const float MaxAccel = FVector::DotProduct(Accel, Velocity) > 0.f ? Movement->GetMaxAcceleration() : Movement->GetMaxBrakingDeceleration();
		// 몸(루트)이 RootYawOffset만큼 돌아가 있으면 그 몸 기준으로 기울인다
		const FVector Relative = (Character->GetActorRotation() + FRotator(0.f, RootYawOffset, 0.f)).UnrotateVector(Accel.GetClampedToMaxSize(MaxAccel)) / FMath::Max(MaxAccel, 1.f);
		// 앞·뒤·옆 멈춤 클립에는 제동에 버티는 상체가 이미 들어 있다
		const float LeanScale = bGaitStopActive ? 0.f : 1.f;
		LeanFB = FMath::FInterpTo(LeanFB, Relative.X * LeanScale, DeltaSeconds, LeanInterpSpeed);
		LeanLR = FMath::FInterpTo(LeanLR, Relative.Y * LeanScale, DeltaSeconds, LeanInterpSpeed);
	}
	PrevVelocity = Velocity;
}

void UHuntAnimInstance::UpdateFoldedDirections(float DeltaSeconds)
{
	// 블렌드스페이스에 넣는 방향(Direction)이 실제 이동 방향을 따라가는 속도(ALS VelocityBlendInterpSpeed = 12)
	// 높이면 반응이 빨라지고, 낮추면 방향을 바꿀 때 다리가 부드럽지만 바꾼 직후 발이 잠깐 미끄러진다
	constexpr float DirectionInterpSpeed = 12.f;

	// 반대 반구의 방향은 앞뒤로 뒤집어 접는다(예: -120 → 앞쪽 -60). 두 값 모두 끊김 없이 이어진다
	const float AbsDirection = FMath::Abs(Direction);
	const float MirroredDirection = (Direction < 0.f ? -1.f : 1.f) * (180.f - AbsDirection);
	const float TargetForward = AbsDirection <= 90.f ? Direction : MirroredDirection;
	// 뒤 블렌드스페이스 방향은 정뒤(180)를 0으로 둔 값(-90~90)으로 바꿔 보간한다
	const float Backward = AbsDirection >= 90.f ? Direction : MirroredDirection;
	const float TargetBackwardOffset = (Backward < 0.f ? -1.f : 1.f) * (180.f - FMath::Abs(Backward));

	// ALS InterpVelocityBlend처럼 블렌드스페이스 방향은 바로 넣지 않고 DirectionInterpSpeed로 따라가게 한다
	// 각도가 아니라 반구마다 접은 값(-90~90)을 선형으로 보간한다: 좌우를 뒤집으면(180° 차이) 앞 블렌드스페이스는 정면(LF→F→RF),
	// 뒤 블렌드스페이스는 정뒤(LB→B→RB)를 지나 이어진다. 각도로 보간하면 앞/뒤 어느 쪽으로 돌지 매번 달라져 골반 상태와 어긋났다
	// 서 있다가 출발할 때는 바로 맞춘다(지난번 멈춘 방향에서 보간하지 않게)
	ForwardDirection = bWasMovingForDirection ? FMath::FInterpTo(ForwardDirection, TargetForward, DeltaSeconds, DirectionInterpSpeed) : TargetForward;
	BackwardDirectionOffset = bWasMovingForDirection ? FMath::FInterpTo(BackwardDirectionOffset, TargetBackwardOffset, DeltaSeconds, DirectionInterpSpeed) : TargetBackwardOffset;
	bWasMovingForDirection = bShouldMove;
	BackwardDirection = (BackwardDirectionOffset < 0.f ? -1.f : 1.f) * (180.f - FMath::Abs(BackwardDirectionOffset));
}

float UHuntAnimInstance::GetRunAnimSpeed() const
{
	// 아래 값들은 에셋·ABP 설정과 맞물려 있어 따로 조절할 값이 아니다. 그쪽을 바꾸면 여기도 맞춘다
	// 가장 빠른 이동 애니메이션 자체의 속도 = BS_Hunt_Loco_Fwd/Bwd의 최고 Speed 샘플 값 (정면 ALS 질주 / 옆·뒤 ALS 달리기)
	constexpr float ForwardRunAnimSpeed = 600.f;

	// 블렌드스페이스의 최고 속도 샘플이 정면·옆·뒤(0/90/180도)에만 있어서 그 사이는 선형으로 섞는다
	return FMath::Lerp(ForwardRunAnimSpeed, JogAnimSpeed, FMath::Min(FMath::Abs(Direction) / 90.f, 1.f));
}

void UHuntAnimInstance::UpdateGaitBlend()
{
	// 걷기·조깅 재생 속도 하한. 너무 느리게 재생하면 슬로모션처럼 보인다
	constexpr float MinPlayRate = 0.85f;
	// 뒤로 갈 때는 이 속도(cm/s)보다 빨라야 조깅 걸음을 쓴다. 뒤 조깅(210)은 조깅 샘플(350)을 하한까지 늦춰도 다리가 더 빨라 발이 미끄러지므로
	// 걷기 걸음을 빨리 재생한다. 뒤 대각선(약 236)도 같은 걸음이라 뒤 조깅 멈춤을 쓴다. 더 옆쪽은 조깅 그대로
	constexpr float MinBackwardRunSpeed = 245.f;

	// 조깅 중이어도 걷기 샘플보다 느리면(벽에 막혀 미끄러질 때, 멈추는 중) 걷기로 바꾼다
	// 조깅 블렌드스페이스는 조깅 샘플 속도로 고정되어 느리면 큰 보폭을 슬로모션으로 밟는다
	bRunGait = Character->IsRunGait() && GroundSpeed > (bMovingBackward ? MinBackwardRunSpeed : WalkAnimSpeed);
	// 느릴 때는 재생 속도를 MinPlayRate까지만 내리고, 나머지는 Idle과 섞어(블렌드 속도) 보폭을 줄여 맞춘다
	WalkPlayRate = FMath::Max(GroundSpeed / WalkAnimSpeed, MinPlayRate);
	WalkBlendSpeed = FMath::Min(GroundSpeed / WalkPlayRate, WalkAnimSpeed);
	RunBlendSpeed = FMath::Max(GroundSpeed, JogAnimSpeed);
	LocomotionPlayRate = FMath::Max(GroundSpeed / FMath::Clamp(GroundSpeed, JogAnimSpeed, FMath::Max(JogAnimSpeed, GetRunAnimSpeed())), MinPlayRate);
}

void UHuntAnimInstance::UpdateMovingBackward(float DeltaSeconds)
{
	// 골반 방향은 다리가 교차하지 않은 순간(이동 애니메이션의 Feet_Crossing 커브 = 0)에 바꾼다. 그 순간을 기다리는 최대 시간(초)
	// 걷기 한 주기(약 1.1초) 안에는 보통 그런 순간이 온다
	constexpr float MaxHipsSwitchDelay = 1.f;

	if (!bShouldMove)
	{
		HipsSwitchWaitTime = 0.f;
		return;
	}

	TimeSinceHipsSwitch += DeltaSeconds;
	const float AbsDirection = FMath::Abs(VelocityDirection);
	UpdateHipsBackwardTarget(AbsDirection);

	// 골반 방향은 다리가 교차하지 않을 때만 바꾼다(ALS와 같은 조건: 옆걸음 애니메이션의 Feet_Crossing 커브 = 0, 지난 프레임 최종 포즈 커브)
	// 앞뒤 달리기와 Jog 앞쪽 옆걸음에는 이 커브가 없어(0) 바로 바뀐다
	if (bHipsBackwardTarget == bMovingBackward)
	{
		HipsSwitchWaitTime = 0.f;
		return;
	}
	HipsSwitchWaitTime += DeltaSeconds;
	// 이동 방향이 반대 반구 깊숙이(정면·정뒤 ±45도 안) 들어갔으면 기다리지 않는다: 블렌드스페이스가 방향을 접어 읽어서,
	// 기다리는 동안 반대 방향 걸음(문워크)이 나온다(11-10 로그: 뒤로 가는데 앞걸음 0.75초). 걷기 옆걸음에서 넘어올 때 커브가 아직 남아 있을 수 있다
	const bool bDeepInTargetHemisphere = bHipsBackwardTarget ? AbsDirection > 135.f : AbsDirection < 45.f;
	if (bDeepInTargetHemisphere || GetCurveValue(TEXT("Feet_Crossing")) < 0.01f || HipsSwitchWaitTime >= MaxHipsSwitchDelay)
	{
		bMovingBackward = bHipsBackwardTarget;
		HipsSwitchWaitTime = 0.f;
		TimeSinceHipsSwitch = 0.f;
	}
}

void UHuntAnimInstance::UpdateHipsBackwardTarget(float AbsDirection)
{
	// 옆 구역의 반폭(도): 90±이 값 안에서는 골반 방향(앞/뒤 블렌드스페이스)을 바꾸지 않는다(ALS 방식)
	// 넓히면 방향을 자주 바꿔도 골반이 덜 돌지만, 블렌드스페이스가 반대 반구를 접어 읽는 만큼(최대 2배) 발이 앞뒤로 미끄러진다
	constexpr float SideQuadrantHalfWidth = 10.f;

	// ALS 방식(Directional States): 캐릭터 정면 기준 이동 방향을 앞·옆·뒤 구역으로 나눈다
	// 앞 구역이면 앞걸음, 뒤 구역이면 뒷걸음. 옆 구역에 들어오면 일단 지금 골반 방향을 유지하고(뒤에서 왔으면 LB/RB),
	// 좌우를 바로 뒤집을 때는 골반 상태를 그대로 두고 블렌드스페이스 방향 보간(UpdateFoldedDirections)이 정면/정뒤를 지나 이어지게 한다
	// 뒷걸음 골반으로 옆걸음하는 건 잠깐뿐: 전환 블렌드가 끝나면(HipsBlendTime) 앞을 보는 옆걸음(LF/RF)으로 돌아간다(ALS LB→LF, RB→RF)
	if (AbsDirection < 90.f - SideQuadrantHalfWidth)
	{
		bHipsBackwardTarget = false;
	}
	else if (AbsDirection > 90.f + SideQuadrantHalfWidth)
	{
		bHipsBackwardTarget = true;
	}
	else if (bMovingBackward && bHipsBackwardTarget && TimeSinceHipsSwitch >= HipsBlendTime)
	{
		bHipsBackwardTarget = false;
	}
}

void UHuntAnimInstance::UpdateSprintBlend(float DeltaSeconds)
{
	// 질주 상체 블렌드: 속도가 이 구간의 중간을 넘으면 SprintBlendTime 동안 질주 상체로 바뀐다
	const FVector2D SprintBlendSpeed = FVector2D(400.f, 550.f);
	constexpr float SprintBlendTime = 0.4f;
	// 조준을 누르면 속도와 상관없이 질주 상체를 이 시간에 뺀다. 총 조준 시간(기본 0.25초)보다 짧아야 조준 자세가 질주 팔(총이 가슴을 가로지름) 위에 섞이지 않는다
	constexpr float SprintToAimBlendTime = 0.15f;

	// 조준 중에는 속도가 아직 질주 속도에서 줄어드는 중이어도 질주 상체를 쓰지 않는다
	const bool bAiming = Character->GetAimBlend() > 0.f;
	const bool bSprinting = !bAiming && GroundSpeed > (SprintBlendSpeed.X + SprintBlendSpeed.Y) * 0.5f;
	SprintBlend = FMath::FInterpConstantTo(SprintBlend, bSprinting ? 1.f : 0.f, DeltaSeconds, 1.f / (bAiming ? SprintToAimBlendTime : SprintBlendTime));
	SprintAlpha = FMath::SmoothStep(0.f, 1.f, SprintBlend);
}

void UHuntAnimInstance::UpdateStanceAlphas()
{
	bWeaponHolstered = Character->IsWeaponHolstered();
	AimAlpha = Character->GetAimBlend();
	// 내린 자세 애디티브는 지향사격 상체 기준이라 질주 상체 자세 위에서는 뺀다
	WallBlockAlpha = Character->GetWallBlockAlpha() * (1.f - SprintAlpha);
	RelaxedAlpha = Character->GetRelaxedBlend() * (1.f - SprintAlpha);
	if (Character->IsLocallyControlled() && GetSkelMeshComponent()->FirstPersonPrimitiveType == EFirstPersonPrimitiveType::WorldSpaceRepresentation)
	{
		// 배율은 총 계열 레이어가 정한다(레이어가 없으면 레이어 부모 기본값)
		const TSubclassOf<UAnimInstance> LayersClass = Character->GetWeaponEquip()->GetThirdPersonAnimLayers();
		const UHuntWeaponLayersAnimInstance* Layers = LayersClass ? Cast<UHuntWeaponLayersAnimInstance>(LayersClass->GetDefaultObject()) : nullptr;
		RelaxedAlpha *= (Layers ? Layers : GetDefault<UHuntWeaponLayersAnimInstance>())->GetLocalShadowRelaxedScale();
	}
	RelaxedArmsAlpha = FMath::Lerp(RelaxedAlpha, 1.f, SprintAlpha);
	// 벽에 막혀 총을 내리면 대기 자세처럼 AO를 끄고 머리만 시선 애디티브로 위아래를 본다(ABP 시선 Alpha = 1 - AimOffsetAlpha)
	// 질주도 대기 팔 경로를 쓰므로 AO를 끈다. 켜 두면 아래를 볼 때 상체만 숙여져 질주 팔에 몸이 박힌다(11-24 PIE)
	// 맨손은 겨눌 총이 없으므로 머리만 본다
	AimOffsetAlpha = bWeaponHolstered ? 0.f : 1.f - FMath::Max(RelaxedArmsAlpha, WallBlockAlpha);
}

void UHuntAnimInstance::UpdateAimTransition()
{
	// 차이는 총을 다 내렸거나 다 들었을 때 0이다. 그때만 클립을 고르고, 도중에 되돌리면 같은 클립을 거꾸로 지난다
	const float Progress = Character->GetRelaxedProgress();
	if (LastRelaxedProgress >= 1.f)
	{
		// 들기 클립은 조준하며 들 때의 차이다. 대기에서 바로 쏘거나 웅크려 0.2초에 준비 자세로 갈 때는 쓰지 않는다
		AimTransitionAnim = Character->GetAimBlend() > 0.f ? AimRaiseAnim : nullptr;
	}
	else if (LastRelaxedProgress <= 0.f)
	{
		AimTransitionAnim = AimLowerAnim;
	}
	LastRelaxedProgress = Progress;

	// 맨손은 총 자세를 쓰지 않으므로 뺀다
	if (!AimTransitionAnim || bWeaponHolstered)
	{
		AimTransitionAlpha = 0.f;
		return;
	}
	AimTransitionTime = (AimTransitionAnim == AimRaiseAnim ? 1.f - Progress : Progress) * AimTransitionAnim->GetPlayLength();
	// 대기 자세가 덜 섞이는 만큼(질주, 내 그림자 배율) 차이도 줄인다
	const float RelaxedBlend = Character->GetRelaxedBlend();
	AimTransitionAlpha = RelaxedBlend > 0.f ? RelaxedAlpha / RelaxedBlend : 0.f;
}

const AHuntWeapon* UHuntAnimInstance::GetWeaponInHand() const
{
	const AHuntWeapon* Weapon = Character->GetWeaponEquip()->GetBodyWeapon();
	// 넣은 총은 전신 메시의 등 소켓에 붙어 있으므로 손이 잡으러 가지 않게 뺀다
	const bool bInHand = Weapon && !Character->IsWeaponHolstered() && Weapon->GetRootComponent()->GetAttachParent() == GetSkelMeshComponent();
	return bInHand ? Weapon : nullptr;
}

void UHuntAnimInstance::UpdateLeftHandIK()
{
	const AHuntWeapon* Weapon = GetWeaponInHand();
	// 총 동작 슬롯(재장전 등)이 섞인 만큼 손 IK를 꺼서 손이 애니메이션대로 움직이게 한다
	const float GripAlpha = 1.f - ActionMontageWeight;
	LeftHandIKAlpha = Weapon ? GripAlpha : 0.f;
	if (Weapon)
	{
		LeftHandIKLocation = GetSkelMeshComponent()->GetSocketTransform(UHuntWeaponEquipComponent::WeaponBoneName).InverseTransformPosition(Weapon->GetLeftHandGripLocation(AimAlpha, RelaxedArmsAlpha));
	}

	const UGripAttachmentDefinition* Grip = Weapon ? Weapon->GetGrip() : nullptr;
	LeftHandGripPose = Grip ? Grip->HandPose : nullptr;
	FQuat GripRotation;
	const bool bGripHand = LeftHandGripPose && Weapon->GetLeftHandGripRotation(AimAlpha, RelaxedArmsAlpha, GripRotation);
	LeftHandGripAlpha = bGripHand ? GripAlpha : 0.f;
	if (bGripHand)
	{
		LeftHandIKRotation = GetSkelMeshComponent()->GetComponentTransform().InverseTransformRotation(GripRotation).Rotator();
	}
}

void UHuntAnimInstance::UpdateRightHandIK()
{
	const AHuntWeapon* Weapon = GetWeaponInHand();
	FTransform GripTransform;
	const bool bRightHand = Weapon && Weapon->GetRightHandGripTransform(GripTransform);
	// 총 동작 클립은 정해진 grip으로 weapon_r을 구웠으므로 몽타주가 섞인 만큼 그 grip으로 바꾼다: 재장전·볼트 조작 = 준비 자세, 넣기·꺼내기 = 대기 자세(대기에서 시작하고 끝난다)
	RightHandRelaxedAlpha = 0.f;
	FTransform RelaxedHand;
	if (bRightHand && Weapon->GetRightHandRelaxedTransform(RelaxedHand))
	{
		RightHandRelaxedAlpha = FMath::Lerp(RelaxedArmsAlpha, Character->GetWeaponAction()->IsHolsterActionPlaying() ? 1.f : 0.f, ActionMontageWeight);
		Character->GetWeaponEquip()->SetBodyWeaponRelaxedGrip(RightHandRelaxedAlpha);
	}
	RightHandIKAlpha = bRightHand ? (1.f - RightHandRelaxedAlpha) * (1.f - ActionMontageWeight) : 0.f;
	if (bRightHand)
	{
		RightHandIKLocation = GetSkelMeshComponent()->GetSocketTransform(UHuntWeaponEquipComponent::WeaponBoneName).InverseTransformPosition(GripTransform.GetLocation());
		RightHandIKRotation = GetSkelMeshComponent()->GetComponentTransform().InverseTransformRotation(GripTransform.GetRotation()).Rotator();
	}
}

void UHuntAnimInstance::UpdateAimPitch()
{
	// 컨트롤러가 있으면 컨트롤 회전(GetBaseAimRotation은 플레이어면 카메라 회전이라 고정 카메라에서 안 변함), 다른 플레이어 캐릭터는 복제된 피치
	const FRotator AimRotation = Character->GetController() ? Character->GetControlRotation() : Character->GetBaseAimRotation();
	// 벽 앞·대기 자세에서는 AO가 꺼지고(AimOffsetAlpha) 이 피치는 시선 애디티브가 쓴다
	AimPitch = FRotator::NormalizeAxis(AimRotation.Pitch);
	ActionAimPitch = Character->GetWeaponAction()->IsHolsterActionPlaying() ? 0.f : AimPitch;
}

void UHuntAnimInstance::UpdateTurnInPlace(float DeltaSeconds)
{
	// ALS 회전은 다 도는 데 1.17초로 Lyra(0.63초)보다 느려, 계속 돌아볼 때 회전이 끝나기 전에 몸이 시선에 끌려간다. 이 배율로 빨리 재생한다
	constexpr float RelaxedTurnPlayRate = 1.6f;

	const bool bCanTurn = !bShouldMove && !bIsFalling;
	// 앞·뒤·옆 멈춤 클립 중에도 서 있을 때처럼 몸을 월드에 고정한다. 시선을 따라 돌면 디딘 발이 끌린다
	UpdateRootYawOffset(DeltaSeconds, bCanTurn || bGaitStopActive);
	AdvanceTurnTimers(DeltaSeconds);
	RelaxedTurnTime = TurnTime * RelaxedTurnPlayRate;
	ApplyTurnYawCurve();
	UpdateTurnRecovery(DeltaSeconds);

	RootYawOffset = FMath::Clamp(RootYawOffset, -MaxRootYawOffset, MaxRootYawOffset);

	TryStartTurn(bCanTurn);
	AimYaw = -RootYawOffset;
	LookYawTime = FMath::GetMappedRangeValueClamped(FVector2D(-180.f, 180.f), FVector2D(0.f, 1.f), AimYaw);
}

void UHuntAnimInstance::UpdateRootYawOffset(float DeltaSeconds, bool bCanTurn)
{
	// 움직이는 동안 몸이 목표 방향(시선 또는 아래 이동 방향 쪽)으로 돌아가는 속도
	constexpr float RootYawBlendOutSpeed = 5.f;
	// 움직이는 동안 몸이 도는 속도 제한(도/초, ALS SmoothCharacterRotation 방식). 구역 경계에서 목표가 수십 도 뛰어도 몸이 휙 돌지 않게
	constexpr float MaxMoveYawRate = 500.f;

	const float ActorYaw = Character->GetActorRotation().Yaw;
	const float YawDelta = FRotator::NormalizeAxis(ActorYaw - PrevActorYaw);
	PrevActorYaw = ActorYaw;

	if (bCanTurn)
	{
		// 액터가 시선을 따라 돈 만큼 반대로 돌려 몸을 월드에 고정. NormalizeAxis를 쓰면 빠르게 돌 때 180을 넘어 부호가 뒤집힌다
		RootYawOffset = FMath::Clamp(RootYawOffset - YawDelta, -MaxRootYawOffset, MaxRootYawOffset);
	}
	else
	{
		// 이동 중: 몸을 시선 방향으로 되돌린다. 대기 자세면 ALS처럼 이동 방향 쪽으로 YawOffset만큼 돌린 곳으로
		const float Desired = FMath::FInterpTo(RootYawOffset, GetMoveYawOffset(), DeltaSeconds, RootYawBlendOutSpeed);
		RootYawOffset = FMath::FInterpConstantTo(RootYawOffset, Desired, DeltaSeconds, MaxMoveYawRate);
		TurnDirection = 0;
		bTurnRecovering = false;
	}
}

float UHuntAnimInstance::GetMoveYawOffset() const
{
	if (!MoveYawOffsetFB || !MoveYawOffsetLR || !bShouldMove)
	{
		return 0.f;
	}

	// ALS UpdateRotationValues: FYaw/BYaw = FB.X/Y, LYaw/RYaw = LR.X/Y. 이동 방향 구역 상태가 그 값을 YawOffset 커브로 내고 캐릭터가 시선 + YawOffset으로 돈다
	// 구역은 ALS CalculateQuadrant(경계 70/110 + 버퍼 5). ALS는 버퍼 조건이 항상 참이라 실제로는 앞 ±75, 옆 75~115로 고정이다
	// 구역이 바뀔 때 값이 튀는 것(예: 앞 75도 = 30 → 오른쪽 = 0)은 ALS도 같고, 위 FInterpTo가 부드럽게 한다(ALS는 상태 블렌드 + 회전 보간)
	const float Angle = VelocityDirection;
	const FVector FB = MoveYawOffsetFB->GetVectorValue(Angle);
	const FVector LR = MoveYawOffsetLR->GetVectorValue(Angle);
	const float AbsAngle = FMath::Abs(Angle);
	const float Offset = AbsAngle <= 75.f ? FB.X : AbsAngle > 115.f ? FB.Y : Angle > 0.f ? LR.Y : LR.X;
	// 방향을 빠르게 뒤집으면 속도가 0 근처를 지나며 속도 방향이 아무 값으로 튄다(입력이 있어 bShouldMove는 계속 true)
	// 느릴 때는 오프셋을 줄여 그 방향을 따라 몸이 이리저리 돌지 않게 한다(50 → 걷기 속도에서 0 → 1)
	const float SpeedWeight = FMath::GetMappedRangeValueClamped(FVector2D(50.f, WalkAnimSpeed), FVector2D(0.f, 1.f), GroundSpeed);
	// RelaxedAlpha는 그림자용으로 줄었을 수 있어(LocalShadowRelaxedScale) 원래 값을 쓴다. 몸 방향은 1인칭 하체에 보인다
	return Offset * Character->GetRelaxedBlend() * (1.f - SprintAlpha) * SpeedWeight;
}

void UHuntAnimInstance::AdvanceTurnTimers(float DeltaSeconds)
{
	// 몸과 시선 차이가 MaxRootYawOffset에 가까울수록 회전 애니메이션을 이 배율까지 빨리 재생한다 (빠르게 돌 때 몸이 끌려가지 않게)
	constexpr float MaxTurnPlayRate = 1.75f;

	// 회전이 끝난 뒤(TurnDirection = 0)에도 시간을 흘려, Idle로 블렌드되는 동안 나가는 회전 포즈가 발을 든 채 멈추지 않게 한다. 0으로 되돌리는 건 TryStartTurn
	const float Lag = TurnDirection != 0 ? FMath::Clamp(FMath::GetRangePct(TurnStartAngle, MaxRootYawOffset, FMath::Abs(RootYawOffset)), 0.f, 1.f) : 0.f;
	TurnTime += DeltaSeconds * FMath::Lerp(1.f, MaxTurnPlayRate, Lag);
	TurnCooldown = FMath::Max(0.f, TurnCooldown - DeltaSeconds);
}

void UHuntAnimInstance::ApplyTurnYawCurve()
{
	// 회전량 커브가 끝난 뒤(TurnYawWeight = 0) 회전 애니메이션을 이만큼(초) 더 재생해 발을 내려놓는 마무리까지 보여 준다(Lyra Turn Recovery)
	// 그사이 몸과 시선이 다시 TurnStartAngle 이상 벌어지면 바로 끝내고 새로 돈다
	constexpr float TurnRecoveryTime = 0.5f;

	static const FName TurnYawWeightCurve(TEXT("TurnYawWeight"));
	static const FName RemainingTurnYawCurve(TEXT("RemainingTurnYaw"));

	// 회전 애니메이션이 돈 만큼 오프셋을 줄인다 (Lyra ProcessTurnYawCurve). 블렌드 중엔 커브에 가중치가 곱해져 있어 나눠서 복원
	const float TurnWeight = GetCurveValue(TurnYawWeightCurve);
	if (TurnWeight > KINDA_SMALL_NUMBER)
	{
		const float TurnYaw = GetCurveValue(RemainingTurnYawCurve) / TurnWeight;
		if (bTurnCurveActive)
		{
			RootYawOffset -= TurnYaw - PrevTurnYawCurve;
		}
		PrevTurnYawCurve = TurnYaw;
		bTurnCurveActive = true;
	}
	else if (bTurnCurveActive)
	{
		// 회전 구간이 끝났다 (TurnYawWeight가 0으로 떨어짐). 바로 Idle로 돌아가지 않고 TurnRecoveryTime 동안
		// 회전 애니메이션의 마무리(발 내려놓기)를 더 재생한다 (Lyra Turn Recovery)
		bTurnCurveActive = false;
		bTurnRecovering = true;
		TurnRecoveryLeft = TurnRecoveryTime;
	}
}

void UHuntAnimInstance::UpdateTurnRecovery(float DeltaSeconds)
{
	// shortcut: 커브가 끝내 안 들어오는 등 회전이 끝나지 않는 경우를 대비해 이 시간(초)이 지나면 강제로 끝낸다, 원인을 찾으면 지운다
	constexpr float MaxTurnDuration = 3.f;

	// 회전 마무리: 끝나거나, 그사이 몸과 시선이 다시 벌어지면(새 회전 필요) Idle로 돌아간다
	if (bTurnRecovering)
	{
		TurnRecoveryLeft -= DeltaSeconds;
		if (TurnRecoveryLeft <= 0.f || FMath::Abs(RootYawOffset) > TurnStartAngle)
		{
			EndTurn();
		}
	}
	else if (TurnDirection != 0 && TurnTime > MaxTurnDuration)
	{
		EndTurn();
	}
}

void UHuntAnimInstance::EndTurn()
{
	// 회전이 끝난 뒤 다음 회전까지 쉬는 시간. ABP 회전 블렌드 시간(0.2초) 이상이어야 이전 회전이 다 빠진 뒤 새로 시작해 튀지 않는다
	constexpr float TurnRetriggerDelay = 0.2f;

	TurnDirection = 0;
	bTurnRecovering = false;
	TurnCooldown = TurnRetriggerDelay;
}

void UHuntAnimInstance::TryStartTurn(bool bCanTurn)
{
	if (bCanTurn && TurnDirection == 0 && TurnCooldown <= 0.f && FMath::Abs(RootYawOffset) > TurnStartAngle)
	{
		// TurnLeft의 RemainingTurnYaw는 -90 -> 0이라 위 식에서 +오프셋을 줄인다
		TurnDirection = RootYawOffset > 0.f ? 1 : 2;
		TurnTime = 0.f;
	}
}
