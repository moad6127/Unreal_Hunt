// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Weapon/Attachment/AttachmentTypes.h"
#include "HuntCharacter.generated.h"

class AHuntWeapon;
class UCameraComponent;
class UInputAction;
class UStaticMeshComponent;
class UWeaponDefinition;
class UAnimInstance;
struct FInputActionValue;
class UHuntInteractableComponent;

// 바라보는 상호작용 대상이 바뀌면 알린다(없어지면 nullptr). 오버레이 위젯이 안내 문구를 바꾼다
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHuntInteractFocusChangedSignature, UHuntInteractableComponent*, Interactable);

// 총 자세. Relaxed = 총 내림(기본), Ready = 허리 사격 자세, Aiming = 조준, Holstered = 총을 등에 메고 맨손
enum class EHuntWeaponStance : uint8
{
	Relaxed,
	Ready,
	Aiming,
	Holstered,
};

// 팔·총이 움직이는 동작. 동시에 둘이 될 수 없다(재장전은 볼트 조작을 끊고 시작)
// FirePending = 쏜 뒤 볼트 조작을 기다림(조준 유지, 발사 막음), FireAction = 볼트 조작 중(조준 막음), Reloading = 재장전 중(쏘기·조준·질주 막음)
// Holstering·Drawing = 총을 넣거나 꺼내는 중(쏘기·조준·재장전·질주·다시 넣기 막음). 손에 든 총이 등으로 바뀌는 시점은 자세(Holstered)가 정한다
enum class EHuntWeaponAction : uint8
{
	None,
	FirePending,
	FireAction,
	Reloading,
	Holstering,
	Drawing,
};

