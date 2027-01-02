// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/HuntCharacter.h"
#include "Character/Component/HuntScopeViewComponent.h"
#include "Character/Component/HuntWeaponActionComponent.h"
#include "Character/Component/HuntWeaponEquipComponent.h"
#include "Character/Component/HuntWeaponMotionComponent.h"
#include "Hunt/Hunt.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Weapon/HuntWeapon.h"
#include "Weapon/Attachment/WeaponAttachmentComponent.h"
#include "Weapon/Data/WeaponDefinition.h"
#include "Engine/Engine.h"

AHuntCharacter::AHuntCharacter()
{
	// 카메라가 머리를 따라가도록 매 프레임 갱신. 애니 포즈가 끝난 뒤의 머리 위치를 쓰기 위해 PostPhysics
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	SetupBodyMesh();
	CreateFirstPersonCamera();
	CreateFirstPersonArms();
	CreateFirstPersonLegs();
	SetupMovement();
	WeaponMotion = CreateDefaultSubobject<UHuntWeaponMotionComponent>(TEXT("WeaponMotion"));
	WeaponEquip = CreateDefaultSubobject<UHuntWeaponEquipComponent>(TEXT("WeaponEquip"));
	WeaponAction = CreateDefaultSubobject<UHuntWeaponActionComponent>(TEXT("WeaponAction"));
	ScopeView = CreateDefaultSubobject<UHuntScopeViewComponent>(TEXT("ScopeView"));
}

void AHuntCharacter::SetupBodyMesh()
{
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));

	// 전신은 다른 사람만 본다. WorldSpaceRepresentation이 내 화면에서 숨기고 그림자만 남긴다(VSM에서도 동작, 5.8 1인칭 템플릿 방식)
	// 안 보여도 머리 뼈(카메라)와 하체가 쓰므로 포즈는 계속 갱신
	GetMesh()->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}

void AHuntCharacter::CreateFirstPersonCamera()
{
	// 카메라는 캡슐에 붙이고 위치만 Tick에서 머리를 부드럽게 따라가게 한다 (배그식 트루 1인칭)
	// 회전은 컨트롤 회전을 그대로 써서 머리 뼈 회전 흔들림은 화면에 실리지 않는다
	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, BaseEyeHeight));
	FirstPersonCamera->bUsePawnControlRotation = true;
	// 총(1인칭 프리미티브)을 세상과 다른 FOV로 그린다: 조준경 배율로 세상만 좁히고 총은 확대하지 않는다
	FirstPersonCamera->bEnableFirstPersonFieldOfView = true;
}

void AHuntCharacter::CreateFirstPersonArms()
{
	// 1인칭 팔: 카메라에 붙어 시선과 함께 움직인다. 애니메이션의 메시 공간 = 카메라 공간이고 +Y가 정면이라 Yaw -90만 준다
	FirstPersonArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonArms"));
	FirstPersonArms->SetupAttachment(FirstPersonCamera);
	FirstPersonArms->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	FirstPersonArms->SetOnlyOwnerSee(true);
	FirstPersonArms->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	FirstPersonArms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AHuntCharacter::CreateFirstPersonLegs()
{
	// 하체: 전신과 같은 자리에서 전신 포즈를 그대로 쓴다
	FirstPersonLegs = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonLegs"));
	FirstPersonLegs->SetupAttachment(GetMesh());
	FirstPersonLegs->SetOnlyOwnerSee(true);
	FirstPersonLegs->SetCastShadow(false);
	FirstPersonLegs->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AHuntCharacter::SetupMovement()
{
	// 가감속을 완만하게(엔진 기본 2048/2048/8): 방향을 뒤집을 때 속도·방향이 한순간에 바뀌지 않아 이동 애니메이션 전환이 부드럽다
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxAcceleration = 1200.f;
	Movement->BrakingDecelerationWalking = 500.f;
	Movement->GroundFriction = 4.f;
	// 키를 뗐을 때의 제동(엔진 기본 마찰 ×2)을 줄여 한 번에 서지 않고 조깅 약 0.4초, 걷기 약 0.25초에 걸쳐 멈춘다
	Movement->BrakingFrictionFactor = 0.5f;
	Movement->NavAgentProps.bCanCrouch = true;
	// ALS 캐릭터의 웅크린 캡슐 높이
	Movement->SetCrouchedHalfHeight(60.f);
}

void AHuntCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	// 조깅·질주 중이어도 바로 웅크린 속도로(평소처럼 천천히 줄이면 그동안 서서 뛰는 걸음이 나온다)
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = FMath::Min(Movement->MaxWalkSpeed, CrouchSpeed);
	Movement->MaxWalkSpeedCrouched = Movement->MaxWalkSpeed;
	// 캡슐 중심이 내려간 만큼 캡슐 기준 카메라를 올려 세상 위치를 그대로 둔다. 이후 머리 뼈를 따라 보간으로 내려간다
	HeadCameraLocation.Z += ScaledHalfHeightAdjust;
}

void AHuntCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	HeadCameraLocation.Z -= ScaledHalfHeightAdjust;
}

