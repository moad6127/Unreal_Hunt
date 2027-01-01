// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

// 부착물 시스템에서 두 곳 이상이 같이 쓰는 enum·구조체. 한 클래스만 쓰는 타입은 그 클래스 헤더에 둔다

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "NativeGameplayTags.h"
#include "AttachmentTypes.generated.h"

class UAmmoDefinition;
class UAnimSequence;
class UAnimSequenceBase;
class UAttachmentDefinition;
class UTexture2D;
class UWeaponDefinition;

// 부착 슬롯. 게임 전체에 하나의 목록이고, 총마다 쓸 수 있는 슬롯만 켠다. 소켓 이름은 Socket_<슬롯 이름>,
// 종류 태그는 GetAttachmentSlotTag(슬롯을 추가하면 태그도 추가)
UENUM(BlueprintType)
enum class EHuntAttachmentSlot : uint8
{
	Optic,
	Muzzle,
	Underbarrel,
	Magazine,
	// 개머리판만(어느 총이든). 손잡이가 붙은 몸통은 Chassis
	Stock,
	Tactical,
	Handguard,
	// 총몸: 오른손 손잡이·탄창 우물이 있는 몸통(볼트액션의 나무 몸통·섀시, M4의 하부). 손 자세(애님 레이어)와 오른손 기준점을 정한다
	Chassis,
	// 권총 손잡이: 총몸 메시의 Socket_PistolGrip에 붙는다. 기본 손잡이는 총몸 DA(DefaultParts)가 정한다. 손잡이가 몸통과 한 덩어리인 총몸(나무 몸통)은 소켓이 없다
	PistolGrip
};

// 부착물 종류 태그. 장착된 부착물이 총에 자동으로 준다(코드가 쓰는 태그라 네이티브, 데이터 전용 태그는 Config/DefaultGameplayTags.ini)
HUNT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Attachment_Optic);
HUNT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Attachment_Muzzle);
HUNT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Attachment_Underbarrel);
HUNT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Attachment_Magazine);
HUNT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Attachment_Stock);
HUNT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Attachment_Tactical);
HUNT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Attachment_Handguard);
HUNT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Attachment_Chassis);
HUNT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Attachment_PistolGrip);

// 슬롯의 종류 태그
HUNT_API FGameplayTag GetAttachmentSlotTag(EHuntAttachmentSlot Slot);

// 총 한 자루의 개조 상태(원본). 캐릭터가 하나 갖고, 총 액터(1인칭·전신·렌즈 속)는 이대로 조립만 한다(Docs/LoadoutPlan.md)
// 작업대(M3)가 고치고, 맵 이동(M4)·저장(M5) 때 이 값을 넘긴다
USTRUCT(BlueprintType)
struct FHuntWeaponLoadout
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UWeaponDefinition> Weapon;

	// 슬롯별 부착물(필수 부품 포함). 장착 순서는 틀 부품(총몸 → 핸드가드 → 탄창) 다음 나머지를 넣은 순서
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TMap<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>> Attachments;

	// 고른 총알. 비어 있거나 이 총이 못 쏘는 총알이면 총 DA의 기본 총알(AmmoTypes의 첫 항목)을 쓴다
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UAmmoDefinition> Ammo;
};

// 화면에 보여 줄 이름·설명·그림. 총·부착물·총알 DA가 같이 쓴다
USTRUCT(BlueprintType)
struct FHuntDisplayInfo
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	FText Name;

	// 한 줄 설명
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	TObjectPtr<UTexture2D> Icon;
};

// 부착물 스탯 배율. 총(UWeaponDefinition) 값에 곱하고, 장착된 부착물끼리도 곱한다. 1 = 변화 없음
USTRUCT(BlueprintType)
struct FHuntAttachmentStats
{
	GENERATED_BODY()

	// VerticalRecoil, KickBack, KickPitch, 카메라 펀치(PunchPitch)에 곱한다
	UPROPERTY(EditDefaultsOnly, Category = "Stats", meta = (ClampMin = "0.0"))
	float VerticalRecoil = 1.f;

	// HorizontalRecoil, KickYaw에 곱한다
	UPROPERTY(EditDefaultsOnly, Category = "Stats", meta = (ClampMin = "0.0"))
	float HorizontalRecoil = 1.f;

