// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/HuntWeapon.h"
#include "Animation/HuntAnimInstance.h"
#include "Character/HuntCharacter.h"
#include "Character/Component/HuntWeaponActionComponent.h"
#include "Character/Component/HuntWeaponEquipComponent.h"
#include "Character/Component/HuntWeaponMotionComponent.h"
#include "Weapon/Attachment/Data/ChassisAttachmentDefinition.h"
#include "Weapon/Attachment/Data/GripAttachmentDefinition.h"
#include "Weapon/Attachment/Data/MagazineAttachmentDefinition.h"
#include "Weapon/Attachment/Data/OpticAttachmentDefinition.h"
#include "Weapon/Data/AmmoDefinition.h"
#include "Weapon/HuntProjectile.h"
#include "Weapon/Attachment/WeaponAttachmentComponent.h"
#include "Weapon/Data/WeaponDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

AHuntWeapon::AHuntWeapon()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetRootComponent(Mesh);

	Sling = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Sling"));
	Sling->SetupAttachment(Mesh);
	Sling->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Attachments = CreateDefaultSubobject<UWeaponAttachmentComponent>(TEXT("Attachments"));
}

void AHuntWeapon::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// 레벨 배치·BP·스폰 모두 Definition의 메시를 따르도록 여기서 설정
	Mesh->SetSkeletalMesh(Definition ? Definition->Mesh : nullptr);
	Sling->SetSkeletalMesh(Definition ? Definition->SlingMesh : nullptr);
}

const UChassisAttachmentDefinition* AHuntWeapon::GetChassis() const
{
	return Cast<UChassisAttachmentDefinition>(Attachments->GetEquippedAttachment(EHuntAttachmentSlot::Chassis));
}

const UGripAttachmentDefinition* AHuntWeapon::GetGrip() const
{
	return Cast<UGripAttachmentDefinition>(Attachments->GetEquippedAttachment(EHuntAttachmentSlot::Underbarrel));
}

const FHuntWeaponActionAnims& AHuntWeapon::GetActionAnims(FHuntWeaponActionAnims FHuntWeaponActionAnimSet::* Action) const
{
	static const FHuntWeaponActionAnims NoAnims;
	const FGameplayTagContainer WeaponTags = Attachments->GetWeaponTags();
	const UChassisAttachmentDefinition* Chassis = GetChassis();
	const TArray<FHuntWeaponActionAnimSet>* SetLists[] = { Chassis ? &Chassis->ActionAnimSets : nullptr, &Definition->ActionAnimSets };
	for (const TArray<FHuntWeaponActionAnimSet>* Sets : SetLists)
	{
		if (!Sets)
		{
			continue;
		}
		for (const FHuntWeaponActionAnimSet& Set : *Sets)
		{
			const FHuntWeaponActionAnims& Anims = Set.*Action;
			const bool bHasAnim = Anims.FirstPerson || Anims.ThirdPerson || Anims.Weapon || Anims.BodyWeapon;
			if (bHasAnim && WeaponTags.HasAll(Set.RequiredTags))
			{
				return Anims;
			}
		}
	}
	return NoAnims;
}

TSubclassOf<UAnimInstance> AHuntWeapon::GetThirdPersonAnimLayers() const
{
	const UChassisAttachmentDefinition* Chassis = GetChassis();
	if (Chassis && Chassis->ThirdPersonAnimLayers)
	{
		return Chassis->ThirdPersonAnimLayers;
	}
	return Definition ? Definition->ThirdPersonAnimLayers : nullptr;
}

TSubclassOf<UAnimInstance> AHuntWeapon::GetFirstPersonAnimLayers() const
{
	const UChassisAttachmentDefinition* Chassis = GetChassis();
	if (Chassis && Chassis->FirstPersonAnimLayers)
	{
		return Chassis->FirstPersonAnimLayers;
	}
	return Definition ? Definition->FirstPersonAnimLayers : nullptr;
}