void AHuntCharacter::BeginPlay()
{
	Super::BeginPlay();

	// 기본 상태는 걷기
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	// 메시 애님(병렬 평가)은 TG_PostPhysics까지 늦게 끝날 수 있어, 같은 그룹인 Tick이 이전 프레임 포즈의 머리·가늠자를 읽으면 화면이 튄다
	AddTickPrerequisiteComponent(GetMesh());

	// 하체 메시는 뼈가 전신보다 적어도(보정 뼈 없음) 이름으로 매칭된다
	FirstPersonLegs->SetLeaderPoseComponent(GetMesh());

	HeadCameraLocation = FirstPersonCamera->GetRelativeLocation();

	ArmsBaseTransform = FirstPersonArms->GetRelativeTransform();
	// 조준 정렬에서 팔 포즈(가늠자 위치)를 이번 프레임 것으로 읽기 위해
	AddTickPrerequisiteComponent(FirstPersonArms);
	DefaultFOV = FirstPersonCamera->FieldOfView;
	DefaultFirstPersonScale = FirstPersonCamera->FirstPersonScale;

	if (DefaultWeapon)
	{
		WeaponEquip->ApplyLoadout(DefaultWeapon->MakeDefaultLoadout());
	}
}

void AHuntCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	// BeginPlay 뒤에 빙의되면 그때 내 캐릭터인지 알 수 있다
	WeaponEquip->UpdateWeaponVisibility();
}

void AHuntCharacter::SetAtWorkbench(bool bAtWorkbench)
{
	// 내린 채 눌러 둔 발사가 작업대에서 나가지 않게 한다
	WeaponAction->CancelFireAfterRaise();
	SetActorHiddenInGame(bAtWorkbench);
	WeaponEquip->UpdateWeaponVisibility();
}

AHuntWeapon* AHuntCharacter::GetEquippedWeapon() const
{
	return WeaponEquip->GetEquippedWeapon();
}

const UWeaponDefinition* AHuntCharacter::GetWeaponDefinition() const
{
	const AHuntWeapon* EquippedWeapon = GetEquippedWeapon();
	return EquippedWeapon ? EquippedWeapon->Definition.Get() : nullptr;
}

bool AHuntCharacter::CanSprint(float Angle) const
{
	// 입력 방향이 정면에서 이 각도(도) 안일 때만 질주한다. 벗어나면 조깅/걷기 속도로 돌아간다
	constexpr float SprintMaxAngle = 20.f;

	return Stance != EHuntWeaponStance::Aiming && WeaponAction->GetCurrentAction() != EHuntWeaponAction::Reloading && !WeaponAction->IsHolsterActionPlaying() && !bIsCrouched && bWantsToSprint && Angle <= SprintMaxAngle && !IsWallBlocked();
}

float AHuntCharacter::GetCurrentSpread() const
{
	const UWeaponDefinition* Definition = GetWeaponDefinition();
	if (!Definition)
	{
		return 0.f;
	}
	// 걸음 상태마다 MaxWalkSpeed가 바뀌므로 질주 속도를 최대 속도로 삼는다
	const float MoveAlpha = FMath::Clamp(GetVelocity().Size2D() / SprintSpeed, 0.f, 1.f);
	const float GroundSpread = FMath::Lerp(Definition->HipSpread, Definition->MovingSpread, MoveAlpha);
	const float SpreadScale = GetEquippedWeapon()->GetAttachments()->ComputeFinalStats().Spread;
	return FMath::Lerp(GroundSpread, Definition->AirSpread, AirSpreadAlpha) * SpreadScale * (1.f - GetAimBlend());
}

void AHuntCharacter::UpdateWallBlock(float DeltaSeconds)
{
	// 벽 감지 시작점: 카메라에서 총이 놓이는 쪽(시선 기준 X 앞, Y 오른쪽, Z 위)으로 옮긴 위치(cm)
	// 실제 총 위치를 쓰면 총을 내릴 때마다 벽에서 멀어져 다시 올라가며 떨리므로 카메라 기준 고정값을 쓴다
	const FVector WallBlockSweepOffset = FVector(0.f, 15.f, -10.f);
	// 벽 감지 구의 반경(cm). 시선이 벽과 나란해도 총열이 지나는 공간에 벽이 있으면 걸리도록
	constexpr float WallBlockSweepRadius = 10.f;

	float Target = 0.f;
	if (GetEquippedWeapon() && IsWeaponInHands())
	{
		const FRotator ViewRotation = GetControlRotation();
		const FVector Start = FirstPersonCamera->GetComponentLocation() + ViewRotation.RotateVector(WallBlockSweepOffset);
		const FVector End = Start + ViewRotation.Vector() * WallBlockStartDistance;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(HuntWallBlock), false, this);
		FHitResult Hit;
		// 시작부터 벽 안이면 Distance가 0이라 총을 다 내린다
		if (GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(WallBlockSweepRadius), Params))
		{
			Target = FMath::GetMappedRangeValueClamped(FVector2D(WallBlockFullDistance, WallBlockStartDistance), FVector2D(1.f, 0.f), Hit.Distance);
		}
	}
	WallBlockAlpha = FMath::FInterpTo(WallBlockAlpha, Target, DeltaSeconds, WallBlockInterpSpeed);
}

