// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NiagaraDataInterfaceExport.h"
#include "Weapon/Data/WeaponTypes.h"
#include "HuntWeapon.generated.h"

class UAnimInstance;
class UChassisAttachmentDefinition;
class UGripAttachmentDefinition;
class UNiagaraComponent;
class UOpticAttachmentDefinition;
class USkeletalMeshComponent;
class UWeaponAttachmentComponent;
class UWeaponDefinition;

// 총 DA에 지금 달린 부착물과 총알을 모두 반영한 최종 수치
struct FHuntWeaponStats
{
	// 한 발에 조준선이 튀는 각도(도)
	float VerticalRecoil = 0.f;
	float HorizontalRecoil = 0.f;

	// 멈춰 서서 지향사격할 때 탄이 퍼지는 각도(도)
	float Spread = 0.f;

	// 조준하는 데 걸리는 시간(초)
	float AimDownSightsTime = 0.f;

	int32 MagazineCapacity = 0;

	// 조준경이 없으면 1배
	FFloatInterval Magnification = FFloatInterval(1.f, 1.f);

	// 맞출 수 있는 영점 거리(m)
	FFloatInterval ZeroDistance;

	// 탄속(m/s)
	float MuzzleSpeed = 0.f;

	bool bSuppressed = false;
};

UCLASS()
class HUNT_API AHuntWeapon : public AActor, public INiagaraParticleCallbackHandler
{
	GENERATED_BODY()

public:
	AHuntWeapon();
	virtual void OnConstruction(const FTransform& Transform) override;

	// 방아쇠를 당김. 단발은 한 발(발사 간격이 안 지났으면 무시), 연발은 StopFire까지 FireInterval마다 쏜다
	void StartFire();
	void StopFire();

	// 연발로 방아쇠를 누르고 있는 중
	bool IsAutoFiring() const;

	// 단발↔연발 전환. 총 DA의 bCanSwitchFireMode가 꺼져 있으면 무시. 연발 사격 중이면 멈춘다
	void ToggleFireMode();

	// 탄창에 남은 탄 수(약실 탄은 빼고)
	int32 GetAmmo() const { return Ammo; }

	// 약실에 탄이 있는지. 없으면 쏘지 않는다
	bool IsChambered() const { return bChambered; }

	// 약실이 비었고 탄창에 탄이 있으면 탄창에서 한 발을 약실로 옮긴다. 이미 장전돼 있으면 그대로
	void ChamberRound();

	// 약실에 쏜 탄피가 남아 있으면 화면에 보이는 총에서 튀어나오게 한다. 없으면 무시
	void EjectCase();

	// 현재 영점 거리(m). 조준경의 [ZeroDistance, MaxZeroDistance] 안으로 잘라 쓰므로 조준경이 바뀌어도 범위 안이다. 조준경이 없으면 기계식 조준 기본값
	float GetZeroDistance() const;

	// 영점을 Steps × 100m 바꾼다(조준경 범위 안에서). 조준경이 없으면 무시
	void AdjustZero(int32 Steps);

	// 플레이어가 맞춘 배율(조준경 MagnificationSteps 중 하나). 조준경이 없으면 1
	float GetMagnification() const;

	// 배율을 조준경 MagnificationSteps에서 Steps칸 옮긴다(목록 끝에서 멈춤). 조준경이 없거나 고정 배율이면 그대로
	void AdjustMagnification(int32 Steps);
	// 영점·배율을 조준경의 시작 값으로 되돌린다(조준경을 바꿨을 때)
	void ResetScopeSettings() { ZeroDistance = 0.f; MagnificationStep = 0; }

	// 장착된 탄창 DA(UMagazineAttachmentDefinition)의 탄 수. 탄창이 없거나 탄창 클래스가 아니면 0
	int32 GetMagazineCapacity() const;

	// 탄창을 가득 채운다(예비 탄약은 무한). 약실 탄은 그대로라 탄이 남은 채 재장전하면 탄창 + 1발이 된다
	void Refill() { Ammo = GetMagazineCapacity(); }

	// 전신 손에 붙은 총만 부른다: 재장전 중 총에서 빠진 탄창이 전신 왼손을 따라가게 한다
	void AttachLooseMagazineToHand();

	// 이 총의 총구 끝에 화염·연기를 한 번 낸다. 화면에 보이는 총에서 부른다
	void PlayMuzzleFlash() const;

	// 이 총의 배출구에서 탄피가 한 개 튀어나온다. 화면에 보이는 총에서 부른다
	void PlayCaseEject();

	// 탄피 이펙트가 땅에 처음 닿을 때 부른다. 떨어진 자리의 바닥 재질에 맞는 소리를 낸다. Data의 Velocity는 부딪히기 직전 속도
	virtual void ReceiveParticleData_Implementation(const TArray<FBasicParticleData>& Data, UNiagaraSystem* NiagaraSystem, const FVector& SimulationPositionOffset) override;