FVector AHuntWeapon::GetLeftHandGripLocation(float AimAlpha, float RelaxedAlpha) const
{
	const FVector HipGrip = GetLeftHandSocketComponent(LeftHandSocketName)->GetSocketLocation(LeftHandSocketName);
	const USceneComponent* RelaxedComponent = GetLeftHandSocketComponent(LeftHandRelaxedSocketName);
	const FVector RelaxedGrip = RelaxedComponent->DoesSocketExist(LeftHandRelaxedSocketName) ? RelaxedComponent->GetSocketLocation(LeftHandRelaxedSocketName) : HipGrip;
	const USceneComponent* ADSComponent = GetLeftHandSocketComponent(LeftHandADSSocketName);
	const FVector ADSGrip = ADSComponent->DoesSocketExist(LeftHandADSSocketName) ? ADSComponent->GetSocketLocation(LeftHandADSSocketName) : HipGrip;
	return FMath::Lerp(FMath::Lerp(HipGrip, RelaxedGrip, RelaxedAlpha), ADSGrip, AimAlpha);
}

bool AHuntWeapon::GetLeftHandGripRotation(float AimAlpha, float RelaxedAlpha, FQuat& OutRotation) const
{
	const UStaticMeshComponent* Grip = Attachments->FindAttachmentSocketMesh(EHuntAttachmentSlot::Underbarrel, LeftHandSocketName);
	if (!Grip)
	{
		return false;
	}
	const FQuat HipRotation = Grip->GetSocketQuaternion(LeftHandSocketName);
	const FQuat RelaxedRotation = Grip->DoesSocketExist(LeftHandRelaxedSocketName) ? Grip->GetSocketQuaternion(LeftHandRelaxedSocketName) : HipRotation;
	const FQuat ADSRotation = Grip->DoesSocketExist(LeftHandADSSocketName) ? Grip->GetSocketQuaternion(LeftHandADSSocketName) : HipRotation;
	OutRotation = FQuat::Slerp(FQuat::Slerp(HipRotation, RelaxedRotation, RelaxedAlpha), ADSRotation, AimAlpha);
	return true;
}

bool AHuntWeapon::GetFirstPersonLeftHandGripLocation(FVector& OutLocation) const
{
	const USceneComponent* SocketComponent = FindExistingSocket(EHuntAttachmentSlot::Underbarrel, FirstPersonLeftHandSocketName);
	if (!SocketComponent)
	{
		return false;
	}
	OutLocation = SocketComponent->GetSocketLocation(FirstPersonLeftHandSocketName);
	return true;
}

bool AHuntWeapon::GetFirstPersonLeftHandGripRotation(FQuat& OutRotation) const
{
	const USceneComponent* SocketComponent = FindExistingSocket(EHuntAttachmentSlot::Underbarrel, FirstPersonLeftHandSocketName);
	if (!SocketComponent)
	{
		return false;
	}
	// 소켓 자체 회전: 스켈레탈은 붙은 뼈 기준(뼈 축이 메시와 달라도 0이면 0), 스태틱은 메시 기준(뼈 기준 공간이 없다)
	const ERelativeTransformSpace OwnSpace = SocketComponent->IsA<USkeletalMeshComponent>() ? RTS_ParentBoneSpace : RTS_Component;
	if (SocketComponent->GetSocketTransform(FirstPersonLeftHandSocketName, OwnSpace).GetRotation().IsIdentity())
	{
		return false;
	}
	OutRotation = SocketComponent->GetSocketQuaternion(FirstPersonLeftHandSocketName);
	return true;
}

const USceneComponent* AHuntWeapon::GetLeftHandSocketComponent(FName SocketName) const
{
	// 손잡이 → 틀 부품(핸드가드) → 총 순서로 이 소켓이 있는 메시를 쓴다
	return Attachments->FindSocketComponent(EHuntAttachmentSlot::Underbarrel, SocketName);
}

const USceneComponent* AHuntWeapon::FindExistingSocket(EHuntAttachmentSlot Slot, FName SocketName) const
{
	const USceneComponent* SocketComponent = Attachments->FindSocketComponent(Slot, SocketName);
	return SocketComponent->DoesSocketExist(SocketName) ? SocketComponent : nullptr;
}

FVector AHuntWeapon::GetRightHandGripOffset() const
{
	// 오른손이 권총 손잡이를 쥐는 지점. 모든 총에 같은 규칙(손잡이가 몸통과 만나는 바로 아래, 앞뒤 가운데)으로 둔다
	static const FName RightHandGripSocketName(TEXT("Socket_Grip"));

	// 권총 손잡이 → 틀 부품(총몸 등) → 총 순서(손잡이가 몸통과 한 덩어리인 총은 몸통 소켓)
	const USceneComponent* SocketComponent = FindExistingSocket(EHuntAttachmentSlot::PistolGrip, RightHandGripSocketName);
	return SocketComponent
		? Mesh->GetComponentTransform().InverseTransformPosition(SocketComponent->GetSocketLocation(RightHandGripSocketName))
		: FVector::ZeroVector;
}