void AHuntCharacter::UpdateStance(float DeltaSeconds)
{
	// 내린 총을 준비 자세로 드는 시간(초). 내린 채 쏘면 이만큼 든 뒤 발사한다. 조준하며 들 때는 총의 조준 시간을 쓴다
	constexpr float ReadyRaiseTime = 0.2f;
	// 총을 대기 자세로 내리는 시간(초) = 내리기 차이 클립(A_Hunt_Aim_Lower_Add) 길이
	constexpr float LowerTime = 0.96f;

	// 준비 자세: 쏘는 동안은 유지, 손을 떼고 ReadyHoldTime이 지나면 총을 내린다
	if (Stance == EHuntWeaponStance::Ready)
	{
		ReadyTimeLeft = WeaponAction->IsFireHeld() || WeaponAction->IsWeaponActionPlaying() ? ReadyHoldTime : ReadyTimeLeft - DeltaSeconds;
		if (ReadyTimeLeft <= 0.f)
		{
			Stance = EHuntWeaponStance::Relaxed;
			WeaponAction->CancelFireAfterRaise();
		}
	}
	const bool bLowering = WantsRelaxedStance();
	// 들며 조준하면 조준과 함께 끝난다. 다 들고 쏘기로 했으면 조준 중이어도 빨리 든다
	const float RaiseTime = Stance == EHuntWeaponStance::Aiming && !WeaponAction->IsFireAfterRaisePending() ? GetAimDownSightsTime() : ReadyRaiseTime;
	RelaxedAlpha = FMath::FInterpConstantTo(RelaxedAlpha, bLowering ? 1.f : 0.f, DeltaSeconds, 1.f / (bLowering ? LowerTime : RaiseTime));
}

bool AHuntCharacter::WantsRelaxedStance() const
{
	// 웅크리면 대기 자세 대신 준비 자세: 총을 내린 대기 자세는 왼팔이 올라온 무릎을 뚫는다(모든 총 공통)
	// 넣은 동안에도 대기 자세 값으로 두어, 꺼내면 대기 자세에서 이어진다
	return (Stance == EHuntWeaponStance::Relaxed || IsWeaponHolstered()) && !bIsCrouched;
}

void AHuntCharacter::EnterReadyStance()
{
	Stance = EHuntWeaponStance::Ready;
	ReadyTimeLeft = ReadyHoldTime;
}

void AHuntCharacter::EnterRelaxedStance()
{
	Stance = EHuntWeaponStance::Relaxed;
	bAimHeld = false;
}

void AHuntCharacter::ResumeHeldAim()
{
	if (bAimHeld)
	{
		Stance = EHuntWeaponStance::Aiming;
	}
}

bool AHuntCharacter::IsWeaponInHands() const
{
	return !IsWeaponHolstered() && !WeaponAction->IsHolsterActionPlaying();
}

void AHuntCharacter::UpdateAirSpread(float DeltaSeconds)
{
	// 점프·착지 때 탄퍼짐이 공중 값으로(또는 땅 값으로) 바뀌는 속도. 크로스헤어가 튀지 않게 보간한다
	constexpr float AirSpreadInterpSpeed = 10.f;

	AirSpreadAlpha = FMath::FInterpTo(AirSpreadAlpha, GetCharacterMovement()->IsFalling() ? 1.f : 0.f, DeltaSeconds, AirSpreadInterpSpeed);
}

void AHuntCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateMovementSpeed(DeltaSeconds);

	// 다른 플레이어의 캐릭터는 내 화면 카메라가 아니므로 갱신하지 않는다
	if (!IsLocallyControlled())
	{
		return;
	}

	UpdateHeadCameraLocation(DeltaSeconds);
	UpdateCameraWall();
	UpdateAimAlpha(DeltaSeconds);
	UpdateAirSpread(DeltaSeconds);
	UpdateWallBlock(DeltaSeconds);
	UpdateStance(DeltaSeconds);
	WeaponAction->FireAfterRaise();
	WeaponMotion->Update(DeltaSeconds);

	const float AimBlend = GetAimBlend();
	ScopeView->UpdateViewMagnification(DeltaSeconds);
	UpdateCameraView(AimBlend);
	UpdateFirstPersonArms(AimBlend);
	ScopeView->UpdateLensView(DeltaSeconds, AimBlend);
	ShowAmmoDebugText();
}

void AHuntCharacter::ShowAmmoDebugText() const
{
	const AHuntWeapon* EquippedWeapon = GetEquippedWeapon();
	// 탄 수 화면 디버그 글자의 키(같은 키는 매 틱 덮어쓴다)
	constexpr int32 AmmoDebugMessageKey = 7101;

	// shortcut: 탄 수를 화면 디버그 글자로 보여 준다, 오버레이 위젯(HUD)에 탄약 표시를 만들면 지운다
	if (GEngine && EquippedWeapon && !IsWeaponHolstered() && !IsHidden())
	{
		GEngine->AddOnScreenDebugMessage(AmmoDebugMessageKey, 0.f, FColor::White,
			FString::Printf(TEXT("Ammo %d+%d / %d%s"), EquippedWeapon->GetAmmo(), EquippedWeapon->IsChambered() ? 1 : 0, EquippedWeapon->GetMagazineCapacity(), WeaponAction->GetCurrentAction() == EHuntWeaponAction::Reloading ? TEXT("  (Reloading)") : TEXT("")));
	}
}