UCLASS()
class HUNT_API AHuntCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AHuntCharacter();
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	AHuntWeapon* GetEquippedWeapon() const { return EquippedWeapon; }

	// 지금 총의 개조 상태(실제로 달린 것)
	const FHuntWeaponLoadout& GetLoadout() const { return Loadout; }

	// 로드아웃대로 총을 조립한다. 시작·개조 모두 이 함수: 총 종류가 다르면 총 3개(1인칭·전신·렌즈 속)를 새로 스폰하고,
	// 같으면 부착물만 처음부터 다시 단 뒤 손 자리·렌즈 속 총·레티클·애님 레이어를 다시 맞추고 탄을 채운다.
	// 총 동작(재장전·볼트 조작·넣기·꺼내기) 중이면 바꾸지 않고 false
	bool ApplyLoadout(const FHuntWeaponLoadout& NewLoadout);

	// 지금 로드아웃의 그 슬롯을 이 부착물로 바꾼다. 거부되면(호환 안 됨) 원래대로 두고 false. 다른 부착물이 빠질 수 있다(예: 레일 없는 핸드가드 → 손잡이)
	bool TryEquipAttachment(UAttachmentDefinition* Attachment);

	// 그 슬롯을 비운다. 필수 슬롯이면 거부하고 false
	bool TryRemoveAttachment(EHuntAttachmentSlot Slot);

	// 개발용 콘솔 명령(PIE ~ 콘솔). 경로 예: /Game/Data/Attachments/Optic/DA_Scope_25x56
	UFUNCTION(Exec)
	void HuntEquip(const FString& AttachmentPath);

	// 슬롯 이름 예: Optic, Underbarrel
	UFUNCTION(Exec)
	void HuntUnequip(const FString& SlotName);

	// 총 종류를 출고 상태로 바꾼다. 경로 예: /Game/Data/Weapons/DA_M4
	UFUNCTION(Exec)
	void HuntEquipWeapon(const FString& WeaponPath);

	// 화면 표시용 현재 영점 거리(m). 조준경이 없으면 0(영점 조절 불가, 표시 숨김)
	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetZeroDistance() const;

	// 화면 표시용 현재 배율(휠로 맞춘 값). 조준경이 없으면 0(표시 숨김)
	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetMagnification() const;
	AHuntWeapon* GetBodyWeapon() const { return BodyWeapon; }
	AHuntWeapon* GetLensWeapon() const { return LensWeapon; }
	// 총을 넣은 상태(맨손)인지. 총 액터 3개는 그대로 살아 있다
	bool IsWeaponHolstered() const { return Stance == EHuntWeaponStance::Holstered; }
	// 총을 넣거나 꺼내는 동작 중인지
	bool IsHolsterActionPlaying() const { return WeaponAction == EHuntWeaponAction::Holstering || WeaponAction == EHuntWeaponAction::Drawing; }
	const UWeaponDefinition* GetWeaponDefinition() const;
	// 지금 쓸 애님 레이어. 넣은 상태면 맨손, 아니면 장착된 총몸의 것(없으면 총 DA의 것)
	TSubclassOf<UAnimInstance> GetThirdPersonAnimLayers() const;
	TSubclassOf<UAnimInstance> GetFirstPersonAnimLayers() const;

	// 전신 총을 손(ik_hand_gun)에 붙이는 자리. 0 = HandGrip_R 기준(허리 사격 손), 1 = 총의 대기 오른손 소켓(Socket_RightHand_Relaxed) 기준
	// 전신 애님이 매 프레임 대기 오른손 가중치로 부른다
	void SetBodyWeaponRelaxedGrip(float RelaxedHandAlpha);
	// 위 자리(ik_hand_gun 기준 총의 상대 트랜스폼)를 계산만 한다
	FTransform GetBodyWeaponGrip(float RelaxedHandAlpha) const;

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

	UPROPERTY(BlueprintAssignable, Category = "Interact")
	FHuntInteractFocusChangedSignature OnInteractFocusChanged;

	// 발사 반동. Kick만큼 조준선을 RecoilSmoothTime 동안 올리고, 사격을 멈추면 RecoilRecovery 비율만큼 되돌린다
	void AddRecoil(const FRotator& Kick);

	// 장착한 총의 킥(화면에 보이는 총 반동)을 한 발 더한다. 연사하면 쌓이고 KickRecoverySpeed로 돌아온다
	void AddWeaponKick();

	// 카메라 펀치(쏠 때 화면만 짧게 튀는 연출)를 한 발 더한다. 조준점·탄착은 바뀌지 않고 PunchDuration 안에 제자리로 돌아온다
	void AddCameraPunch();

	// 재장전 완료 시점(1인칭 재장전 애님의 AN_ReloadComplete 노티파이: 일반 = 탄창 꽂힘, 빈 탄창 = 멈치 치기)에 탄창을 채운다
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void CompleteReload();

	// 장전 시점(1인칭 볼트 조작 애님의 AN_ChamberRound 노티파이: 볼트가 새 탄을 물고 닫힘)에 탄창에서 약실로 한 발 옮긴다
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void ChamberRound();

	// 노리쇠가 뒤로 빠져 약실이 열린 시점(볼트 조작 애님의 AN_BoltOpen 노티파이). 장전될 때까지 재장전을 무시한다
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void OpenBolt();

	// 노리쇠가 끝까지 물러난 시점(볼트 조작·볼트액션 빈 탄창 재장전 애님의 AN_EjectCase 노티파이). 약실에 남은 탄피를 뺀다
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void EjectCase();

	// 넣기·꺼내기 동작에서 총이 등 소켓에 있는 시점(1인칭 클립의 AN_HolsterSwap 노티파이). 내 총·전신 총을 손↔등으로 옮기고 애님 레이어를 같이 바꾼다
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void SwapHolsteredWeapon();

	// 전신 총을 붙인다. 넣은 상태면 등 소켓(Socket_Sling), 아니면 ik_hand_gun. ABP가 ik_hand_gun에 weapon_r을 복사한다(평소엔 손 자리, 손이 총을 놓는 클립은 weapon_r에 총 위치를 구움)
	void AttachBodyWeapon();

	// 총을 붙이는 뼈(1인칭 팔·전신 공통). 손 IK 목표도 이 뼈 기준으로 계산한다
	// 1인칭: LPSP 애니메이션은 총을 ik_hand_gun(SOCKET_Weapon)으로 움직이고 손은 그 총을 잡는다
	static inline const FName WeaponBoneName = FName(TEXT("ik_hand_gun"));

	// 전신 메시(SKM_Manny_Simple)의 등 소켓(spine_05). 넣은 총의 원점이 여기에 오고 +Y가 총열, 모든 총이 같은 자리를 쓴다
	static inline const FName SlingSocketName = FName(TEXT("Socket_Sling"));

	// 총 동작 애니메이션 슬롯. 애님은 이 슬롯이 섞인 만큼 손 IK를 끈다(손이 총 그립을 떠나 탄창을 잡도록)
	static inline const FName FirstPersonActionSlot = FName(TEXT("DefaultSlot"));
	static inline const FName ThirdPersonActionSlot = FName(TEXT("UpperBody"));
	// 1인칭 발사 동작(볼트 조작) 슬롯. ABP가 왼팔(clavicle_l 아래)은 평소 자세로 두므로 왼손 IK가 그립에 남는다
	static inline const FName FirstPersonFireActionSlot = FName(TEXT("FireAction"));

	// 총 동작 애니메이션을 1인칭 팔·전신 상체·두 총 메시에 같이 재생한다. 1인칭 팔 애니메이션 길이(초)를 돌려준다(없으면 0)
	float PlayWeaponActionAnims(const FHuntWeaponActionAnims& Anims, FName FirstPersonSlot = FirstPersonActionSlot);

	// 발사 동작 애니메이션 재생. 팔이 움직이는 동작(볼트 조작)이면 잠시 조준을 유지한 뒤(발사키를 누르고 있으면 뗄 때까지) 조준을 풀고 조작한다.
	// 끝났을 때 조준 버튼을 누르고 있으면 다시 조준한다. Anims는 총몸 DA나 총 DA의 칸이어야 한다(대기 중 주소를 들고 있음)
	void PlayFireActionAnims(const FHuntWeaponActionAnims& Anims);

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

	// 조준경 렌즈 마스크 MPC. 벡터 ScopeLens = (접안렌즈 중심 X 오른쪽, Y 위, 반지름, 조준 정도). 위치·반지름은 화면 중앙 원점, 화면 세로 절반 = 1
	// 조준경 머티리얼이 이 원 안을 잘라내고, 카메라 포스트프로세스가 레티클을 그린다
	UPROPERTY(EditDefaultsOnly, Category = "Camera|Aim")
	TObjectPtr<class UMaterialParameterCollection> ScopeLensParameters;

	// 레티클 포스트프로세스 머티리얼(텍스처 파라미터 ReticleTexture). 시작할 때 카메라에 인스턴스로 붙이고 조준경의 Reticle을 넣는다
	UPROPERTY(EditDefaultsOnly, Category = "Camera|Aim")
	TObjectPtr<class UMaterialInterface> ScopeReticleMaterial;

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

	// 바라보는 상호작용 대상(UHuntInteractableComponent)을 쓴다
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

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

	// 카메라에서 상호작용 대상을 찾는 거리(cm)
	UPROPERTY(EditDefaultsOnly, Category = "Interact", meta = (ClampMin = "0.0", Units = "cm"))
	float InteractDistance = 250.f;

	// 장착 중인 총(발사용). 1인칭 팔에 붙고 내 화면에만 보인다. 없으면 맨손
	UPROPERTY(Transient)
	TObjectPtr<AHuntWeapon> EquippedWeapon;

	// 전신 손에 든 같은 총. 다른 사람에게 보이고 내 화면에는 그림자만 남는다
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Weapon")
	TObjectPtr<AHuntWeapon> BodyWeapon;

	// 1인칭 총에 겹친 복제 총. 조준경 렌즈 원 안에서만, 세상과 같은 FOV(배율)로 보여 렌즈로 본 총열이 된다. 내 화면에만 보인다
	UPROPERTY(Transient)
	TObjectPtr<AHuntWeapon> LensWeapon;

	// 개조 상태의 원본. 총 3개는 이대로 조립한다(ApplyLoadout). 시작할 때 DefaultWeapon의 출고 상태
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Weapon")
	FHuntWeaponLoadout Loadout;

	// 총을 넣은 동안(맨손) 총 계열 대신 연결하는 애님 레이어
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TSubclassOf<UAnimInstance> UnarmedThirdPersonLayers;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TSubclassOf<UAnimInstance> UnarmedFirstPersonLayers;

	// 지금 연결된 애님 레이어(바꿀 때 끊기 위해)
	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> LinkedThirdPersonLayers;

	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> LinkedFirstPersonLayers;