bool AHuntWeapon::GetRightHandGripTransform(FTransform& OutTransform) const
{
	// 3인칭 오른손목(hand_r) 위치·방향. 권총 손잡이처럼 애니메이션 손이 그대로 맞는 총은 두지 않는다
	static const FName RightHandSocketName(TEXT("Socket_RightHand"));

	const USceneComponent* SocketComponent = FindExistingSocket(EHuntAttachmentSlot::PistolGrip, RightHandSocketName);
	if (!SocketComponent)
	{
		return false;
	}
	OutTransform = SocketComponent->GetSocketTransform(RightHandSocketName);
	return true;
}

bool AHuntWeapon::GetRightHandRelaxedTransform(FTransform& OutTransform) const
{
	// 대기 자세에서 오른손목(hand_r)이 총을 쥐는 자리. 대기 애니메이션 손이 총을 직접 쥐는 계열(일반 개머리판)만 둔다
	static const FName RightHandRelaxedSocketName(TEXT("Socket_RightHand_Relaxed"));

	const USceneComponent* SocketComponent = FindExistingSocket(EHuntAttachmentSlot::PistolGrip, RightHandRelaxedSocketName);
	if (!SocketComponent)
	{
		return false;
	}
	OutTransform = SocketComponent->GetSocketTransform(RightHandRelaxedSocketName).GetRelativeTransform(Mesh->GetComponentTransform());
	return true;
}

void AHuntWeapon::StartFire()
{
	if (!Definition)
	{
		return;
	}
	if (!bChambered)
	{
		PlayDryFireSound();
		return;
	}
	bFirstShot = true;

	const double Remaining = LastFireTime + Definition->FireInterval - GetWorld()->GetTimeSeconds();
	if ((Definition->FireMode == EHuntFireMode::Single) != bFireModeSwitched)
	{
		if (Remaining <= 0.0)
		{
			Shoot();
		}
		return;
	}

	// 연발: 발사 간격이 남았으면 그만큼 기다렸다가 첫 발
	if (Remaining <= 0.0)
	{
		Shoot();
		GetWorldTimerManager().SetTimer(AutoFireTimer, this, &AHuntWeapon::Shoot, Definition->FireInterval, true);
	}
	else
	{
		GetWorldTimerManager().SetTimer(AutoFireTimer, this, &AHuntWeapon::Shoot, Definition->FireInterval, true, Remaining);
	}
}

void AHuntWeapon::StopFire()
{
	GetWorldTimerManager().ClearTimer(AutoFireTimer);
}

bool AHuntWeapon::IsAutoFiring() const
{
	return GetWorldTimerManager().IsTimerActive(AutoFireTimer);
}

void AHuntWeapon::ToggleFireMode()
{
	if (!Definition || !Definition->bCanSwitchFireMode)
	{
		return;
	}
	StopFire();
	bFireModeSwitched = !bFireModeSwitched;
}

int32 AHuntWeapon::GetMagazineCapacity() const
{
	const UMagazineAttachmentDefinition* Magazine = Cast<UMagazineAttachmentDefinition>(Attachments->GetEquippedAttachment(EHuntAttachmentSlot::Magazine));
	return Magazine ? Magazine->Capacity : 0;
}

void AHuntWeapon::AttachLooseMagazineToHand()
{
	// 총 메시는 붙은 전신 다음에 갱신되므로, 이때 전신 손과 총 자세가 모두 이번 프레임 값이다
	Mesh->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &AHuntWeapon::UpdateLooseMagazine));
}