void AHuntCharacter::UpdateMovementSpeed(float DeltaSeconds)
{
	// 최대 속도 = 걷기/달리기 속도 × 입력 방향 비율(정면 1 → 옆 StrafeSpeedScale → 뒤 BackwardSpeedScale)
	// 넘친 속도는 이동 컴포넌트가 감속으로 줄인다
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const FVector InputDirection = Movement->GetCurrentAcceleration().GetSafeNormal2D();
	if (InputDirection.IsNearlyZero())
	{
		// 멈추는 중: 실제 속도가 걷기와 조깅의 중간 아래로 내려가면 걷기 걸음으로 감속한다
		const float GroundSpeed = GetVelocity().Size2D();
		bRunGait = bRunGait && GroundSpeed > (WalkSpeed + RunSpeed) * 0.5f;
		// 최대 속도도 실제 속도를 따라 내린다. 질주 값이 남으면 멈춘 뒤 조준 걷기를 시작할 때 그 속도까지 튀어 나간다
		Movement->MaxWalkSpeed = FMath::Min(Movement->MaxWalkSpeed, FMath::Max(GroundSpeed, WalkSpeed));
		return;
	}

	const float Angle = GetInputAngle(InputDirection);
	const float DirectionScale = GetDirectionSpeedScale(Angle);
	ApproachMaxWalkSpeed(GetBaseSpeed(Angle) * DirectionScale, DeltaSeconds);
	// 웅크린 동안 이동 컴포넌트는 MaxWalkSpeedCrouched를 쓴다
	Movement->MaxWalkSpeedCrouched = Movement->MaxWalkSpeed;

	// 최대 속도가 걷기와 조깅의 중간을 넘으면 조깅 걸음. 감속 중에는 최대 속도가 천천히 내려오므로 중간쯤에서 걷기로 바뀐다
	bRunGait = Movement->MaxWalkSpeed > (WalkSpeed + RunSpeed) * 0.5f * DirectionScale;
}

float AHuntCharacter::GetInputAngle(const FVector& InputDirection) const
{
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), InputDirection), -1.f, 1.f)));
}

float AHuntCharacter::GetDirectionSpeedScale(float Angle) const
{
	// 옆·뒤로 갈 때 최대 속도 비율(정면 = 1). 이동 애니메이션 실제 속도(옆 약 0.75, 뒤 약 0.6배)에 맞춰 발 미끄러짐을 줄인다
	constexpr float StrafeSpeedScale = 0.9f;
	constexpr float BackwardSpeedScale = 0.6f;

	return Angle <= 90.f
		? FMath::Lerp(1.f, StrafeSpeedScale, Angle / 90.f)
		// 뒤 대각선은 몸을 돌려 뒷걸음으로 가므로 옆보다 정뒤 속도에 가깝게 줄인다
		: FMath::InterpEaseOut(StrafeSpeedScale, BackwardSpeedScale, (Angle - 90.f) / 90.f, 2.f);
}

float AHuntCharacter::GetBaseSpeed(float Angle) const
{
	// 조준 중 걷기 속도. 평소 걷기보다 느리다(12-20). 걷기 샘플(150)보다 느린 만큼은 전신 애님이 재생 속도·Idle 섞기로 보폭을 줄인다(UpdateGaitBlend)
	constexpr float AimWalkSpeed = 110.f;

	// 조준 중에는 웅크려도 이 속도, 질주는 정면 쪽으로 갈 때만
	// 벽에 막혀 총을 내리면 질주하지 않는다(질주 상체 자세 위에 내린 자세가 겹치면 팔이 꺾인다)
	if (Stance == EHuntWeaponStance::Aiming)
	{
		return AimWalkSpeed;
	}
	if (bIsCrouched)
	{
		return CrouchSpeed;
	}
	if (CanSprint(Angle))
	{
		return SprintSpeed;
	}
	return bRunning ? RunSpeed : WalkSpeed;
}

void AHuntCharacter::ApproachMaxWalkSpeed(float TargetSpeed, float DeltaSeconds)
{
	// 최대 속도를 낮출 때(질주 → 조깅/걷기) 초당 줄이는 양(cm/s). 한 번에 낮추면 몸이 0.2초 만에 멈춰 이동 애니메이션 블렌드가 따라오지 못한다
	constexpr float SpeedDownRate = 600.f;

	// 올릴 때는 가속(MaxAcceleration)이 이미 완만하게 하므로 바로, 내릴 때만 SpeedDownRate로 천천히
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = TargetSpeed >= Movement->MaxWalkSpeed
		? TargetSpeed
		: FMath::FInterpConstantTo(Movement->MaxWalkSpeed, TargetSpeed, DeltaSeconds, SpeedDownRate);
}