	USkeletalMeshComponent* GetMesh() const { return Mesh; }
	USkeletalMeshComponent* GetSling() const { return Sling; }
	UWeaponAttachmentComponent* GetAttachments() const { return Attachments; }

	// 지금 구성의 최종 수치. 총을 비교하는 화면(작업대)이 쓴다
	FHuntWeaponStats GetStats() const;

	// 총몸 슬롯에 달린 총몸 (없으면 nullptr)
	const UChassisAttachmentDefinition* GetChassis() const;

	// 손잡이 슬롯에 달린 손잡이 부착물 (없거나 손잡이가 아니면 nullptr)
	const UGripAttachmentDefinition* GetGrip() const;

	// 장착된 조준경 DA (없으면 nullptr)
	const UOpticAttachmentDefinition* GetOptic() const;

	// 지금 구성에 맞는 동작 애님(예: &FHuntWeaponActionAnimSet::ReloadAnims). 총몸 DA → 총 DA 목록에서
	// RequiredTags가 총 태그에 모두 있고 그 동작 칸이 비어 있지 않은 첫 항목. 없으면 빈 묶음. 돌려준 참조는 DA 안이라 계속 유효하다
	const FHuntWeaponActionAnims& GetActionAnims(FHuntWeaponActionAnims FHuntWeaponActionAnimSet::* Action) const;

	// 이 총을 들 때 쓸 애님 레이어. 총몸 DA에 있으면 그것, 없으면 총 DA
	TSubclassOf<UAnimInstance> GetThirdPersonAnimLayers() const;
	TSubclassOf<UAnimInstance> GetFirstPersonAnimLayers() const;

	// 왼손이 잡을 위치(월드). 지향사격 소켓 → 대기 소켓(RelaxedAlpha) → 조준 소켓(AimAlpha) 순서로 섞는다. 대기·조준 소켓이 없으면 지향사격 소켓
	FVector GetLeftHandGripLocation(float AimAlpha, float RelaxedAlpha) const;

	// 손잡이 부착물에 왼손 소켓이 있으면 그 회전(월드, 왼손 hand_l 방향). 위치와 같은 순서로 섞는다. 없으면 false (애니메이션의 손 방향 그대로)
	bool GetLeftHandGripRotation(float AimAlpha, float RelaxedAlpha, FQuat& OutRotation) const;

	// 1인칭 왼손목이 갈 위치(월드). 총에 1인칭 왼손 소켓이 없으면 false (그립 포즈 그대로 둔다)
	bool GetFirstPersonLeftHandGripLocation(FVector& OutLocation) const;

	// 1인칭 왼손(hand_l) 방향(월드). 1인칭 왼손 소켓에 회전을 넣은 총·부품만 true (없으면 그립 포즈 애니메이션의 손 방향)
	bool GetFirstPersonLeftHandGripRotation(FQuat& OutRotation) const;

	// 오른손이 쥐는 지점(Socket_Grip)의 총 메시 공간 위치(권총 손잡이 → 틀 부품 → 총 순서). 손 기준점에 이 지점이 오도록 총을 붙인다. 소켓이 없으면 원점. 부착물을 단 뒤에 읽는다
	FVector GetRightHandGripOffset() const;

	// 3인칭 오른손목(hand_r)이 갈 곳(월드). 권총 손잡이 → 틀 부품 → 총 순서로 Socket_RightHand를 찾는다. 없으면 false (애니메이션의 손 그대로)
	bool GetRightHandGripTransform(FTransform& OutTransform) const;

	// 대기 자세의 3인칭 오른손목(hand_r) 자리(총 메시 공간). 권총 손잡이 → 틀 부품 → 총 순서로 Socket_RightHand_Relaxed를 찾는다. 없으면 false
	// 있으면 대기 동안 대기 애니메이션 손이 총을 쥐고(오른손 IK·방아쇠 손가락 끔) 총이 이 자리 기준으로 손에 붙는다
	bool GetRightHandRelaxedTransform(FTransform& OutTransform) const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<UWeaponDefinition> Definition;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	// 멜빵끈. 총 메시 공간에서 끈 애님을 재생한다
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<USkeletalMeshComponent> Sling;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<UWeaponAttachmentComponent> Attachments;

private:
	// 지향사격 왼손 소켓 (총 메시마다 추가)
	static inline const FName LeftHandSocketName = FName(TEXT("Socket_LeftHand"));
	// 조준 자세 애니메이션의 자연 그립 위치. 총에 없으면 지향사격 소켓을 그대로 쓴다
	static inline const FName LeftHandADSSocketName = FName(TEXT("Socket_LeftHand_ADS"));
	// 대기 자세(Relaxed)에서 왼손이 갈 곳. 없으면 지향사격 소켓을 쓴다(손잡이처럼 대기 손이 따로 필요한 부착물만 둔다)
	static inline const FName LeftHandRelaxedSocketName = FName(TEXT("Socket_LeftHand_Relaxed"));
	// 1인칭 그립 포즈의 왼손목(hand_l) 위치. 지향사격·조준 그립 포즈가 총 기준 같은 곳을 잡으므로 하나만 둔다
	static inline const FName FirstPersonLeftHandSocketName = FName(TEXT("Socket_LeftHand_FP"));