void AHuntWeapon::UpdateLooseMagazine()
{
	// 전신 왼손이 본 총 뼈 자리. CR_HuntActionAim이 총 동작 중 ik_hand_gun 기준으로 써 둔다
	static const FName LeftHandGunBoneName(TEXT("ik_hand_l"));

	UStaticMeshComponent* Magazine = Attachments->GetAttachmentMesh(EHuntAttachmentSlot::Magazine);
	const USkeletalMeshComponent* Body = Cast<USkeletalMeshComponent>(Mesh->GetAttachParent());
	if (!Magazine || Magazine->GetAttachParent() != Mesh || !Body)
	{
		return;
	}
	const FName MagazineSocket = Magazine->GetAttachSocketName();
	const int32 BoneIndex = Mesh->GetBoneIndex(Mesh->GetSocketBoneName(MagazineSocket));
	const FTransform Socket = Mesh->GetSocketTransform(MagazineSocket);
	// 허리에서 탄창을 숨기는 동안은 뼈 크기가 0이라 자리를 되돌려 계산할 수 없고, 보이지도 않는다
	if (BoneIndex == INDEX_NONE || Socket.GetScale3D().IsNearlyZero())
	{
		return;
	}
	const FTransform Rest(FVector(0.f, Attachments->GetEquippedAttachment(EHuntAttachmentSlot::Magazine)->MountOffset, 0.f));
	FTransform Relative = Rest;
	const float LooseAlpha = GetLooseMagazineAlpha(*Body, BoneIndex);
	if (LooseAlpha > 0.f)
	{
		const FTransform Gun = Body->GetSocketTransform(Mesh->GetAttachSocketName());
		const FTransform HandGun = Body->GetSocketTransform(LeftHandGunBoneName);
		const FTransform InHand = (Rest * Socket).GetRelativeTransform(Gun) * HandGun;
		Relative.Blend(Rest, InHand.GetRelativeTransform(Socket), LooseAlpha);
	}
	Magazine->SetRelativeTransform(Relative);
}

float AHuntWeapon::GetLooseMagazineAlpha(const USkeletalMeshComponent& Body, int32 MagazineBoneIndex) const
{
	// 탄창 뼈가 끼운 자리에서 이만큼(cm) 움직이면 손을 완전히 따라간다. 이 거리까지는 손이 총 옆이라 두 자리가 거의 같다
	constexpr float LooseDistance = 3.f;

	// 총 동작이 없을 때는 컨트롤 릭이 꺼져 왼손 뼈 값이 옛것이다
	const UHuntAnimInstance* BodyAnim = Cast<UHuntAnimInstance>(Body.GetAnimInstance());
	if (!BodyAnim || BodyAnim->GetActionSlotWeight() <= 0.f)
	{
		return 0.f;
	}
	const FVector Seated = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().GetRefBonePose()[MagazineBoneIndex].GetLocation();
	const FVector Current = Mesh->GetSocketTransform(Mesh->GetBoneName(MagazineBoneIndex), RTS_ParentBoneSpace).GetLocation();
	return FMath::Min(FVector::Dist(Seated, Current) / LooseDistance, 1.f);
}

void AHuntWeapon::ChamberRound()
{
	if (!bChambered && Ammo > 0)
	{
		--Ammo;
		bChambered = true;
	}
}

void AHuntWeapon::EjectCase()
{
	if (bHasSpentCase)
	{
		bHasSpentCase = false;
		GetVisibleWeapon()->PlayCaseEject();
	}
}

void AHuntWeapon::Shoot()
{
	const APawn* OwnerPawn = GetInstigator();
	const UAmmoDefinition* AmmoType = Attachments->GetAmmoType();
	if (!AmmoType || !AmmoType->ProjectileClass || !OwnerPawn)
	{
		return;
	}
	if (!bChambered)
	{
		StopFire();
		PlayDryFireSound();
		return;
	}
	bChambered = false;
	bHasSpentCase = true;
	LastFireTime = GetWorld()->GetTimeSeconds();

	const FVector SpawnLocation = GetSpawnLocation(OwnerPawn);
	AHuntCharacter* Character = Cast<AHuntCharacter>(GetInstigator());
	const float SpreadRad = FMath::DegreesToRadians(Character ? Character->GetCurrentSpread() : 0.f);
	const FVector Direction = FMath::VRandCone(GetAimDirection(OwnerPawn, SpawnLocation), SpreadRad);
	SpawnProjectile(SpawnLocation, Direction.Rotation());
	PlayFireSound(SpawnLocation);

	GetVisibleWeapon()->PlayMuzzleFlash();
	// 1인칭 총의 화염은 렌즈 원 안에서 잘리므로, 조준경으로 볼 때는 렌즈 속 총의 총구에서도 낸다
	if (Character && !IsHidden() && GetOptic() && Character->GetAimBlend() > 0.f)
	{
		Character->GetWeaponEquip()->GetLensWeapon()->PlayMuzzleFlash();
	}

	// 탄은 반동 전 조준점으로 나가고, 다음 발부터 올라간 조준선을 따른다
	ApplyRecoilToOwner();
	bFirstShot = false;

	if (Character)
	{
		Character->GetWeaponAction()->PlayFireActionAnims(GetActionAnims(Ammo > 0 ? &FHuntWeaponActionAnimSet::FireAnims : &FHuntWeaponActionAnimSet::FireEmptyAnims));
	}
}