void AHuntCharacter::UpdateHeadCameraLocation(float DeltaSeconds)
{
	// 카메라가 따라갈 뼈
	static const FName CameraHeadBone(TEXT("head"));
	// 내려다볼 때 카메라를 앞에 둘 기준 뼈
	static const FName PelvisBone(TEXT("pelvis"));
	// 머리 뼈에서 시선 방향으로 얼마나 앞에 둘지(cm). 아래를 볼 때 하체 메시의 허리 잘린 면이 보이면 늘린다
	constexpr float CameraForwardOffset = 15.f;
	// 내려다볼수록 카메라를 골반보다 수평으로 최소 이만큼(cm, 똑바로 아래, 각도에 비례) 앞에 둔다. 상체가 덜 숙여지는 자세(대기 = ALS 시선 애디티브)에서도
	// 카메라가 하체 메시 바로 위에 와서 허벅지 잘린 면이 보이지 않게 (PIE에서 맞춘 값)
	constexpr float MinLeadOverPelvis = 40.f;
	// 머리 위치를 따라가는 속도. 낮을수록 흔들림이 줄고 반응이 느려진다
	constexpr float CameraFollowSpeed = 15.f;

	// 목표 = 머리 뼈 위치 + 시선 방향으로 얼굴 앞까지 (캡슐 기준 좌표로 변환)
	const FTransform& CapsuleTransform = GetCapsuleComponent()->GetComponentTransform();
	const FVector AimDirection = GetControlRotation().Vector();
	FVector HeadWorld = GetMesh()->GetSocketLocation(CameraHeadBone) + AimDirection * CameraForwardOffset;

	// 내려다볼수록 카메라를 골반보다 앞에 둔다(MinLeadOverPelvis)
	const FVector YawForward = FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector();
	const float DownAlpha = FMath::Clamp(-FRotator::NormalizeAxis(GetControlRotation().Pitch) / 90.f, 0.f, 1.f);
	const float Lead = FVector::DotProduct(HeadWorld - GetMesh()->GetSocketLocation(PelvisBone), YawForward);
	HeadWorld += YawForward * FMath::Max(0.f, MinLeadOverPelvis * DownAlpha - Lead);

	const FVector Target = CapsuleTransform.InverseTransformPosition(HeadWorld);

	// 보간으로 걷기·달리기의 머리 흔들림을 줄인다
	HeadCameraLocation = FMath::VInterpTo(HeadCameraLocation, Target, DeltaSeconds, CameraFollowSpeed);
}

void AHuntCharacter::UpdateCameraWall()
{
	// 카메라 벽 검사 구의 반경(cm). 근평면(2)보다 커야 벽이 화면에서 잘려 벽 너머가 보이지 않는다
	constexpr float CameraWallRadius = 8.f;
	// 카메라가 벽에서 이만큼(cm) 안쪽이면 벽 쪽 이동 입력을 막는다. 밀려난 뒤 바로 다시 들어가 앞뒤로 떨리지 않게
	constexpr float CameraWallMargin = 5.f;

	// 캡슐 중심(카메라 높이)에서 카메라까지 구 스윕. 내려다볼 때 캡슐 밖으로 나간 카메라가 벽에 들어가면
	// 이번 프레임은 카메라를 벽 앞에 세우고 캐릭터를 뒤로 걷게 해서(이동 애니메이션 재생) 몸째 벽에서 뗀다
	const FTransform& CapsuleTransform = GetCapsuleComponent()->GetComponentTransform();
	const FVector Camera = CapsuleTransform.TransformPosition(HeadCameraLocation);
	const FVector Start(CapsuleTransform.GetLocation().X, CapsuleTransform.GetLocation().Y, Camera.Z);
	const FVector Direction = (Camera - Start).GetSafeNormal();
	const float CameraDistance = FVector::Dist(Start, Camera);

	CameraWallNormal = FVector::ZeroVector;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HuntCameraWall), false, this);
	FHitResult Hit;
	// 시작점(캡슐 중심)부터 겹쳐 있으면 법선을 믿을 수 없다
	if (Direction.IsNearlyZero()
		|| !GetWorld()->SweepSingleByChannel(Hit, Start, Camera + Direction * CameraWallMargin, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(CameraWallRadius), Params)
		|| Hit.bStartPenetrating)
	{
		bCameraWallPush = false;
		return;
	}

	CameraWallNormal = Hit.ImpactNormal.GetSafeNormal2D();
	const bool bPenetrating = Hit.Distance < CameraDistance;
	if (bPenetrating)
	{
		HeadCameraLocation = CapsuleTransform.InverseTransformPosition(Start + Direction * Hit.Distance);
	}
	// 한 번 밀기 시작하면 벽에서 CameraWallMargin만큼 떨어질 때까지 계속 민다. 벽에서 나오자마자 멈추면 입력이 프레임마다 켜졌다 꺼져 다리가 떨린다
	bCameraWallPush = bPenetrating || bCameraWallPush;
	if (bCameraWallPush)
	{
		AddMovementInput(CameraWallNormal);
	}
}

