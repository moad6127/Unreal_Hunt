// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Weapon/Data/WeaponTypes.h"
#include "HuntCharacter.generated.h"

class AHuntWeapon;
class UCameraComponent;
class UInputAction;
class UStaticMeshComponent;
class UWeaponDefinition;
struct FInputActionValue;
class UHuntScopeViewComponent;
class UHuntWeaponActionComponent;
class UHuntWeaponEquipComponent;
class UHuntWeaponMotionComponent;

// 총 자세. Relaxed = 총 내림(기본), Ready = 허리 사격 자세, Aiming = 조준, Holstered = 총을 등에 메고 맨손
enum class EHuntWeaponStance : uint8
{
	Relaxed,
	Ready,
	Aiming,
	Holstered,
};

UCLASS()
class HUNT_API AHuntCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AHuntCharacter();
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	// 장착 중인 총(1인칭, 발사용). 없으면 nullptr. 나머지 총과 로드아웃은 GetWeaponEquip
	AHuntWeapon* GetEquippedWeapon() const;

	// 화면 표시용 현재 영점 거리(m). 조준경이 없으면 0(영점 조절 불가, 표시 숨김)
	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetZeroDistance() const;

	// 화면 표시용 현재 배율(휠로 맞춘 값). 조준경이 없으면 0(표시 숨김)
	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetMagnification() const;
	UHuntWeaponEquipComponent* GetWeaponEquip() const { return WeaponEquip; }
	UHuntWeaponActionComponent* GetWeaponAction() const { return WeaponAction; }
	UHuntWeaponMotionComponent* GetWeaponMotion() const { return WeaponMotion; }
	UHuntScopeViewComponent* GetScopeView() const { return ScopeView; }
	USkeletalMeshComponent* GetFirstPersonArms() const { return FirstPersonArms; }
	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }
	// 총을 넣은 상태(맨손)인지. 총 액터 3개는 그대로 살아 있다
	bool IsWeaponHolstered() const { return Stance == EHuntWeaponStance::Holstered; }
	// 총이 손에 있어 조준·재장전 등을 할 수 있는지(넣었거나 넣고 꺼내는 중이면 false)
	bool IsWeaponInHands() const;
	EHuntWeaponStance GetStance() const { return Stance; }
	// 작업대를 쓰는 동안 캐릭터와 총 3개를 숨긴다. 총을 넣은 상태는 그대로 둔다
	void SetAtWorkbench(bool bAtWorkbench);
	const UWeaponDefinition* GetWeaponDefinition() const;
	// 조준 블렌드(0 = 지향사격, 1 = 완전 조준). 시작·끝이 부드럽게 감속되는 값이라 카메라와 애님이 같이 쓴다
	float GetAimBlend() const { return FMath::SmoothStep(0.f, 1.f, AimAlpha); }

	// 걸음 상태(false = 걷기, true = 조깅·질주). 이동 애니메이션을 섞지 않고 이 값으로 바꿔 끼운다
	bool IsRunGait() const { return bRunGait; }

	// 지금 쏘면 탄이 퍼지는 원뿔의 반각(도). 발사와 크로스헤어가 같이 쓴다
	float GetCurrentSpread() const;

	// 시야각 FOV의 세로 절반 각도의 탄젠트. 엔진 기본 MaintainYFOV: FOV는 카메라 AspectRatio에서의 가로 값이고 세로 시야가 고정이라, 세로 기준이면 PIE 창 비율과 무관하다
	float GetTanHalfVerticalFOV(float FOV) const;

	// 벽에 막혀 총을 내린 정도(0 = 평소, 1 = 다 내림). 애님은 내린 자세를 이만큼 섞고, 총은 이만큼 총구 방향으로 쏜다
	float GetWallBlockAlpha() const { return WallBlockAlpha; }

	// 대기(Relaxed) 자세 블렌드(0 = 준비, 1 = 대기). 시작·끝이 부드럽게 감속된다. 1인칭 대기 포즈가 쓴다
	float GetRelaxedBlend() const { return FMath::SmoothStep(0.f, 1.f, RelaxedAlpha); }

	// 위 블렌드의 감속 전 진행도(0~1, 일정 속도). 들기·내리기 차이 클립을 이 진행도로 평가한다
	float GetRelaxedProgress() const { return RelaxedAlpha; }

	// 대기 자세로 가야 하는지(가는 중이거나 이미 대기). 하체는 이 값이 바뀌는 순간 총과 함께 출발한다
	bool WantsRelaxedStance() const;

	// 아래는 총 동작(WeaponAction)이 자세를 바꿀 때 부른다
	// 준비 자세로 바꾸고 유지 시간을 처음부터 센다
	void EnterReadyStance();
	// 조준·준비를 풀고 대기 자세로 둔다. 누르고 있던 조준 버튼은 없던 것으로 한다
	void EnterRelaxedStance();
	// 조준 버튼을 누르고 있으면 다시 조준한다
	void ResumeHeldAim();
	// 총을 넣은 상태(내 총·전신 총은 등으로, 렌즈 총 숨김, 맨손 애님 레이어)로 바꾸거나 되돌린다
	void SetWeaponHolstered(bool bHolster);