FVector AHuntWeapon::GetAimDirection(const APawn* OwnerPawn, const FVector& MuzzleLocation) const
{
	FVector ViewLocation;
	FRotator ViewRotation;
	GetOwnerViewPoint(OwnerPawn, ViewLocation, ViewRotation);

	const FVector ViewDirection = ViewRotation.Vector();
	const FVector AimDirection = (GetZeroPoint(ViewLocation, ViewDirection, MuzzleLocation) - MuzzleLocation).GetSafeNormal();

	// 벽에 막혀 총을 내린 만큼 크로스헤어 대신 총구가 향한 방향으로 쏜다
	// 모든 총 메시는 총열이 +Y(AR4·M4·BoltRifle 공통 규칙). 축이 다른 총이 생기면 총구 소켓 방향으로 바꾼다
	const AHuntCharacter* Character = Cast<AHuntCharacter>(OwnerPawn);
	const float WallBlockAlpha = Character ? Character->GetWallBlockAlpha() : 0.f;
	return FMath::Lerp(AimDirection, Mesh->GetRightVector(), WallBlockAlpha).GetSafeNormal();
}

const UOpticAttachmentDefinition* AHuntWeapon::GetOptic() const
{
	return Cast<UOpticAttachmentDefinition>(Attachments->GetEquippedAttachment(EHuntAttachmentSlot::Optic));
}

FHuntWeaponStats AHuntWeapon::GetStats() const
{
	const FHuntAttachmentStats Multipliers = Attachments->ComputeFinalStats();
	FHuntWeaponStats Stats;
	Stats.VerticalRecoil = Definition->VerticalRecoil * Multipliers.VerticalRecoil;
	Stats.HorizontalRecoil = Definition->HorizontalRecoil * Multipliers.HorizontalRecoil;
	Stats.Spread = Definition->HipSpread * Multipliers.Spread;
	Stats.AimDownSightsTime = Definition->AimDownSightsTime * Multipliers.AimDownSightsTime;
	Stats.MagazineCapacity = GetMagazineCapacity();
	Stats.ZeroDistance = FFloatInterval(GetZeroDistance(), GetZeroDistance());
	if (const UOpticAttachmentDefinition* Optic = GetOptic())
	{
		Stats.ZeroDistance = FFloatInterval(Optic->ZeroDistance, Optic->MaxZeroDistance);
		if (!Optic->MagnificationSteps.IsEmpty())
		{
			Stats.Magnification = FFloatInterval(Optic->MagnificationSteps[0], Optic->MagnificationSteps.Last());
		}
	}
	if (const UAmmoDefinition* Ammunition = Attachments->GetAmmoType())
	{
		Stats.MuzzleSpeed = Ammunition->MuzzleSpeed;
	}
	Stats.bSuppressed = Attachments->GetWeaponTags().HasTag(TAG_Weapon_Feature_Suppressed);
	return Stats;
}

float AHuntWeapon::GetZeroDistance() const
{
	// 조준경이 없을 때(기계식 조준)의 영점 거리(m)
	constexpr float IronSightZeroDistance = 100.f;

	const UOpticAttachmentDefinition* Optic = GetOptic();
	return Optic ? FMath::Clamp(ZeroDistance, Optic->ZeroDistance, Optic->MaxZeroDistance) : IronSightZeroDistance;
}

void AHuntWeapon::AdjustZero(int32 Steps)
{
	// 화살표 한 번에 바뀌는 영점 거리(m)
	constexpr float ZeroDistanceStep = 100.f;

	if (const UOpticAttachmentDefinition* Optic = GetOptic())
	{
		ZeroDistance = FMath::Clamp(GetZeroDistance() + Steps * ZeroDistanceStep, Optic->ZeroDistance, Optic->MaxZeroDistance);
	}
}