void AHuntCharacter::UpdateAimAlpha(float DeltaSeconds)
{
	const UWeaponDefinition* Definition = GetWeaponDefinition();
	if (!Definition)
	{
		return;
	}
	// 조준 진행도: 총의 조준 시간 동안 일정하게 0↔1. 공중이거나 벽에 막혀 총을 내리면 조준이 풀리고, 버튼을 누르고 있으면 다시 조준한다
	const bool bAiming = Stance == EHuntWeaponStance::Aiming && !GetCharacterMovement()->IsFalling() && !IsWallBlocked();
	// 부착물 조준 시간 배율은 조준할 때만. 풀 때는 총 기본값이라 부착물과 상관없이 같다
	const float ReleaseTime = WeaponAction->GetCurrentAction() == EHuntWeaponAction::FireAction ? Definition->FireActionAimReleaseTime : Definition->AimDownSightsTime;
	AimAlpha = FMath::FInterpConstantTo(AimAlpha, bAiming ? 1.f : 0.f, DeltaSeconds, 1.f / (bAiming ? GetAimDownSightsTime() : ReleaseTime));
}

float AHuntCharacter::GetAimDownSightsTime() const
{
	return GetWeaponDefinition()->AimDownSightsTime * GetEquippedWeapon()->GetAttachments()->ComputeFinalStats().AimDownSightsTime;
}

void AHuntCharacter::UpdateCameraView(float AimBlend)
{
	FirstPersonCamera->SetRelativeLocation(HeadCameraLocation);
	FirstPersonCamera->SetFieldOfView(FMath::Lerp(DefaultFOV, ScopeView->GetAimFOV(), AimBlend));
	FirstPersonCamera->SetFirstPersonFieldOfView(FMath::Lerp(DefaultFOV, ScopeView->GetAimFirstPersonFOV(), AimBlend));
	// Scale은 카메라 중심으로 눌러 그려 화면 모양은 같고 깊이만 바뀐다. 0.4면 근평면(2)이 총 기준 5cm다.
	// 근평면 5일 때 조준 중 접안렌즈(눈 거리 9cm)가 잘려 조준 중에는 1로 둔다(벽 앞에서는 WallBlock이 조준을 막아 벽 뚫림이 없다)
	FirstPersonCamera->SetFirstPersonScale(FMath::Lerp(DefaultFirstPersonScale, 1.f, AimBlend));

	// 카메라 펀치는 그려지는 시점에만 더한다(카메라 컴포넌트·컨트롤 회전은 그대로): 총과 가늠자는 계속 실제 조준점을 가리킨다
	FirstPersonCamera->ClearAdditiveOffset();
	FirstPersonCamera->AddAdditiveOffset(FTransform(FRotator(WeaponMotion->GetPunchPitch() * GetZoomScale(), 0.f, 0.f)), 0.f);
}

float AHuntCharacter::GetZoomScale() const
{
	return FMath::Tan(FMath::DegreesToRadians(FirstPersonCamera->FieldOfView * 0.5f))
		/ FMath::Tan(FMath::DegreesToRadians(DefaultFOV * 0.5f));
}

float AHuntCharacter::GetTanHalfVerticalFOV(float FOV) const
{
	return FMath::Tan(FMath::DegreesToRadians(FOV * 0.5f)) / FirstPersonCamera->AspectRatio;
}

void AHuntCharacter::UpdateFirstPersonArms(float AimBlend)
{
	// 완전 조준 시 흔들림 비율 (가늠자가 화면 중앙에서 크게 벗어나지 않게)
	constexpr float AimSwayScale = 0.4f;
	// 조준경으로 조준할 때 뒤로 밀리는 킥의 한도(cm, AimKickScale을 곱하기 전). 접안렌즈가 눈에 너무 가까워져 화면을 넘칠 만큼 커지지 않게 한다
	constexpr float ScopeKickLimit = 4.2f;

	FTransform ArmsToCamera = GetSightAlignedArmsTransform(AimBlend);

	// 총(ik_hand_gun)을 중심으로 돌려 총이 화면을 가로지르지 않고 제자리에서 기울게 한다. 조준 정렬 뒤에 적용
	const FVector Pivot = ArmsWorldToCamera(ArmsToCamera, FirstPersonArms->GetSocketLocation(UHuntWeaponEquipComponent::WeaponBoneName));
	const FRotator Sway = WeaponMotion->GetSway() * FMath::Lerp(1.f, AimSwayScale, AimBlend);

	// 총 킥: 조준 정렬 뒤에 더해야 정렬이 킥을 지우지 않는다
	const UWeaponDefinition* Definition = GetWeaponDefinition();
	const float KickScale = Definition ? FMath::Lerp(1.f, Definition->AimKickScale, AimBlend) : 1.f;

	ArmsToCamera = ArmsToCamera * FTransform(-Pivot) * FTransform(Sway + WeaponMotion->GetKickRotation() * KickScale) * FTransform(Pivot);
	FVector Kick = WeaponMotion->GetKickLocation();
	if (ScopeView->GetEquippedOpticMesh())
	{
		// 한도에 가까울수록 덜 밀린다. 딱 자르면 연사 중 한도에 붙어 한 발 한 발의 킥이 사라진다
		const float LimitedBack = -ScopeKickLimit * (1.f - FMath::Exp(Kick.X / ScopeKickLimit));
		Kick.X = FMath::Lerp(Kick.X, LimitedBack, AimBlend);
	}
	ArmsToCamera.AddToTranslation(Kick * KickScale);
	FirstPersonArms->SetRelativeTransform(ArmsToCamera);
}