protected:
	virtual void BeginPlay() override;
	virtual void NotifyControllerChanged() override;
	// 캡슐 높이가 한 프레임에 바뀌므로 캡슐 기준 카메라 위치를 그만큼 옮겨 시점이 튀지 않게 한다
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	// 내 화면에만 보이는 1인칭 팔(카메라에 붙음). 메시·애님 BP는 BP에서 정한다
	// 1인칭 애니메이션(LPSP 원본 리타깃)은 메시 공간이 곧 카메라 공간이라(머리 = 원점, +Y = 정면) 카메라에 그대로 붙인다
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mesh")
	TObjectPtr<USkeletalMeshComponent> FirstPersonArms;

	// 내 화면에만 보이는 하체. 전신 메시 포즈를 그대로 따라간다(Leader Pose)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mesh")
	TObjectPtr<USkeletalMeshComponent> FirstPersonLegs;

	// 반동·총 킥·흔들림·카메라 펀치
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<UHuntWeaponMotionComponent> WeaponMotion;

	// 총 조립(로드아웃, 총 3개 붙이기, 끈, 보이기, 애님 레이어)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<UHuntWeaponEquipComponent> WeaponEquip;

	// 총 동작(발사, 볼트 조작, 재장전, 넣기·꺼내기)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<UHuntWeaponActionComponent> WeaponAction;

	// 조준경 화면(렌즈·그림자·레티클·배율)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UHuntScopeViewComponent> ScopeView;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> RunAction;

	// 누르고 있는 동안 질주
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> SprintAction;

	// 누를 때마다 웅크리기·일어서기
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ReloadAction;

	// 단발↔연발 전환(전환 가능한 총만)
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> FireModeAction;

	// 영점 올리기·내리기(1D 값: 위 화살표 +1, 아래 화살표 -1). 조준경이 있을 때만
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ZeroAdjustAction;

	// 조준경 배율 올리기·내리기(1D 값: 마우스 휠 위 +, 아래 -). 조준 중에만
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MagnificationAdjustAction;

	// 누를 때마다 총 넣기·꺼내기
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> HolsterAction;

	// BeginPlay에서 이 총을 스폰해 손에 든다. 비워두면 맨손
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<UWeaponDefinition> DefaultWeapon;

	// 카메라 정면으로 벽을 찾는 거리(cm). 벽이 이보다 가까워지면 총을 내리기 시작한다. WallBlockFullDistance보다 커야 한다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Wall Block", meta = (ClampMin = "0.0", Units = "cm"))
	float WallBlockStartDistance = 75.f;

	// 벽이 이 거리(cm) 이하면 총을 다 내린다. WallBlockStartDistance보다 작아야 한다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Wall Block", meta = (ClampMin = "0.0", Units = "cm"))
	float WallBlockFullDistance = 45.f;

	// 총을 내리고 올리는 속도. 낮추면 조준·질주가 다시 되는 시점도 늦어진다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Wall Block", meta = (ClampMin = "0.1"))
	float WallBlockInterpSpeed = 10.f;