float AHuntWeapon::GetMagnification() const
{
	const UOpticAttachmentDefinition* Optic = GetOptic();
	if (!Optic || Optic->MagnificationSteps.IsEmpty())
	{
		return 1.f;
	}
	return Optic->MagnificationSteps[FMath::Min(MagnificationStep, Optic->MagnificationSteps.Num() - 1)];
}

void AHuntWeapon::AdjustMagnification(int32 Steps)
{
	if (const UOpticAttachmentDefinition* Optic = GetOptic())
	{
		MagnificationStep = FMath::Clamp(MagnificationStep + Steps, 0, FMath::Max(0, Optic->MagnificationSteps.Num() - 1));
	}
}

FVector AHuntWeapon::GetZeroPoint(const FVector& ViewLocation, const FVector& ViewDirection, const FVector& MuzzleLocation) const
{
	const FVector ZeroPoint = ViewLocation + ViewDirection * GetZeroDistance() * 100.f;

	// 공기 저항이 없으므로 그 거리까지 떨어지는 양 ½·g·t²만큼 (월드 위쪽으로) 올려 겨누면 탄이 영점에서 조준선을 지난다
	// 낙차는 모든 총알이 발사체 BP의 기준값과 같다(AHuntProjectile::InitFromAmmo)
	const UProjectileMovementComponent* Movement = Attachments->GetAmmoType()->ProjectileClass->GetDefaultObject<AHuntProjectile>()->GetProjectileMovement();
	const float Gravity = FMath::Abs(GetWorld()->GetGravityZ() * Movement->ProjectileGravityScale);
	const float FlightTime = FVector::Dist(MuzzleLocation, ZeroPoint) / Movement->InitialSpeed;
	return ZeroPoint + FVector::UpVector * (0.5f * Gravity * FlightTime * FlightTime);
}

const USceneComponent* AHuntWeapon::FindMuzzle(FName& OutSocketName) const
{
	// 모든 총 메시 공통 총구 뼈 이름(AR4·M4·BoltRifle). 뼈 이름이 다른 총이 생기면 WeaponDefinition으로 옮긴다
	static const FName MuzzleBoneName(TEXT("b_gun_muzzleflash"));
	// 총구 부착물 메시의 끝(탄이 나가는 곳). 총 메시의 같은 이름 소켓은 부착물이 붙는 자리라 다르다
	static const FName MuzzleSocketName(TEXT("Socket_Muzzle"));

	// 총구 부착물(소음기 등)에 Socket_Muzzle(부착물 끝)이 있으면 거기서 나간다
	// 없으면 틀 부품(핸드가드 총열 끝)의 Socket_Muzzle, 그것도 없으면 총 메시 총구 뼈
	const USceneComponent* MuzzleComponent = Attachments->FindSocketComponent(EHuntAttachmentSlot::Muzzle, MuzzleSocketName);
	OutSocketName = MuzzleComponent != Mesh ? MuzzleSocketName : MuzzleBoneName;
	return MuzzleComponent;
}

FVector AHuntWeapon::GetSpawnLocation(const APawn* OwnerPawn) const
{
	// 1인칭 총은 줄여 그려 벽 앞에 보여도, 실제 총구(소켓)는 원래 크기 위치라 벽 너머에 있을 수 있다
	FName MuzzleName;
	const FVector MuzzleLocation = FindMuzzle(MuzzleName)->GetSocketLocation(MuzzleName);
	FVector ViewLocation;
	FRotator ViewRotation;
	GetOwnerViewPoint(OwnerPawn, ViewLocation, ViewRotation);

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HuntWeaponMuzzle), false, OwnerPawn);
	if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, MuzzleLocation, ECC_Visibility, Params))
	{
		// 벽 표면에서 살짝 띄워 생기자마자 그 벽에 맞게 한다
		return Hit.ImpactPoint + Hit.ImpactNormal * 2.f;
	}
	return MuzzleLocation;
}

void AHuntWeapon::GetOwnerViewPoint(const APawn* OwnerPawn, FVector& OutLocation, FRotator& OutRotation)
{
	if (const AController* Controller = OwnerPawn->GetController())
	{
		Controller->GetPlayerViewPoint(OutLocation, OutRotation);
		// 화면에는 카메라 펀치가 섞여 있다. 연발의 다음 탄이 펀치를 따라가지 않게 방향은 조준선(컨트롤 회전)을 쓴다
		OutRotation = Controller->GetControlRotation();
	}
	else
	{
		OwnerPawn->GetActorEyesViewPoint(OutLocation, OutRotation);
	}
}