private:
	// 걷기
	static constexpr float WalkSpeed = 165.f;
	// 조깅(달리기 토글). BS_Hunt_Loco_Fwd의 ALS 달리기 샘플 속도
	static constexpr float RunSpeed = 350.f;
	// 질주. BS_Hunt_Loco_Fwd의 ALS 질주 샘플 속도
	static constexpr float SprintSpeed = 600.f;
	// 웅크려 걷기 속도(ALS CLF 걷기 ≈ 서서 걷기). 웅크린 동안은 달리기·질주 없이 이 속도만 쓴다(조준 중에는 조준 걷기 속도)
	static constexpr float CrouchSpeed = 150.f;

	// 조준 시 시야각(가늠쇠 기준). 배율 있는 조준경을 달면 조준경의 실제 시야로 정한다(GetAimFOV)
	static constexpr float AimFOV = 70.f;
	// 조준을 다 했을 때 접안렌즈 유리 원의 화면 반지름(화면 세로 절반 = 1, 곧 지름 / 화면 높이). 총과 조준경에 상관없이 같은 크기로 보이게 한다
	static constexpr float ScopeLensScreenRadius = 0.7f;
	// 조준 중 눈(카메라)~접안렌즈 거리(cm). 실제 조준경 아이 릴리프(S&B PM II 9cm). 모든 총·조준경이 이 거리로 조준한다
	static constexpr float ScopeEyeRelief = 9.f;
	// 조준 시 화면 중앙에 올 총의 가늠자 소켓. 조준하는 동안 팔 전체를 옮겨 이 소켓을 시선 축 위에 둔다
	static inline const FName SightSocketName = FName(TEXT("Socket_Sight"));

	// 조준을 풀거나 쏜 뒤 준비 자세(총구 앞)를 유지하는 시간(초). 지나면 총을 내린다
	static constexpr float ReadyHoldTime = 2.f;
	// 총 동작 애니메이션의 블렌드 인·아웃(초). 재장전이 끊은 볼트 조작이 장전 노티파이에 닿지 않는 조건이 이 값에 달려 있다(ChamberRound)
	static constexpr float ActionBlendTime = 0.2f;

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void ToggleRun();
	void ToggleCrouch();
	// 웅크린 채 누르면 일어서기만 한다
	void JumpOrStandUp();
	void StartSprint();
	void StopSprint();
	void StartFire();
	void StopFire();
	void ToggleFireMode();
	// 넣기·꺼내기 동작을 시작한다. 다른 동작(재장전·볼트 조작·넣기·꺼내기) 중이면 무시한다
	void ToggleHolster();
	// 총을 넣은 상태(내 총·전신 총은 등으로, 렌즈 총 숨김, 맨손 애님 레이어)로 바꾸거나 되돌린다
	void SetWeaponHolstered(bool bHolster);
	void FinishHolsterAction();
	// 총이 손에 있어 조준·재장전 등을 할 수 있는지(넣었거나 넣고 꺼내는 중이면 false)
	bool IsWeaponInHands() const { return !IsWeaponHolstered() && !IsHolsterActionPlaying(); }
	void AdjustZero(const FInputActionValue& Value);
	void AdjustMagnification(const FInputActionValue& Value);
	void StartAim();
	void StopAim();
	// 탄창이 덜 찼으면 볼트 조작을 끊고 바로 재장전 애니메이션을 재생한다. 탄은 완료 노티파이(CompleteReload)에서, 노티파이가 없으면 애님 끝(FinishReload)에서 채운다.
	// 끝났을 때 약실이 비어 있으면 볼트 조작으로 장전한다(탄창이 가득이고 약실만 비었으면 볼트 조작만)
	void StartReload();
	// 볼트 조작을 기다리거나 하는 중이면 끊는다(타이머·상태 정리, 1인칭 발사 동작 슬롯 정지)
	void CancelFireAction();
	// 볼트 조작 애님(FireAnims)을 기다림 없이 재생해 장전한다
	void StartChamberAction();
	void FinishReload();
	void StartFireAction();
	void FinishFireAction();
	void Interact();
	void UpdateWeaponVisibility();

	// 생성자에서 컴포넌트 구성
	void SetupBodyMesh();
	void CreateFirstPersonCamera();
	void CreateFirstPersonArms();
	void CreateFirstPersonLegs();
	void SetupMovement();

	// 있던 총 3개를 지우고 이 종류로 1인칭 팔용(EquippedWeapon)·전신용(BodyWeapon)·렌즈 속(LensWeapon)을 스폰한다(부착물 없이)
	void SpawnWeapons(UWeaponDefinition* Definition);
	AHuntWeapon* SpawnWeapon(UWeaponDefinition* Definition);
	// 1인칭 총을 붙인다. 넣은 상태면 가슴 뼈의 등 자리(전신 Socket_Sling과 같은 값), 아니면 ik_hand_gun
	void AttachFirstPersonWeapon();
	// 총을 든 동안의 끈 모양(넣기 끈 애님의 첫 모양)으로 둔다. 넣은 상태면 넣기 끈 애님의 끝 모양
	void ResetSlings();
	// LensWeapon을 1인칭 총에 겹쳐 붙이고 렌즈 안 전용으로 설정한다. 부착물을 단 뒤에 호출
	void SetupLensWeapon();
	// 레티클 포스트프로세스에 장착된 조준경의 레티클을 넣는다(없으면 머티리얼 기본값). 부착물을 단 뒤에 호출
	void ApplyScopeReticle();
	// 애님 레이어(총몸 → 총 DA, 넣은 상태면 맨손)를 전신·1인칭 팔 애님에 연결한다. 이전에 연결한 레이어가 다르면 먼저 끊는다
	void LinkWeaponAnimLayers();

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
	// 화면 배율(ViewMagnification)이 총에 맞춘 배율을 부드럽게 따라가게 한다
	void UpdateViewMagnification(float DeltaSeconds);
	void UpdateCameraView(float AimBlend);
	// 카메라 펀치를 되돌리고 화면에 적용한다. 이번 프레임 시야각을 쓰므로 UpdateCameraView 뒤, GetViewTransform을 쓰는 함수 앞에 호출
	void UpdateCameraPunch(float DeltaSeconds);
	// 실제로 그려지는 시점(월드): 카메라 컴포넌트 + 카메라 펀치. 화면 위치를 계산할 때 쓴다
	FTransform GetViewTransform() const;
	// 지금 시야가 평소 시야보다 좁은 비율(1 = 평소, 배율이 높을수록 작다)
	float GetZoomScale() const;
	// 카메라 앞 Distance(cm) 거리의 1cm가 화면에서 몇 "화면 세로 절반"인지. 총은 1인칭 FOV로 그려지므로 그 FOV로 잰다
	float GetScreenPerCm(float Distance) const;
	// 장착된 조준경의 메시 (조준경이 없거나 Socket_Sight(접안렌즈)가 없으면 nullptr)
	const UStaticMeshComponent* GetEquippedOpticMesh() const;
	// 조준경 앞 렌즈 중심(월드): 접안렌즈 광축(Socket_Sight)을 따라 메시 앞 끝까지 간 점. 조준경 메시는 +Y가 앞이다
	static FVector GetScopeObjectiveLocation(const UStaticMeshComponent& OpticMesh);
	// 조준이 끝났을 때의 시야각. 조준경이 있으면 접안렌즈 원이 그 조준경의 실제 시야를 보이는 값, 없으면 AimFOV
	float GetAimFOV() const;
	// 조준이 끝났을 때 총을 그리는 시야각. 조준경이 있으면 접안렌즈 원이 화면 높이 70%가 되는 값, 없으면 AimFOV(세상과 같음)
	float GetAimFirstPersonFOV() const;

	// 반동 (조준선). 이번 프레임에 적용할 몫을 꺼내고 남은 양을 줄인다
	void ApplyRecoil(float DeltaSeconds);
	FRotator ConsumePendingRecoil(float DeltaSeconds);
	FRotator ConsumeRecoilRecovery(float DeltaSeconds);

	// 1인칭 팔 (흔들림·킥·조준 정렬)
	void UpdateWeaponSway(float DeltaSeconds);
	// 시선을 돌리면 조준경 그림자가 늦게 따라오게 한다. 직전 컨트롤 회전을 쓰므로 UpdateWeaponSway보다 먼저 호출
	void UpdateScopeShadow(float DeltaSeconds);
	void UpdateWallBlock(float DeltaSeconds);
	// 벽에 막혀 총이 내려가기 시작했는지. 이 동안은 조준과 질주를 할 수 없다
	bool IsWallBlocked() const { return WallBlockAlpha >= 0.1f; }
	// 바라보는 상호작용 대상을 FocusedInteractable에 두고, 바뀌면 OnInteractFocusChanged
	void UpdateInteractFocus();
	// 카메라 정면 InteractDistance 안에서 처음 맞은 액터의 켜진 상호작용 컴포넌트
	UHuntInteractableComponent* FindInteractable() const;
	// 총 자세 전환(준비 유지 시간, 내린 정도)
	void UpdateStance(float DeltaSeconds);
	// 준비 자세로 바꾸고 유지 시간을 처음부터 센다
	void EnterReadyStance();
	// 내린 채 누른 발사를 총을 다 든 뒤에 쏜다
	void FireAfterRaise();
	// 공중 탄퍼짐 비율
	void UpdateAirSpread(float DeltaSeconds);
	void UpdateWeaponKick(float DeltaSeconds);
	void UpdateFirstPersonArms(float AimBlend);
	// 접안렌즈를 1인칭 FOV로 화면에 투영해 ScopeLensParameters에 넣는다. 팔·총 위치가 정해진 뒤에 호출(조준경이 없으면 조준 정도 0)
	void UpdateScopeLensMask(float AimBlend);
	// 조준경에 보이는 원의 크기·경계(Objective)와 시선을 돌려 밀리는 양(Shadow)을 정한다. Objective의 RG에는 앞 렌즈의 화면 위치를 넣어 부른다
	void ComputeScopeShadow(const FLinearColor& Lens, float EyepieceDistance, FLinearColor& Objective, FLinearColor& Shadow) const;
	// 렌즈 속 복제 총을 앞 렌즈에서 본 모습으로: 앞 렌즈를 눈 위치에, 조준경 축을 레티클 중심 방향에 맞춘다(흔들림·킥이 있어도 가늠쇠가 레티클에 대해 제자리). 팔·총 위치가 정해진 뒤에 호출
	void UpdateLensWeaponView();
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

	// 지금 화면에 보이는 조준경 배율. 휠로 바꾼 배율(AHuntWeapon::GetMagnification)을 따라간다
	float ViewMagnification = 1.f;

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

	// 발사 버튼을 누르고 있는지 / 총을 다 들면 쏠지
	bool bFireHeld = false;
	bool bFireAfterRaise = false;

	// 지금 하는 동작. 동작 중에는 준비 자세를 유지한다
	// shortcut: 복제하지 않는다(다른 플레이어에게 재장전 동작이 안 보임), 멀티 점검 때 탄약과 함께
	EHuntWeaponAction WeaponAction = EHuntWeaponAction::None;
	// 빈 탄창 재장전(탄창 0, 약실 빔)인지. 빈 탄창 재장전 애님은 노리쇠 멈춤 풀기까지 하므로 끝나면 바로 장전한다
	bool bEmptyReload = false;

	// 조준 버튼을 누르고 있는지(볼트 조작이 끝나면 다시 조준할지)
	bool bAimHeld = false;

	// 볼트 조작 중 약실이 열려 있음(OpenBolt ~ ChamberRound). 이 동안 누른 재장전은 무시한다
	bool bBoltOpen = false;
	FTimerHandle FireActionTimer;

	// 쏜 뒤 기다리는 볼트 조작 애님. 타이머가 끝나고 발사키를 떼면 조작을 시작한다
	const FHuntWeaponActionAnims* PendingFireAnims = nullptr;
	FTimerHandle FireActionDelayTimer;

	// 머리를 보간으로 따라가는 카메라 위치(캡슐 기준)
	FVector HeadCameraLocation = FVector::ZeroVector;

	// BP에 정한 팔의 카메라 기준 위치. 조준 정렬은 여기서부터 옮긴다
	FTransform ArmsBaseTransform = FTransform::Identity;

	// 바라보는 상호작용 대상. 매 틱 UpdateInteractFocus가 정한다
	UPROPERTY(Transient)
	TObjectPtr<UHuntInteractableComponent> FocusedInteractable;

	// 카메라 포스트프로세스에 붙인 레티클 머티리얼 인스턴스
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> ScopeReticleInstance;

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

	// 이번 프레임에 조준선에 적용한 반동(되돌린 몫 포함). 조준경 그림자가 직접 돌린 시선에만 반응하게 뺀다
	FRotator AppliedRecoil = FRotator::ZeroRotator;
	// 조준경에 보이는 원이 밀린 정도(X 오른쪽, Y 위, 평소 렌즈 반지름 = 1). 배율별 민감도를 곱하기 전
	FVector2D ScopeShadowShift = FVector2D::ZeroVector;
	FVector2D ScopeShadowShiftVelocity = FVector2D::ZeroVector;

	float DefaultFOV = 90.f;
	// BP 카메라의 First Person Scale(벽 뚫림 방지용). 조준하면 1로 보간한다
	float DefaultFirstPersonScale = 1.f;

	// 아직 조준선에 적용하지 않은 반동과, 사격을 멈추면 되돌릴 반동
	FRotator PendingRecoil = FRotator::ZeroRotator;
	FRotator RecoilToRecover = FRotator::ZeroRotator;
};