private:
	// 걷기
	static constexpr float WalkSpeed = 165.f;
	// 조깅(달리기 토글). BS_Hunt_Loco_Fwd의 ALS 달리기 샘플 속도
	static constexpr float RunSpeed = 350.f;
	// 질주. BS_Hunt_Loco_Fwd의 ALS 질주 샘플 속도
	static constexpr float SprintSpeed = 600.f;
	// 웅크려 걷기 속도(ALS CLF 걷기 ≈ 서서 걷기). 웅크린 동안은 달리기·질주 없이 이 속도만 쓴다(조준 중에는 조준 걷기 속도)
	static constexpr float CrouchSpeed = 150.f;

	// 조준을 풀거나 쏜 뒤 준비 자세(총구 앞)를 유지하는 시간(초). 지나면 총을 내린다
	static constexpr float ReadyHoldTime = 2.f;

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void ToggleRun();
	void ToggleCrouch();
	// 웅크린 채 누르면 일어서기만 한다
	void JumpOrStandUp();
	void StartSprint();
	void StopSprint();
	void ToggleFireMode();
	void AdjustZero(const FInputActionValue& Value);
	void AdjustMagnification(const FInputActionValue& Value);
	void StartAim();
	void StopAim();

	// 생성자에서 컴포넌트 구성
	void SetupBodyMesh();
	void CreateFirstPersonCamera();
	void CreateFirstPersonArms();
	void CreateFirstPersonLegs();
	void SetupMovement();

	// 이동 속도·걸음 상태
	void UpdateMovementSpeed(float DeltaSeconds);
	float GetInputAngle(const FVector& InputDirection) const;
	float GetDirectionSpeedScale(float Angle) const;
	float GetBaseSpeed(float Angle) const;
	// 이 입력 각도(정면 기준 0~180)로 질주할 수 있는지
	bool CanSprint(float Angle) const;
	void ApproachMaxWalkSpeed(float TargetSpeed, float DeltaSeconds);

	// 카메라·조준
	void UpdateHeadCameraLocation(float DeltaSeconds);
	// 카메라가 벽에 들어가면 벽 앞에 세우고 캐릭터를 뒤로 걷게 한다
	void UpdateCameraWall();
	void UpdateAimAlpha(float DeltaSeconds);
	// 조준하는 데 걸리는 시간(초) = 총 기본값 × 부착물 배율. 총이 있을 때만 부른다
	float GetAimDownSightsTime() const;
	// 카메라 위치·시야각과 카메라 펀치. 조준경 화면(ScopeView->UpdateLensView)이 이 결과를 쓰므로 먼저 호출
	void UpdateCameraView(float AimBlend);
	// 지금 시야가 평소 시야보다 좁은 비율(1 = 평소, 배율이 높을수록 작다)
	float GetZoomScale() const;
	void UpdateWallBlock(float DeltaSeconds);
	// 벽에 막혀 총이 내려가기 시작했는지. 이 동안은 조준과 질주를 할 수 없다
	bool IsWallBlocked() const { return WallBlockAlpha >= 0.1f; }
	// 총 자세 전환(준비 유지 시간, 내린 정도)
	void UpdateStance(float DeltaSeconds);
	// 공중 탄퍼짐 비율
	void UpdateAirSpread(float DeltaSeconds);
	// 1인칭 팔 (조준 정렬 + 흔들림·킥)
	void UpdateFirstPersonArms(float AimBlend);
	// 탄 수를 화면 디버그 글자로 보여 준다
	void ShowAmmoDebugText() const;
	FTransform GetSightAlignedArmsTransform(float AimBlend) const;
	FVector ArmsWorldToCamera(const FTransform& ArmsToCamera, const FVector& WorldLocation) const;

	// 달리기 토글 상태. 실제 최대 속도는 Tick에서 이동 방향 비율을 곱해 정한다
	bool bRunning = false;

	// 질주 키를 누르고 있는지. 조준 중이거나 정면이 아니면 무시한다
	bool bWantsToSprint = false;

	// shortcut: 복제하지 않아 다른 플레이어에게는 걷기 상태로 보인다, 멀티 점검 때 달리기·질주 상태와 함께 복제
	bool bRunGait = false;

	// 조준 진행도(0~1, 선형). 총의 AimDownSightsTime 동안 변한다
	float AimAlpha = 0.f;

	// 공중 탄퍼짐 비율(0 = 땅, 1 = 공중). AirSpreadInterpSpeed로 따라간다
	float AirSpreadAlpha = 0.f;

	// shortcut: 복제하지 않아 다른 플레이어에게는 총을 내린 자세가 안 보인다, 멀티 점검 때 조준 상태와 함께 복제
	float WallBlockAlpha = 0.f;

	// 카메라가 닿은 벽의 수평 법선(벽 바깥쪽). 닿지 않으면 0. 이동 입력에서 벽 쪽 성분을 막는 데 쓴다
	FVector CameraWallNormal = FVector::ZeroVector;

	// 카메라가 벽에 들어가 뒤로 밀어내는 중인지. 벽에서 CameraWallMargin만큼 떨어지면 끝난다
	bool bCameraWallPush = false;

	// 조준 버튼을 누르고 있으면 Aiming
	// shortcut: 총 자세를 복제하지 않는다(다른 플레이어에게는 대기 자세로 보이고 조준 자세가 안 보임), 멀티 점검 때 복제 추가
	EHuntWeaponStance Stance = EHuntWeaponStance::Relaxed;

	// 대기 자세로 총을 내린 정도(0~1, 선형). 드는 시간·내리는 시간은 UpdateStance가 정한다
	float RelaxedAlpha = 1.f;

	// 준비 자세 남은 시간(초)
	float ReadyTimeLeft = 0.f;

	// 조준 버튼을 누르고 있는지(볼트 조작이 끝나면 다시 조준할지)
	bool bAimHeld = false;

	// 머리를 보간으로 따라가는 카메라 위치(캡슐 기준)
	FVector HeadCameraLocation = FVector::ZeroVector;

	// BP에 정한 팔의 카메라 기준 위치. 조준 정렬은 여기서부터 옮긴다
	FTransform ArmsBaseTransform = FTransform::Identity;

	float DefaultFOV = 90.f;
	// BP 카메라의 First Person Scale(벽 뚫림 방지용). 조준하면 1로 보간한다
	float DefaultFirstPersonScale = 1.f;
};
