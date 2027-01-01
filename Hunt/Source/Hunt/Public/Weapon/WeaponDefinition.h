// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Weapon/Attachment/AttachmentTypes.h"
#include "WeaponDefinition.generated.h"

class UAmmoDefinition;
class UChassisAttachmentDefinition;
class UAnimInstance;
class UNiagaraSystem;
class USkeletalMesh;
class USoundBase;
class UTexture2D;

UENUM(BlueprintType)
enum class EHuntFireMode : uint8
{
	Single,
	Auto
};

// 총 구성에 따른 발사음 하나 (예: Weapon.Feature.Suppressed → 소음기 발사음)
USTRUCT(BlueprintType)
struct FHuntWeaponFireSound
{
	GENERATED_BODY()

	// 총 태그(총 + 부착물)에 모두 있어야 이 소리를 쓴다
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	FGameplayTagContainer RequiredTags;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> Sound;
};

/**
 * 총 본체 데이터. 총 한 종류당 에셋 하나 (DA_AR4 등)
 */
UCLASS()
class HUNT_API UWeaponDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display", meta = (ShowOnlyInnerProperties))
	FHuntDisplayInfo Display;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<USkeletalMesh> Mesh;

	// 총에 늘 달려 있는 멜빵끈. 모양은 총몸의 넣기·꺼내기 끈 애님(ActionAnimSets)이 정한다. 비어 있으면 끈이 없다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<USkeletalMesh> SlingMesh;

	// 틀 부품(총의 틀이 되는 총몸·핸드가드·탄창)을 다는 순서. 하위 부착물이 틀 부품의 태그·소켓을 쓰므로 총몸부터, 나머지보다 먼저 단다
	static constexpr EHuntAttachmentSlot BaseSlotOrder[] = { EHuntAttachmentSlot::Chassis, EHuntAttachmentSlot::Handguard, EHuntAttachmentSlot::Magazine };

	// 틀 부품의 슬롯(위 세 개). 여기 달린 부품의 태그(레일)와 소켓은 다른 부착물이 쓸 수 있다
	// 총 DA의 필수 부품인지(IsRequiredSlot)와는 다르다: 볼트액션 핸드가드는 총몸에 따라 없을 수도 있다
	static bool IsBaseSlot(EHuntAttachmentSlot Slot) { return MakeArrayView(BaseSlotOrder).Contains(Slot); }

	// 그 슬롯의 필수 부품(없으면 nullptr). 필수 부품이 있는 슬롯은 비울 수 없다
	UAttachmentDefinition* GetRequiredPart(EHuntAttachmentSlot Slot) const;
	bool IsRequiredSlot(EHuntAttachmentSlot Slot) const { return GetRequiredPart(Slot) != nullptr; }

	// 출고 상태: 필수 부품(총몸 → 핸드가드 → 탄창) + DefaultAttachments
	FHuntWeaponLoadout MakeDefaultLoadout();

	// 총 바디가 주는 태그(예: Weapon.M4, Weapon.Feature.Rail.Top). 총의 태그 = 이것 + 장착된 부착물의 태그
	UPROPERTY(EditDefaultsOnly, Category = "Attachments")
	FGameplayTagContainer GrantedTags;

	// 필수 부품: 값을 넣으면 그 슬롯은 필수이고 이 부품을 달고 나온다. 선택 부착물보다 먼저 달리고, 바뀌면 선택 부착물을 다시 검사한다
	// 슬롯이 있는지는 소켓이 정한다(총 바디나 틀 부품 메시의 Socket_<슬롯>)
	UPROPERTY(EditDefaultsOnly, Category = "Attachments|Required Parts", meta = (DisplayName = "Chassis"))
	TObjectPtr<UChassisAttachmentDefinition> RequiredChassis;

	UPROPERTY(EditDefaultsOnly, Category = "Attachments|Required Parts", meta = (DisplayName = "Handguard"))
	TObjectPtr<UAttachmentDefinition> RequiredHandguard;

	UPROPERTY(EditDefaultsOnly, Category = "Attachments|Required Parts", meta = (DisplayName = "Magazine"))
	TObjectPtr<UAttachmentDefinition> RequiredMagazine;

	// 총이 생성될 때 추가로 달고 나오는 선택 부착물(조준경·총구·개머리판 등). 필수 부품은 위 Required Parts에 넣는다
	UPROPERTY(EditDefaultsOnly, Category = "Attachments")
	TArray<TObjectPtr<UAttachmentDefinition>> DefaultAttachments;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	// 이 총이 쏠 수 있는 총알(DA_Ammo_*). 첫 항목이 기본이고, 고른 총알은 로드아웃(FHuntWeaponLoadout::Ammo)에 있다. 탄속·반동 배율·발사체는 총알이 정한다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TArray<TObjectPtr<UAmmoDefinition>> AmmoTypes;

	// 시작 발사 모드. 연발은 방아쇠를 누르는 동안 FireInterval마다 쏜다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	EHuntFireMode FireMode = EHuntFireMode::Single;

	// 켜면 발사 모드 전환 키로 단발·연발을 바꿀 수 있다(자동소총만). 볼트액션은 끈다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	bool bCanSwitchFireMode = false;

	// 발사 간격(초). 볼트액션은 FireActionDelay + 볼트 조작 애님 길이가 실제 간격이라 0으로 둔다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "0.0"))
	float FireInterval = 0.5f;

	// 조준(ADS)에 걸리는 시간(초). 짧을수록 조준이 빠르다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "0.01"))
	float AimDownSightsTime = 0.25f;

	// 쏜 뒤 볼트 조작을 시작하기까지 조준을 유지하는 시간(초, Hunt·Tarkov 약 0.5초). 볼트 조작 애님이 있는 총만 쓴다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fire Action", meta = (ClampMin = "0.01"))
	float FireActionDelay = 0.45f;

	// 볼트 조작을 시작하며 조준을 푸는 시간(초, 평소 풀기보다 느리게). 볼트 조작 애님이 있는 총만 쓴다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fire Action", meta = (ClampMin = "0.01"))
	float FireActionAimReleaseTime = 0.4f;

	// 기본 발사음
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<USoundBase> FireSound;

	// 부착물에 따라 바뀌는 발사음. 위에서부터 RequiredTags가 맞는 첫 항목을 쓰고, 없으면 FireSound
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TArray<FHuntWeaponFireSound> TaggedFireSounds;

	// 약실이 비었을 때 방아쇠를 당기면 나는 "딸깍" 소리
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<USoundBase> DryFireSound;

	// 기본 총구 화염·연기(이펙트의 +X = 총구 방향). 총구 부착물 DA에 MuzzleFlash가 있으면 그것을 쓴다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<UNiagaraSystem> MuzzleFlash;

	// 탄피 배출 이펙트(모든 총 공용). 총 메시의 Socket_CaseEject에서 나오고, 탄피 메시는 총알 DA가 정한다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Case Eject")
	TObjectPtr<UNiagaraSystem> CaseEject;

	// 탄피가 튀는 속도(cm/s). 총 기준 X = 앞(총구 쪽), Y = 오른쪽, Z = 위
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Case Eject")
	FVector CaseEjectVelocity = FVector(30.f, 300.f, 110.f);

	// 탄피가 배출구를 치고 나가는 소리. 땅에 떨어지는 소리는 발사체 BP의 CaseLandSounds
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Case Eject")
	TObjectPtr<USoundBase> CaseEjectSound;

	// 한 발에 총(1인칭 팔)이 뒤로 밀리는 거리(cm). 화면에 보이는 반동이고 탄착과는 무관하다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Kick", meta = (ClampMin = "0.0"))
	float KickBack = 3.f;

	// 한 발에 총구가 들리는 각도(도)
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Kick", meta = (ClampMin = "0.0"))
	float KickPitch = 2.f;

	// 한 발에 총이 좌우로 틀어질 수 있는 최대 각도(도). 매 발 이 범위 안에서 무작위
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Kick", meta = (ClampMin = "0.0"))
	float KickYaw = 0.8f;

	// 킥이 제자리로 돌아오는 속도. 낮을수록 연사 중 킥이 더 쌓인다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Kick", meta = (ClampMin = "0.0"))
	float KickRecoverySpeed = 12.f;

	// 완전 조준일 때 킥·카메라 펀치 비율 (지향사격 = 1)
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Kick", meta = (ClampMin = "0.0"))
	float AimKickScale = 0.5f;

	// 카메라 펀치: 한 발에 화면이 위로만(좌우·기울기·시야각은 멀미가 나서 뺐다) 튀었다가 완전히 돌아오는 각도(도). 탄이 나가는 방향은 바뀌지 않는다
	// 조준경 배율이 높으면 그만큼 줄어 화면에서 같은 크기로 보인다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Punch", meta = (ClampMin = "0.0"))
	float PunchPitch = 0.4f;

	// 펀치가 올라갔다가 거의(최고점의 10% 아래로) 돌아올 때까지의 시간(초). 최고점은 이 시간의 30% 지점이다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Punch", meta = (ClampMin = "0.03"))
	float PunchDuration = 0.17f;

	// 한 발에 조준선이 위로 튀는 각도(도)
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Recoil", meta = (ClampMin = "0.0"))
	float VerticalRecoil = 0.6f;

	// 한 발에 좌우로 튈 수 있는 최대 각도(도). 매 발 이 범위 안에서 무작위
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Recoil", meta = (ClampMin = "0.0"))
	float HorizontalRecoil = 0.3f;

	// 방아쇠를 당긴 첫 발의 반동 배율 (단발은 매 발이 첫 발)
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Recoil", meta = (ClampMin = "0.0"))
	float FirstShotRecoilMultiplier = 1.5f;

	// 사격을 멈춘 뒤 원래 조준점으로 돌아오는 비율 (0 = 안 돌아옴, 1 = 전부)
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Recoil", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RecoilRecovery = 0.5f;

	// 한 발의 반동이 조준선에 적용되는 시간(초). 0이면 즉시 튄다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Recoil", meta = (ClampMin = "0.0"))
	float RecoilSmoothTime = 0.08f;

	// 지향사격(허리 사격)일 때 조준선 반동 배율. 완전 조준이면 1
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Recoil", meta = (ClampMin = "0.0"))
	float HipFireRecoilMultiplier = 1.5f;

	// 지향사격으로 멈춰 서 있을 때 탄이 퍼지는 원뿔의 반각(도). 완전 조준이면 0
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Spread", meta = (ClampMin = "0.0"))
	float HipSpread = 1.f;

	// 지향사격으로 최대 속도로 움직일 때의 반각(도). 속도에 따라 HipSpread와 섞는다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Spread", meta = (ClampMin = "0.0"))
	float MovingSpread = 3.f;

	// 공중(점프·낙하)일 때의 반각(도). 땅에서의 탄퍼짐과 보간으로 섞는다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Spread", meta = (ClampMin = "0.0"))
	float AirSpread = 6.f;

	// 크로스헤어 조각. 상하좌우는 탄퍼짐만큼 중앙에서 벌어진다. 비워 둔 조각은 그리지 않는다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Crosshair")
	TObjectPtr<UTexture2D> CrosshairCenter;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Crosshair")
	TObjectPtr<UTexture2D> CrosshairLeft;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Crosshair")
	TObjectPtr<UTexture2D> CrosshairRight;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Crosshair")
	TObjectPtr<UTexture2D> CrosshairTop;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Crosshair")
	TObjectPtr<UTexture2D> CrosshairBottom;

	// 총 계열 애님 레이어(Lyra 아이템 애님 레이어 방식). 장착할 때 전신(3인칭)·1인칭 팔 메시에 연결한다. 비어 있으면 메인 ABP 그대로
	// 같은 계열 총(권총 손잡이 = M4, 일반 개머리판 = BoltRifle)은 같은 레이어 ABP를 쓴다
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Animation")
	TSubclassOf<UAnimInstance> ThirdPersonAnimLayers;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Animation")
	TSubclassOf<UAnimInstance> FirstPersonAnimLayers;

	// 발사·재장전 동작 애님. 총몸 DA의 목록을 먼저 보고, 맞는 항목이 없으면 이 목록(총몸이 없는 총, 총몸과 무관한 동작)
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Animation")
	TArray<FHuntWeaponActionAnimSet> ActionAnimSets;
};