	// 이 왼손 소켓이 있는 메시: 손잡이 → 틀 부품(핸드가드) → 총 순서
	const USceneComponent* GetLeftHandSocketComponent(FName SocketName) const;
	// FindSocketComponent 순서로 찾은, 이 소켓이 실제로 있는 메시 (어디에도 없으면 nullptr)
	const USceneComponent* FindExistingSocket(EHuntAttachmentSlot Slot, FName SocketName) const;
	// 총 자세가 정해질 때마다: 탄창이 총에서 빠져 있는 만큼, 총 기준 자리에서 왼손이 본 총(ik_hand_l) 기준 자리로 옮긴다
	// 위·아래를 보면 총은 시선을, 허리로 간 왼손은 몸을 따라가서 둘이 벌어진다(CR_HuntActionAim). 정면에서는 두 자리가 같다
	void UpdateLooseMagazine();
	// 탄창이 총에서 빠져 손을 따라갈 정도(0 = 총에 끼움, 1 = 손). MagazineBoneIndex = 총 메시의 탄창 뼈
	float GetLooseMagazineAlpha(const USkeletalMeshComponent& Body, int32 MagazineBoneIndex) const;
	// 총구에서 영점 방향(GetAimDirection)으로, 현재 탄퍼짐 안에서 발사체를 쏜다
	void Shoot();
	// 총구에서 영점 겨눔점(GetZeroPoint)을 향하는 방향. 탄이 영점 거리에서 조준선을 지난다
	FVector GetAimDirection(const APawn* OwnerPawn, const FVector& MuzzleLocation) const;
	// 시선 위 영점 거리(GetZeroDistance) 지점을 그 거리까지의 낙차만큼 올린 점
	FVector GetZeroPoint(const FVector& ViewLocation, const FVector& ViewDirection, const FVector& MuzzleLocation) const;
	// 총구 끝(부착물 끝 → 핸드가드 총열 끝 → 총 메시 총구 뼈). 이 메시의 OutSocketName 자리다
	const USceneComponent* FindMuzzle(FName& OutSocketName) const;
	// 탄이 생겨날 위치. 벽에 붙어 총구가 벽 너머에 있으면 카메라와 총구 사이의 벽 앞으로 당긴다
	FVector GetSpawnLocation(const APawn* OwnerPawn) const;
	// 플레이어는 실제 카메라 위치·방향, 컨트롤러가 없으면 폰의 눈 위치
	static void GetOwnerViewPoint(const APawn* OwnerPawn, FVector& OutLocation, FRotator& OutRotation);
	void SpawnProjectile(const FVector& Location, const FRotator& Rotation);
	void PlayFireSound(const FVector& Location);
	void PlayDryFireSound();
	// 총구 화염·탄피 이펙트의 방향(이펙트의 +X = 총열). 소켓마다 축이 달라 총 메시에서 읽는다(총열 = +Y)
	FRotator GetEffectRotation() const;
	// 이펙트를 총과 같은 방식으로 그려 1인칭·조준 중에도 총구·배출구와 크기·위치를 맞춘다. 풀에서 다시 쓰는 컴포넌트라 켜기 전에 매번 부른다
	void MatchEffectRendering(UNiagaraComponent& Effect) const;
	// 화면에 보이는 총. 1인칭 총이 숨겨져 있으면(3인칭 테스트 BP) 전신 총
	AHuntWeapon* GetVisibleWeapon();
	// 소유 캐릭터의 조준선 반동(첫 발·지향사격 배율 적용), 총 킥, 카메라 펀치
	void ApplyRecoilToOwner();

	// shortcut: 복제하지 않는다(1인칭 총만 쏘고 센다), 멀티 점검 때 발사와 함께 서버 기준으로
	int32 Ammo = 0;
	bool bChambered = false;
	// 쏜 뒤 아직 빼지 않은 탄피가 약실에 있다
	bool bHasSpentCase = false;
	// 플레이어가 맞춘 영점(m). 0이면 조준경의 시작 영점. 읽을 때는 GetZeroDistance로 조준경 범위에 맞춘다
	float ZeroDistance = 0.f;
	// 플레이어가 맞춘 배율 칸(조준경 MagnificationSteps의 순번). 0 = 최소 배율. 조준경을 바꾸면 영점과 함께 처음으로(ResetScopeSettings)
	int32 MagnificationStep = 0;

	double LastFireTime = -1.0e9;
	FTimerHandle AutoFireTimer;
	bool bFirstShot = true;
	// true면 DA의 시작 발사 모드와 반대 모드로 쏜다
	bool bFireModeSwitched = false;
};