void AHuntWeapon::SpawnProjectile(const FVector& Location, const FRotator& Rotation)
{
	// 발사체는 초기화될 때 InitialSpeed를 한 번만 읽으므로 그 전에 총알 값을 넣는다
	const FTransform Transform(Rotation, Location);
	const UAmmoDefinition* AmmoType = Attachments->GetAmmoType();
	if (AHuntProjectile* Projectile = GetWorld()->SpawnActorDeferred<AHuntProjectile>(AmmoType->ProjectileClass, Transform, this, GetInstigator(), ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Projectile->InitFromAmmo(*AmmoType);
		Projectile->FinishSpawning(Transform);
	}
}

void AHuntWeapon::PlayFireSound(const FVector& Location)
{
	const FGameplayTagContainer WeaponTags = Attachments->GetWeaponTags();
	const FHuntWeaponFireSound* Tagged = Definition->TaggedFireSounds.FindByPredicate([&WeaponTags](const FHuntWeaponFireSound& Entry)
	{
		return Entry.Sound && WeaponTags.HasAll(Entry.RequiredTags);
	});
	if (USoundBase* Sound = Tagged ? Tagged->Sound : Definition->FireSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location);
	}
}

FRotator AHuntWeapon::GetEffectRotation() const
{
	return FRotationMatrix::MakeFromXZ(Mesh->GetRightVector(), Mesh->GetUpVector()).Rotator();
}

void AHuntWeapon::MatchEffectRendering(UNiagaraComponent& Effect) const
{
	Effect.SetFirstPersonPrimitiveType(Mesh->FirstPersonPrimitiveType);
	Effect.SetBoundsScale(Mesh->BoundsScale);
}

void AHuntWeapon::PlayMuzzleFlash() const
{
	const UAttachmentDefinition* Muzzle = Attachments->GetEquippedAttachment(EHuntAttachmentSlot::Muzzle);
	UNiagaraSystem* System = Muzzle && Muzzle->MuzzleFlash ? Muzzle->MuzzleFlash : Definition->MuzzleFlash;
	if (!System)
	{
		return;
	}

	FName MuzzleName;
	const USceneComponent* MuzzleComponent = FindMuzzle(MuzzleName);
	UNiagaraComponent* Flash = UNiagaraFunctionLibrary::SpawnSystemAttached(System, const_cast<USceneComponent*>(MuzzleComponent), MuzzleName,
		MuzzleComponent->GetSocketLocation(MuzzleName), GetEffectRotation(), EAttachLocation::KeepWorldPosition,
		/*bAutoDestroy*/ true, /*bAutoActivate*/ false, ENCPoolMethod::AutoRelease);
	if (!Flash)
	{
		return;
	}

	MatchEffectRendering(*Flash);
	// 렌즈 속 총(MF_ScopeLensMask, Custom Primitive Data 0 = 1)의 화염은 렌즈 원 안에만 보인다
	const TArray<float>& PrimitiveData = Mesh->GetCustomPrimitiveData().Data;
	const float LensCopy = PrimitiveData.IsEmpty() ? 0.f : PrimitiveData[0];
	Flash->SetCustomPrimitiveDataFloat(0, LensCopy);
	// AimBlend: 조준 중 연기를 짧게 끝낸다. LensBlend: 렌즈 속 총만 화염을 키우고 라이트를 끈다. 정도는 이펙트에서 정한다
	static const FName AimBlendName(TEXT("AimBlend"));
	static const FName LensBlendName(TEXT("LensBlend"));
	const AHuntCharacter* Character = Cast<AHuntCharacter>(GetInstigator());
	const float AimBlend = Character ? Character->GetAimBlend() : 0.f;
	Flash->SetVariableFloat(AimBlendName, AimBlend);
	Flash->SetVariableFloat(LensBlendName, LensCopy * AimBlend);
	Flash->Activate(true);
}