	// HipSpread, MovingSpread, AirSpread에 곱한다
	UPROPERTY(EditDefaultsOnly, Category = "Stats", meta = (ClampMin = "0.0"))
	float Spread = 1.f;

	// AimDownSightsTime에 곱한다(작을수록 조준이 빠름)
	UPROPERTY(EditDefaultsOnly, Category = "Stats", meta = (ClampMin = "0.1"))
	float AimDownSightsTime = 1.f;
};

// 1인칭 왼손 그립 포즈 3개. 손 모양·팔꿈치를 정하고, 손목 위치는 IK가 Socket_LeftHand_FP에 맞춘다
USTRUCT(BlueprintType)
struct FHuntGripPoses
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UAnimSequence> Aim;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UAnimSequence> Relaxed;
};

// 총 동작(발사·재장전·넣기) 한 번에 같이 재생할 애니메이션. 빈 칸은 재생하지 않는다
USTRUCT(BlueprintType)
struct FHuntWeaponActionAnims
{
	GENERATED_BODY()

	// 1인칭 팔(슬롯 DefaultSlot, 볼트 조작은 FireAction). 동작 시간은 이 애니메이션 길이이고, 나머지는 이 길이에 맞춰 재생 속도를 바꾼다
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UAnimSequenceBase> FirstPerson;

	// 전신 상체(슬롯 UpperBody)
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UAnimSequenceBase> ThirdPerson;

	// 1인칭 팔에 붙은 총 메시(노리쇠·탄창 뼈)
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UAnimSequenceBase> Weapon;

	// 전신에 붙은 총 메시. 전신 손 동작(ThirdPerson)에 맞춘 타이밍
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UAnimSequenceBase> BodyWeapon;

	// 1인칭 총에 달린 멜빵끈(총 메시 공간). 넣기·꺼내기만 쓴다. 넣기의 첫 모양이 총을 든 동안 늘어진 모양이다
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UAnimSequenceBase> Sling;

	// 전신 총에 달린 멜빵끈
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UAnimSequenceBase> BodySling;
};

// 총 구성(태그)에 따라 고르는 동작 애님 묶음. 총몸 DA → 총 DA의 ActionAnimSets 순서로 보고,
// 동작마다 RequiredTags가 총 태그에 모두 있고 그 동작 칸이 비어 있지 않은 첫 항목을 쓴다(AHuntWeapon::GetActionAnims).
// 구체적인 항목(예: 수직 손잡이)을 위에, 조건 없는 기본 항목을 맨 아래에 둔다
USTRUCT(BlueprintType)
struct FHuntWeaponActionAnimSet
{
	GENERATED_BODY()

	// 비어 있으면 항상 맞음
	UPROPERTY(EditDefaultsOnly)
	FGameplayTagContainer RequiredTags;

	// 한 발 쏠 때(노리쇠 후퇴 등)
	UPROPERTY(EditDefaultsOnly)
	FHuntWeaponActionAnims FireAnims;

	// 마지막 발을 쏴 탄창이 빌 때(노리쇠가 뒤에 멈춘 채 끝남. 빈 탄창 재장전이 이어서 푼다)
	UPROPERTY(EditDefaultsOnly)
	FHuntWeaponActionAnims FireEmptyAnims;

	// 탄이 남은 채 재장전
	UPROPERTY(EditDefaultsOnly)
	FHuntWeaponActionAnims ReloadAnims;

	// 탄을 다 쓴 뒤 재장전(노리쇠 멈춤 풀기까지)
	UPROPERTY(EditDefaultsOnly)
	FHuntWeaponActionAnims ReloadEmptyAnims;

	// 총을 등에 메기. 대기 자세에서 시작해 맨손(끈 쥔) 자세로 끝난다. 총이 등 소켓에 온 뒤 AN_HolsterSwap 노티파이(1인칭 클립)가 맨손으로 바꾼다. 비어 있으면 동작 없이 바로 멘다
	UPROPERTY(EditDefaultsOnly)
	FHuntWeaponActionAnims HolsterAnims;

	// 멘 총 꺼내기. 맨손 자세에서 시작해 대기 자세로 끝난다
	UPROPERTY(EditDefaultsOnly)
	FHuntWeaponActionAnims DrawAnims;
};