FTransform AHuntCharacter::GetSightAlignedArmsTransform(float AimBlend) const
{
	const AHuntWeapon* EquippedWeapon = GetEquippedWeapon();
	// 조준 정렬: 팔 자세는 애니메이션 그대로 두고 팔 전체를 옮겨 가늠자를 시선 축(카메라 X축) 위에 둔다
	// 가늠자의 팔 기준 위치는 팔 위치와 무관해서 옮겨도 되먹임이 없다
	FTransform ArmsToCamera = ArmsBaseTransform;
	const USkeletalMeshComponent* WeaponMesh = EquippedWeapon ? EquippedWeapon->GetMesh() : nullptr;
	// 조준경에 Socket_Sight(접안렌즈 광축)가 있으면 조준경, 없으면 총의 가늠자
	const UStaticMeshComponent* Optic = WeaponMesh ? EquippedWeapon->GetAttachments()->FindAttachmentSocketMesh(EHuntAttachmentSlot::Optic, UHuntScopeViewComponent::SightSocketName) : nullptr;
	const USceneComponent* SightComponent = Optic ? static_cast<const USceneComponent*>(Optic) : WeaponMesh;
	if (WeaponMesh && SightComponent->DoesSocketExist(UHuntScopeViewComponent::SightSocketName) && WeaponMesh->GetAttachParent() == FirstPersonArms)
	{
		const FVector SightInCamera = ArmsWorldToCamera(ArmsToCamera, SightComponent->GetSocketLocation(UHuntScopeViewComponent::SightSocketName));
		// 배율 조준경은 앞뒤도 옮겨 접안렌즈를 눈 거리 ScopeEyeRelief에 둔다: 총마다 레일 위치·자세가 달라도 조준경이 똑같이 보인다
		const float EyeReliefOffset = ScopeView->GetEquippedOpticMesh() ? UHuntScopeViewComponent::ScopeEyeRelief - SightInCamera.X : 0.f;
		ArmsToCamera.AddToTranslation(FVector(EyeReliefOffset, -SightInCamera.Y, -SightInCamera.Z) * AimBlend);
	}
	return ArmsToCamera;
}

FVector AHuntCharacter::ArmsWorldToCamera(const FTransform& ArmsToCamera, const FVector& WorldLocation) const
{
	// 월드 위치를 현재 팔 기준으로 바꾼 뒤, 이번 프레임에 둘 팔 위치(ArmsToCamera)로 카메라 기준 위치를 구한다
	return ArmsToCamera.TransformPosition(FirstPersonArms->GetComponentTransform().InverseTransformPosition(WorldLocation));
}

void AHuntCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AHuntCharacter::Move);
	EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &AHuntCharacter::Look);
	EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &AHuntCharacter::JumpOrStandUp);
	EnhancedInput->BindAction(CrouchAction, ETriggerEvent::Started, this, &AHuntCharacter::ToggleCrouch);
	EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	EnhancedInput->BindAction(RunAction, ETriggerEvent::Started, this, &AHuntCharacter::ToggleRun);
	EnhancedInput->BindAction(SprintAction, ETriggerEvent::Started, this, &AHuntCharacter::StartSprint);
	EnhancedInput->BindAction(SprintAction, ETriggerEvent::Completed, this, &AHuntCharacter::StopSprint);
	EnhancedInput->BindAction(FireAction, ETriggerEvent::Started, WeaponAction.Get(), &UHuntWeaponActionComponent::StartFire);
	EnhancedInput->BindAction(FireAction, ETriggerEvent::Completed, WeaponAction.Get(), &UHuntWeaponActionComponent::StopFire);
	EnhancedInput->BindAction(AimAction, ETriggerEvent::Started, this, &AHuntCharacter::StartAim);
	EnhancedInput->BindAction(AimAction, ETriggerEvent::Completed, this, &AHuntCharacter::StopAim);
	EnhancedInput->BindAction(ReloadAction, ETriggerEvent::Started, WeaponAction.Get(), &UHuntWeaponActionComponent::StartReload);
	EnhancedInput->BindAction(FireModeAction, ETriggerEvent::Started, this, &AHuntCharacter::ToggleFireMode);
	EnhancedInput->BindAction(HolsterAction, ETriggerEvent::Started, WeaponAction.Get(), &UHuntWeaponActionComponent::ToggleHolster);
	EnhancedInput->BindAction(ZeroAdjustAction, ETriggerEvent::Started, this, &AHuntCharacter::AdjustZero);
	// Started는 휠을 연속 프레임으로 굴리면 첫 칸만 잡으므로 Triggered
	EnhancedInput->BindAction(MagnificationAdjustAction, ETriggerEvent::Triggered, this, &AHuntCharacter::AdjustMagnification);
}