void AHuntWeapon::PlayCaseEject()
{
	static const FName CaseEjectSocketName(TEXT("Socket_CaseEject"));
	static const FName CaseMeshName(TEXT("CaseMesh"));
	static const FName EjectVelocityName(TEXT("EjectVelocity"));
	static const FName LandHandlerName(TEXT("LandHandler"));

	UStaticMesh* CaseMesh = Attachments->GetAmmoType()->CaseMesh;
	if (!Definition->CaseEject || !CaseMesh)
	{
		return;
	}
	// 총에 붙이지 않아 나온 뒤에는 총을 따라오지 않는다
	const FRotator Rotation = GetEffectRotation();
	UNiagaraComponent* Case = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Definition->CaseEject, Mesh->GetSocketLocation(CaseEjectSocketName), Rotation,
		FVector::OneVector, /*bAutoDestroy*/ true, /*bAutoActivate*/ false, ENCPoolMethod::AutoRelease);
	if (!Case)
	{
		return;
	}

	MatchEffectRendering(*Case);
	Case->SetVariableStaticMesh(CaseMeshName, CaseMesh);
	Case->SetVariableObject(LandHandlerName, this);
	// 걷거나 뛰는 중이면 몸의 속도를 더해야 탄피가 뒤로 날아가 보이지 않는다
	Case->SetVariableVec3(EjectVelocityName, Definition->CaseEjectVelocity + Rotation.UnrotateVector(GetInstigator()->GetVelocity()));
	Case->Activate(true);

	// 1인칭 방식은 카메라 쪽으로 당겨 그려 바닥의 탄피가 앞에 있는 물체를 뚫고 보인다. 총에서 벗어나면 보통 물체로 그린다
	constexpr float FirstPersonDuration = 0.3f;
	FTimerHandle FirstPersonTimer;
	GetWorldTimerManager().SetTimer(FirstPersonTimer, FTimerDelegate::CreateWeakLambda(Case, [Case]()
	{
		Case->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None);
	}), FirstPersonDuration, false);

	if (Definition->CaseEjectSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Definition->CaseEjectSound, Mesh->GetSocketLocation(CaseEjectSocketName));
	}
}

void AHuntWeapon::ReceiveParticleData_Implementation(const TArray<FBasicParticleData>& Data, UNiagaraSystem* NiagaraSystem, const FVector& SimulationPositionOffset)
{
	// 탄피가 비스듬히 닿아도 바닥을 찾을 만큼의 거리(cm)
	constexpr float SearchDistance = 10.f;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(HuntCaseLand), true);
	Params.bReturnPhysicalMaterial = true;
	const AHuntProjectile* Projectile = Attachments->GetAmmoType()->ProjectileClass->GetDefaultObject<AHuntProjectile>();
	for (const FBasicParticleData& Case : Data)
	{
		const FVector Location = Case.Position + SimulationPositionOffset;
		const FVector Offset = Case.Velocity.GetSafeNormal() * SearchDistance;
		FHitResult Floor;
		GetWorld()->LineTraceSingleByChannel(Floor, Location - Offset, Location + Offset, ECC_Visibility, Params);
		UGameplayStatics::PlaySoundAtLocation(this, Projectile->GetCaseLandSound(UGameplayStatics::GetSurfaceType(Floor)), Location);
	}
}

AHuntWeapon* AHuntWeapon::GetVisibleWeapon()
{
	const AHuntCharacter* Character = Cast<AHuntCharacter>(GetInstigator());
	return IsHidden() && Character ? Character->GetWeaponEquip()->GetBodyWeapon() : this;
}

void AHuntWeapon::PlayDryFireSound()
{
	if (Definition->DryFireSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Definition->DryFireSound, GetActorLocation());
	}
}

void AHuntWeapon::ApplyRecoilToOwner()
{
	AHuntCharacter* Character = Cast<AHuntCharacter>(GetInstigator());
	if (!Character)
	{
		return;
	}

	const float HipMultiplier = FMath::Lerp(Definition->HipFireRecoilMultiplier, 1.f, Character->GetAimBlend());
	const float Multiplier = (bFirstShot ? Definition->FirstShotRecoilMultiplier : 1.f) * HipMultiplier;
	const FHuntAttachmentStats Stats = Attachments->ComputeFinalStats();
	const float HorizontalRecoil = Definition->HorizontalRecoil * Stats.HorizontalRecoil;
	const float Yaw = FMath::FRandRange(-HorizontalRecoil, HorizontalRecoil);
	UHuntWeaponMotionComponent* Motion = Character->GetWeaponMotion();
	Motion->AddRecoil(FRotator(Definition->VerticalRecoil * Stats.VerticalRecoil, Yaw, 0.f) * Multiplier);
	Motion->AddWeaponKick();
	Motion->AddCameraPunch();
}