void AHuntCharacter::ToggleFireMode()
{
	AHuntWeapon* EquippedWeapon = GetEquippedWeapon();
	if (EquippedWeapon && IsWeaponInHands())
	{
		EquippedWeapon->ToggleFireMode();
	}
}

void AHuntCharacter::SetWeaponHolstered(bool bHolster)
{
	if (IsWeaponHolstered() == bHolster)
	{
		return;
	}
	Stance = bHolster ? EHuntWeaponStance::Holstered : EHuntWeaponStance::Relaxed;
	// 1인칭 총이 바로 등으로 가므로 조준이 덜 풀렸으면 바로 푼다. 천천히 풀면 총 없이 조준경 테두리·레티클만 남는다
	AimAlpha = 0.f;
	// 벽 앞 내린 자세는 총을 든 자세 기준이라 맨손 자세에 섞이지 않게 바로 없앤다
	WallBlockAlpha = 0.f;
	WeaponEquip->ApplyHolsteredState();
}

void AHuntCharacter::AdjustZero(const FInputActionValue& Value)
{
	AHuntWeapon* EquippedWeapon = GetEquippedWeapon();
	if (EquippedWeapon && IsWeaponInHands())
	{
		EquippedWeapon->AdjustZero(FMath::RoundToInt(Value.Get<float>()));
	}
}

float AHuntCharacter::GetZeroDistance() const
{
	const AHuntWeapon* EquippedWeapon = GetEquippedWeapon();
	return EquippedWeapon && EquippedWeapon->GetOptic() ? EquippedWeapon->GetZeroDistance() : 0.f;
}

void AHuntCharacter::AdjustMagnification(const FInputActionValue& Value)
{
	AHuntWeapon* EquippedWeapon = GetEquippedWeapon();
	if (EquippedWeapon && Stance == EHuntWeaponStance::Aiming)
	{
		EquippedWeapon->AdjustMagnification(FMath::RoundToInt(Value.Get<float>()));
	}
}

float AHuntCharacter::GetMagnification() const
{
	const AHuntWeapon* EquippedWeapon = GetEquippedWeapon();
	return EquippedWeapon && EquippedWeapon->GetOptic() ? EquippedWeapon->GetMagnification() : 0.f;
}

void AHuntCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();
	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);

	FVector Direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X) * Input.Y + FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y) * Input.X;
	// 카메라가 벽에 닿아 있으면 벽으로 들어가는 성분만 뺀다(벽을 따라 옆으로는 간다)
	Direction -= CameraWallNormal * FMath::Min(0.f, FVector::DotProduct(Direction, CameraWallNormal));
	AddMovementInput(Direction);
}

void AHuntCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();
	// 줌으로 FOV가 줄어든 만큼 감도를 낮춘다(화면 중앙 기준 일치, CS2 방식). 현재 FOV를 써서 조준 전환 중에도 이어진다
	const float ZoomScale = GetZoomScale();

	AddControllerYawInput(Input.X * ZoomScale);
	AddControllerPitchInput(Input.Y * ZoomScale);
}

void AHuntCharacter::ToggleRun()
{
	bRunning = !bRunning;
}

void AHuntCharacter::ToggleCrouch()
{
	if (bIsCrouched)
	{
		UnCrouch();
	}
	// 공중에서는 캡슐이 바닥이 아니라 중심 기준으로 줄어 메시·카메라가 한 번에 튄다. 웅크리기는 땅에서만
	else if (!GetCharacterMovement()->IsFalling())
	{
		Crouch();
	}
}

void AHuntCharacter::JumpOrStandUp()
{
	if (bIsCrouched)
	{
		UnCrouch();
		return;
	}
	Jump();
}

void AHuntCharacter::StartSprint()
{
	bWantsToSprint = true;
}

void AHuntCharacter::StopSprint()
{
	bWantsToSprint = false;
}

void AHuntCharacter::StartAim()
{
	// 총이 없거나 넣었거나, 넣기·꺼내기 중에 누른 조준은 없던 것으로 한다(끝난 뒤 다시 눌러야 조준)
	if (!GetWeaponDefinition() || !IsWeaponInHands())
	{
		return;
	}
	bAimHeld = true;
	// 재장전 중에는 조준하지 않는다(끝난 뒤 다시 눌러야 조준). 볼트 조작 중이거나 재장전에 볼트 조작이 이어지면, 누르고 있는 동안은 끝난 뒤 ResumeHeldAim이 조준한다
	const EHuntWeaponAction Action = WeaponAction->GetCurrentAction();
	if (Action != EHuntWeaponAction::Reloading && Action != EHuntWeaponAction::FireAction)
	{
		Stance = EHuntWeaponStance::Aiming;
	}
}

void AHuntCharacter::StopAim()
{
	// 무시한 조준(StartAim)이나 넣으면서 푼 조준(EnterRelaxedStance)의 버튼을 뗀 것이면 자세를 바꾸지 않는다
	if (bAimHeld)
	{
		bAimHeld = false;
		EnterReadyStance();
	}
}
