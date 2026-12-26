// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/HuntCharacter.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Weapon/HuntWeapon.h"
#include "Weapon/Attachment/WeaponAttachmentComponent.h"
#include "Weapon/Attachment/OpticAttachmentDefinition.h"
#include "Weapon/Attachment/ChassisAttachmentDefinition.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Weapon/WeaponDefinition.h"
#include "Interaction/HuntInteractableComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "TimerManager.h"
#include "Engine/Engine.h"

// 카메라 펀치 켜고 끄기·크기 비교용. 화면 흔들림 옵션을 만들면 그 값으로 쓴다
static TAutoConsoleVariable<float> CVarHuntCameraPunch(TEXT("hunt.CameraPunch"), 1.f, TEXT("카메라 펀치 크기 배율(0 = 끔, 1 = 기본)"));

namespace
{
	// 카메라 앞 Distance(cm) 거리의 1cm가 화면에서 몇 "화면 세로 절반"인지. 총은 1인칭 FOV로 그려지므로 그 FOV를 넣는다
	// 엔진 기본 MaintainYFOV: FOV는 카메라 AspectRatio에서의 가로 값이고 세로 시야가 고정이라, 세로 기준이면 PIE 창 비율과 무관하다
	float CmToScreenHalfHeight(float Distance, float FirstPersonFOV, float AspectRatio)
	{
		const float TanHalfVerticalFOV = FMath::Tan(FMath::DegreesToRadians(FirstPersonFOV * 0.5f)) / AspectRatio;
		return 1.f / (Distance * TanHalfVerticalFOV);
	}

	// 애님 레이어: 총몸 DA에 있으면 그것, 없으면 총 DA
	TSubclassOf<UAnimInstance> FindAnimLayers(const AHuntWeapon* Weapon, TSubclassOf<UAnimInstance> UChassisAttachmentDefinition::* ChassisLayers,
		TSubclassOf<UAnimInstance> UWeaponDefinition::* WeaponLayers)
	{
		const UChassisAttachmentDefinition* Chassis = Weapon ? Weapon->GetChassis() : nullptr;
		if (Chassis && Chassis->*ChassisLayers)
		{
			return Chassis->*ChassisLayers;
		}
		const UWeaponDefinition* Definition = Weapon ? Weapon->Definition.Get() : nullptr;
		return Definition ? Definition->*WeaponLayers : nullptr;
	}
}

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
	if (ScopeReticleMaterial)
	{
		ScopeReticleInstance = UMaterialInstanceDynamic::Create(ScopeReticleMaterial, this);
		FirstPersonCamera->PostProcessSettings.AddBlendable(ScopeReticleInstance, 1.f);
	}

	if (DefaultWeapon)
	{
		ApplyLoadout(DefaultWeapon->MakeDefaultLoadout());
	}
}

bool AHuntCharacter::ApplyLoadout(const FHuntWeaponLoadout& NewLoadout)
{
	if (!NewLoadout.Weapon)
	{
		return false;
	}
	// 동작 애님이 DA 안의 애님 주소(PendingFireAnims)를 들고 있고 탄 상태가 중간이라 바꾸지 않는다
	if (WeaponAction != EHuntWeaponAction::None)
	{
		UE_LOG(LogTemp, Warning, TEXT("총 동작(재장전·볼트 조작·넣기·꺼내기) 중이라 로드아웃을 바꾸지 않음"));
		return false;
	}

	const UOpticAttachmentDefinition* PreviousOptic = EquippedWeapon ? EquippedWeapon->GetOptic() : nullptr;
	if (!EquippedWeapon || EquippedWeapon->Definition != NewLoadout.Weapon)
	{
		SpawnWeapons(NewLoadout.Weapon);
	}

	// 1인칭 총이 실제로 단 결과(거부된 것은 빠짐)를 원본으로 적고, 나머지 두 총은 그 결과대로 단다
	EquippedWeapon->GetAttachments()->EquipLoadout(NewLoadout);
	Loadout = EquippedWeapon->GetAttachments()->MakeLoadout();
	BodyWeapon->GetAttachments()->EquipLoadout(Loadout);
	LensWeapon->GetAttachments()->EquipLoadout(Loadout);

	if (EquippedWeapon->GetOptic() != PreviousOptic)
	{
		EquippedWeapon->ResetScopeSettings();
	}
	// 개조는 기지(작업대)에서 하고 예비 탄약은 무한이라 바꿀 때마다 채운다
	EquippedWeapon->Refill();
	EquippedWeapon->ChamberRound();

	// 오른손 기준점(Socket_Grip)이 총몸·권총 손잡이에 있을 수 있어 부품을 단 뒤 손 자리를 맞춘다. 전신 총의 대기 손 자리도 여기서 0으로 돌아간다
	AttachFirstPersonWeapon();
	AttachBodyWeapon();
	SetupLensWeapon();
	ResetSlings();
	ApplyScopeReticle();
	UpdateWeaponVisibility();
	LinkWeaponAnimLayers();
	return true;
}

bool AHuntCharacter::TryEquipAttachment(UAttachmentDefinition* Attachment)
{
	if (!Attachment || !Loadout.Weapon)
	{
		return false;
	}
	const FHuntWeaponLoadout Previous = Loadout;
	FHuntWeaponLoadout NewLoadout = Loadout;
	NewLoadout.Attachments.Add(Attachment->Slot, Attachment);
	if (!ApplyLoadout(NewLoadout))
	{
		return false;
	}
	// 거부되면 그 슬롯의 원래 부착물까지 빠진 상태라 되돌린다
	if (Loadout.Attachments.FindRef(Attachment->Slot) != Attachment)
	{
		ApplyLoadout(Previous);
		return false;
	}
	return true;
}

bool AHuntCharacter::TryRemoveAttachment(EHuntAttachmentSlot Slot)
{
	if (!Loadout.Weapon || Loadout.Weapon->IsRequiredSlot(Slot))
	{
		return false;
	}
	FHuntWeaponLoadout NewLoadout = Loadout;
	NewLoadout.Attachments.Remove(Slot);
	return ApplyLoadout(NewLoadout);
}

void AHuntCharacter::HuntEquip(const FString& AttachmentPath)
{
	UAttachmentDefinition* Attachment = LoadObject<UAttachmentDefinition>(nullptr, *AttachmentPath);
	UE_LOG(LogTemp, Display, TEXT("HuntEquip %s: %s"), *AttachmentPath, !Attachment ? TEXT("에셋 없음") : TryEquipAttachment(Attachment) ? TEXT("장착") : TEXT("거부"));
}

void AHuntCharacter::HuntUnequip(const FString& SlotName)
{
	const int64 SlotValue = StaticEnum<EHuntAttachmentSlot>()->GetValueByNameString(SlotName);
	const bool bRemoved = SlotValue != INDEX_NONE && TryRemoveAttachment(static_cast<EHuntAttachmentSlot>(SlotValue));
	UE_LOG(LogTemp, Display, TEXT("HuntUnequip %s: %s"), *SlotName, bRemoved ? TEXT("뗌") : TEXT("거부(슬롯 이름·필수 슬롯·동작 중 확인)"));
}

void AHuntCharacter::HuntEquipWeapon(const FString& WeaponPath)
{
	UWeaponDefinition* Weapon = LoadObject<UWeaponDefinition>(nullptr, *WeaponPath);
	UE_LOG(LogTemp, Display, TEXT("HuntEquipWeapon %s: %s"), *WeaponPath, !Weapon ? TEXT("에셋 없음") : ApplyLoadout(Weapon->MakeDefaultLoadout()) ? TEXT("장착") : TEXT("거부"));
}

void AHuntCharacter::SpawnWeapons(UWeaponDefinition* Definition)
{
	for (AHuntWeapon* Old : { EquippedWeapon.Get(), BodyWeapon.Get(), LensWeapon.Get() })
	{
		if (Old)
		{
			Old->Destroy();
		}
	}

	// 부착물 메시가 총의 1인칭 렌더 설정을 따르므로 부착물을 달기 전에 붙인다
	EquippedWeapon = SpawnWeapon(Definition);
	AttachFirstPersonWeapon();

	BodyWeapon = SpawnWeapon(Definition);
	BodyWeapon->AttachLooseMagazineToHand();
	AttachBodyWeapon();

	LensWeapon = SpawnWeapon(Definition);
}

void AHuntCharacter::LinkWeaponAnimLayers()
{
	auto Relink = [](USkeletalMeshComponent* TargetMesh, TSubclassOf<UAnimInstance>& Linked, TSubclassOf<UAnimInstance> NewLayers)
	{
		if (Linked == NewLayers)
		{
			return;
		}
		if (Linked)
		{
			TargetMesh->UnlinkAnimClassLayers(Linked);
		}
		if (NewLayers)
		{
			TargetMesh->LinkAnimClassLayers(NewLayers);
		}
		Linked = NewLayers;
	};
	Relink(GetMesh(), LinkedThirdPersonLayers, GetThirdPersonAnimLayers());
	Relink(FirstPersonArms, LinkedFirstPersonLayers, GetFirstPersonAnimLayers());
}

TSubclassOf<UAnimInstance> AHuntCharacter::GetThirdPersonAnimLayers() const
{
	return IsWeaponHolstered() ? UnarmedThirdPersonLayers : FindAnimLayers(EquippedWeapon, &UChassisAttachmentDefinition::ThirdPersonAnimLayers, &UWeaponDefinition::ThirdPersonAnimLayers);
}

TSubclassOf<UAnimInstance> AHuntCharacter::GetFirstPersonAnimLayers() const
{
	return IsWeaponHolstered() ? UnarmedFirstPersonLayers : FindAnimLayers(EquippedWeapon, &UChassisAttachmentDefinition::FirstPersonAnimLayers, &UWeaponDefinition::FirstPersonAnimLayers);
}

AHuntWeapon* AHuntCharacter::SpawnWeapon(UWeaponDefinition* Definition)
{
	// shortcut: 서버·클라이언트가 각자 로컬로 스폰한다(복제 안 함), M1-④ 멀티 점검 때 서버 스폰 + 복제로 교체
	AHuntWeapon* Weapon = GetWorld()->SpawnActorDeferred<AHuntWeapon>(AHuntWeapon::StaticClass(), FTransform::Identity, this, this);
	Weapon->Definition = Definition; // OnConstruction(FinishSpawning)에서 메시가 적용되도록 먼저 설정
	Weapon->FinishSpawning(FTransform::Identity);
	return Weapon;
}

void AHuntCharacter::AttachFirstPersonWeapon()
{
	// 1인칭 오른손 기준점: ik_hand_gun 기준 위치(회전 없음). 총의 Socket_Grip이 여기에 온다. 총과 무관하게 손에 대해 한 번 정하는 값
	static const FVector FirstPersonWeaponOffset(-2.03f, -7.11f, 1.88f);
	// 1인칭 총은 1인칭 FOV로 그리지만 화면 밖 컬링은 세상 FOV로 해서, 고배율 조준(FOV 몇 도)이면 조준선 아래 총몸이 잘린다. 30배에서 확인한 값
	constexpr float FirstPersonWeaponBoundsScale = 10.f;

	EquippedWeapon->GetMesh()->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	EquippedWeapon->GetMesh()->SetBoundsScale(FirstPersonWeaponBoundsScale);
	EquippedWeapon->GetSling()->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	EquippedWeapon->GetSling()->SetBoundsScale(FirstPersonWeaponBoundsScale);
	if (IsWeaponHolstered())
	{
		// 1인칭 팔 메시에는 등 소켓이 없어 전신 소켓 값을 같은 뼈에 쓴다(소켓이 없는 메시면 팔 원점). 총은 카메라 뒤에 있고 어깨에 걸친 끈만 보인다
		const USkeletalMeshSocket* SlingSocket = GetMesh()->GetSocketByName(SlingSocketName);
		EquippedWeapon->AttachToComponent(FirstPersonArms, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SlingSocket ? SlingSocket->BoneName : NAME_None);
		EquippedWeapon->GetRootComponent()->SetRelativeTransform(SlingSocket ? SlingSocket->GetSocketLocalTransform() : FTransform::Identity);
		return;
	}
	EquippedWeapon->AttachToComponent(FirstPersonArms, FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponBoneName);
	// 총의 Socket_Grip이 손 기준점에 오게 옮긴다. 회전은 그대로 둬야 총 축이 시선과 평행하다
	EquippedWeapon->GetRootComponent()->SetRelativeLocationAndRotation(FirstPersonWeaponOffset - EquippedWeapon->GetRightHandGripOffset(), FRotator::ZeroRotator);
}

void AHuntCharacter::AttachBodyWeapon()
{
	// 다른 사람이 보는 전신 총은 ik_hand_gun 뼈에 붙인다(ABP가 weapon_r을 복사해 두고, 손잡이가 다른 총은 오른손을 IK로 총에 맞춘다).
	// weapon_r은 ABP가 평소 hand_r에 고정하므로 아래 자리는 손 기준이고, 손이 총을 놓는 클립은 weapon_r에 총 위치를 굽는다
	// 손 소켓(HandGrip_R)의 손 기준 위치·회전을 그대로 옮겨 와 손 IK가 없는 총은 손에 붙일 때와 같다

	// 전신 메시 설정을 따른다: 기본은 내 화면에서 숨기고 그림자만 남김, 3인칭 테스트 BP(None)에서는 보임
	BodyWeapon->GetMesh()->SetFirstPersonPrimitiveType(GetMesh()->FirstPersonPrimitiveType);
	BodyWeapon->GetSling()->SetFirstPersonPrimitiveType(GetMesh()->FirstPersonPrimitiveType);
	if (IsWeaponHolstered())
	{
		BodyWeapon->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, SlingSocketName);
		return;
	}
	BodyWeapon->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponBoneName);
	SetBodyWeaponRelaxedGrip(0.f);
}

void AHuntCharacter::ResetSlings()
{
	const FHuntWeaponActionAnims& Anims = EquippedWeapon->GetActionAnims(&FHuntWeaponActionAnimSet::HolsterAnims);
	const TPair<USkeletalMeshComponent*, UAnimSequenceBase*> SlingAnims[] = { { EquippedWeapon->GetSling(), Anims.Sling }, { BodyWeapon->GetSling(), Anims.BodySling } };
	for (const TPair<USkeletalMeshComponent*, UAnimSequenceBase*>& Pair : SlingAnims)
	{
		// 끈 애님이 없는 구성은 늘어진 모양을 모르므로 숨긴다
		Pair.Key->SetVisibility(Pair.Value != nullptr);
		if (Pair.Value)
		{
			Pair.Key->PlayAnimation(Pair.Value, false);
			Pair.Key->SetPosition(IsWeaponHolstered() ? Pair.Value->GetPlayLength() : 0.f);
			Pair.Key->Stop();
		}
	}
}

void AHuntCharacter::SetupLensWeapon()
{
	// 1인칭 총에 붙여 같이 움직인다(앞 렌즈 시점·조준경 축 보정은 UpdateLensWeaponView). 1인칭이 아닌 보통 물체라 세상 FOV로 그려져,
	// 렌즈로 본 것처럼 배율만큼 확대되고 고배율에서는 총열이 렌즈 원 밖으로 벗어난다
	LensWeapon->AttachToComponent(EquippedWeapon->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);

	// 조준경 자체는 렌즈 안을 가리므로, 끈은 렌즈 마스크가 없어 화면 전체에 나오므로 그리지 않는다
	const UStaticMeshComponent* Optic = LensWeapon->GetAttachments()->FindAttachmentSocketMesh(EHuntAttachmentSlot::Optic, SightSocketName);
	TInlineComponentArray<UPrimitiveComponent*> Primitives(LensWeapon);
	for (UPrimitiveComponent* Primitive : Primitives)
	{
		// MF_ScopeLensMask: Custom Primitive Data 0 = 1이면 1인칭 총이 잘리는 렌즈 원 안만 남긴다
		Primitive->SetCustomPrimitiveDataFloat(0, 1.f);
		Primitive->SetOnlyOwnerSee(true);
		Primitive->SetCastShadow(false);
		Primitive->SetAffectDistanceFieldLighting(false);
		Primitive->SetVisibleInRayTracing(false);
		Primitive->SetVisibility(Primitive != Optic && Primitive != LensWeapon->GetSling());
	}
}

void AHuntCharacter::SetBodyWeaponRelaxedGrip(float RelaxedHandAlpha)
{
	BodyWeapon->GetRootComponent()->SetRelativeTransform(GetBodyWeaponGrip(RelaxedHandAlpha));
}

FTransform AHuntCharacter::GetBodyWeaponGrip(float RelaxedHandAlpha) const
{
	static const FName WeaponSocketName(TEXT("HandGrip_R"));

	// HandGrip_R 소켓이 오른손 기준점이다
	const USkeletalMeshSocket* HandSocket = GetMesh()->GetSocketByName(WeaponSocketName);
	const FTransform HandSocketTransform = HandSocket ? HandSocket->GetSocketLocalTransform() : FTransform::Identity;
	FTransform Grip = FTransform(-BodyWeapon->GetRightHandGripOffset()) * HandSocketTransform;
	FTransform RelaxedHand;
	if (RelaxedHandAlpha > 0.f && BodyWeapon->GetRightHandRelaxedTransform(RelaxedHand))
	{
		// 대기 손 소켓 = 총 공간의 손이므로 그 역이 손 공간의 총이다
		Grip.BlendWith(RelaxedHand.Inverse(), RelaxedHandAlpha);
	}
	return Grip;
}

void AHuntCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	// BeginPlay 뒤에 빙의되면 그때 내 캐릭터인지 알 수 있다
	UpdateWeaponVisibility();
}

void AHuntCharacter::UpdateWeaponVisibility()
{
	if (!EquippedWeapon)
	{
		return;
	}

	// 1인칭 팔의 총은 내 캐릭터에서만 보인다. 다른 사람 캐릭터는 전신 손의 총(BodyWeapon)만 보인다
	// 팔을 숨기면(3인칭 테스트 BP) 붙어 있는 총 액터는 같이 숨겨지지 않으므로 따로 숨긴다
	EquippedWeapon->SetActorHiddenInGame(!IsLocallyControlled() || FirstPersonArms->bHiddenInGame);
	LensWeapon->SetActorHiddenInGame(EquippedWeapon->IsHidden() || IsWeaponHolstered());
}

const UWeaponDefinition* AHuntCharacter::GetWeaponDefinition() const
{
	return EquippedWeapon ? EquippedWeapon->Definition.Get() : nullptr;
}

bool AHuntCharacter::CanSprint(float Angle) const
{
	// 입력 방향이 정면에서 이 각도(도) 안일 때만 질주한다. 벗어나면 조깅/걷기 속도로 돌아간다
	constexpr float SprintMaxAngle = 20.f;

	return Stance != EHuntWeaponStance::Aiming && WeaponAction != EHuntWeaponAction::Reloading && !IsHolsterActionPlaying() && !bIsCrouched && bWantsToSprint && Angle <= SprintMaxAngle && WallBlockAlpha < 0.1f;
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
	const float SpreadScale = EquippedWeapon->GetAttachments()->ComputeFinalStats().Spread;
	return FMath::Lerp(GroundSpread, Definition->AirSpread, AirSpreadAlpha) * SpreadScale * (1.f - GetAimBlend());
}

void AHuntCharacter::UpdateWallBlock(float DeltaSeconds)
{
	// 카메라 정면으로 벽을 찾는 거리(cm). 벽이 이보다 가까워지면 총을 내리기 시작한다
	constexpr float WallBlockStartDistance = 75.f;
	// 벽이 이 거리(cm) 이하면 총을 다 내린다
	constexpr float WallBlockFullDistance = 45.f;
	// 총을 내리고 올리는 속도
	constexpr float WallBlockInterpSpeed = 10.f;
	// 벽 감지 시작점: 카메라에서 총이 놓이는 쪽(시선 기준 X 앞, Y 오른쪽, Z 위)으로 옮긴 위치(cm)
	// 실제 총 위치를 쓰면 총을 내릴 때마다 벽에서 멀어져 다시 올라가며 떨리므로 카메라 기준 고정값을 쓴다
	static const FVector WallBlockSweepOffset = FVector(0.f, 15.f, -10.f);
	// 벽 감지 구의 반경(cm). 시선이 벽과 나란해도 총열이 지나는 공간에 벽이 있으면 걸리도록
	constexpr float WallBlockSweepRadius = 10.f;

	float Target = 0.f;
	if (EquippedWeapon && IsWeaponInHands())
	{
		const FRotator ViewRotation = GetControlRotation();
		const FVector Start = FirstPersonCamera->GetComponentLocation() + ViewRotation.RotateVector(WallBlockSweepOffset);
		const FVector End = Start + ViewRotation.Vector() * WallBlockStartDistance;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(HuntWallBlock), false, this);
		Params.AddIgnoredActor(EquippedWeapon);
		Params.AddIgnoredActor(BodyWeapon);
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
	// 내린 총을 드는 시간(초). 내린 채 쏘면 이만큼 든 뒤 발사한다
	constexpr float RaiseTime = 0.2f;
	// 총을 대기 자세로 내리는 시간(초). 드는 것보다 천천히 내려야 자연스럽다(11-24 PIE)
	constexpr float LowerTime = 0.5f;

	// 준비 자세: 쏘는 동안은 유지, 손을 떼고 ReadyHoldTime이 지나면 총을 내린다
	if (Stance == EHuntWeaponStance::Ready)
	{
		ReadyTimeLeft = bFireHeld || WeaponAction != EHuntWeaponAction::None ? ReadyHoldTime : ReadyTimeLeft - DeltaSeconds;
		if (ReadyTimeLeft <= 0.f)
		{
			Stance = EHuntWeaponStance::Relaxed;
			bFireAfterRaise = false;
		}
	}
	// 웅크리면 대기 자세 대신 준비 자세: 총을 내린 대기 자세는 왼팔이 올라온 무릎을 뚫는다(모든 총 공통)
	// 넣은 동안에도 대기 자세 값으로 두어, 꺼내면 대기 자세에서 이어진다
	const bool bLowering = (Stance == EHuntWeaponStance::Relaxed || IsWeaponHolstered()) && !bIsCrouched;
	RelaxedAlpha = FMath::FInterpConstantTo(RelaxedAlpha, bLowering ? 1.f : 0.f, DeltaSeconds, 1.f / (bLowering ? LowerTime : RaiseTime));
}

void AHuntCharacter::EnterReadyStance()
{
	Stance = EHuntWeaponStance::Ready;
	ReadyTimeLeft = ReadyHoldTime;
}

void AHuntCharacter::UpdateAirSpread(float DeltaSeconds)
{
	// 점프·착지 때 탄퍼짐이 공중 값으로(또는 땅 값으로) 바뀌는 속도. 크로스헤어가 튀지 않게 보간한다
	constexpr float AirSpreadInterpSpeed = 10.f;

	AirSpreadAlpha = FMath::FInterpTo(AirSpreadAlpha, GetCharacterMovement()->IsFalling() ? 1.f : 0.f, DeltaSeconds, AirSpreadInterpSpeed);
}

void AHuntCharacter::FireAfterRaise()
{
	// 내린 채 누른 발사: 다 들고 나서 쏜다. 그사이 버튼을 뗐으면(짧게 클릭) 한 발만
	if (bFireAfterRaise && RelaxedAlpha <= 0.f && EquippedWeapon)
	{
		bFireAfterRaise = false;
		EquippedWeapon->StartFire();
		if (!bFireHeld)
		{
			EquippedWeapon->StopFire();
		}
	}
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
	UpdateInteractFocus();
	UpdateStance(DeltaSeconds);
	FireAfterRaise();
	ApplyRecoil(DeltaSeconds);

	const float AimBlend = GetAimBlend();
	UpdateViewMagnification(DeltaSeconds);
	UpdateCameraView(AimBlend);
	UpdateCameraPunch(DeltaSeconds);
	UpdateScopeShadow(DeltaSeconds);
	UpdateWeaponSway(DeltaSeconds);
	UpdateWeaponKick(DeltaSeconds);
	UpdateFirstPersonArms(AimBlend);
	UpdateScopeLensMask(AimBlend);
	UpdateLensWeaponView();
	ShowAmmoDebugText();
}

void AHuntCharacter::ShowAmmoDebugText() const
{
	// 탄 수 화면 디버그 글자의 키(같은 키는 매 틱 덮어쓴다)
	constexpr int32 AmmoDebugMessageKey = 7101;

	// shortcut: 탄 수를 화면 디버그 글자로 보여 준다, 오버레이 위젯(HUD)에 탄약 표시를 만들면 지운다
	if (GEngine && EquippedWeapon && !IsWeaponHolstered())
	{
		GEngine->AddOnScreenDebugMessage(AmmoDebugMessageKey, 0.f, FColor::White,
			FString::Printf(TEXT("Ammo %d+%d / %d%s"), EquippedWeapon->GetAmmo(), EquippedWeapon->IsChambered() ? 1 : 0, EquippedWeapon->GetMagazineCapacity(), WeaponAction == EHuntWeaponAction::Reloading ? TEXT("  (Reloading)") : TEXT("")));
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
	Params.AddIgnoredActor(EquippedWeapon);
	Params.AddIgnoredActor(BodyWeapon);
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
	// 볼트 조작을 시작하며 조준을 푸는 시간(평소 풀기보다 느리게)
	constexpr float FireActionAimReleaseTime = 0.4f;

	// 조준 진행도: 총의 조준 시간 동안 일정하게 0↔1. 공중이거나 벽에 막혀 총을 내리면 조준이 풀리고, 버튼을 누르고 있으면 다시 조준한다
	const UWeaponDefinition* Definition = GetWeaponDefinition();
	const bool bCanAim = Definition && !GetCharacterMovement()->IsFalling() && WallBlockAlpha < 0.1f;
	const float AimTarget = (Stance == EHuntWeaponStance::Aiming && bCanAim) ? 1.f : 0.f;
	// 부착물 조준 시간 배율은 조준할 때만. 풀 때는 총 기본값이라 부착물과 상관없이 같다
	const float AimTimeScale = AimTarget > 0.f ? EquippedWeapon->GetAttachments()->ComputeFinalStats().AimDownSightsTime : 1.f;
	const float AimTime = AimTarget <= 0.f && WeaponAction == EHuntWeaponAction::FireAction ? FireActionAimReleaseTime : (Definition ? Definition->AimDownSightsTime * AimTimeScale : 0.1f);
	const float AimSpeed = 1.f / AimTime;
	AimAlpha = FMath::FInterpConstantTo(AimAlpha, AimTarget, DeltaSeconds, AimSpeed);
}

void AHuntCharacter::ApplyRecoil(float DeltaSeconds)
{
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

FRotator AHuntCharacter::ConsumePendingRecoil(float DeltaSeconds)
{
	const UWeaponDefinition* Definition = GetWeaponDefinition();
	const float SmoothTime = Definition ? Definition->RecoilSmoothTime : 0.f;
	const FRotator KickStep = SmoothTime > 0.f ? PendingRecoil * FMath::Min(1.f, DeltaSeconds / SmoothTime) : PendingRecoil;
	PendingRecoil -= KickStep;
	return KickStep;
}

FRotator AHuntCharacter::ConsumeRecoilRecovery(float DeltaSeconds)
{
	// 사격을 멈춘 뒤 반동이 원래 조준점으로 돌아오는 속도. 높을수록 빨리 돌아온다
	constexpr float RecoilRecoverySpeed = 6.f;

	if (!PendingRecoil.IsNearlyZero(0.01f) || (EquippedWeapon && EquippedWeapon->IsAutoFiring()))
	{
		return FRotator::ZeroRotator;
	}

	const FRotator RecoverStep = RecoilToRecover * FMath::Min(1.f, DeltaSeconds * RecoilRecoverySpeed);
	RecoilToRecover -= RecoverStep;
	return RecoverStep;
}

void AHuntCharacter::UpdateViewMagnification(float DeltaSeconds)
{
	// 휠로 배율을 바꿨을 때 화면이 따라가는 속도. 높을수록 빨리 바뀐다
	constexpr float MagnificationInterpSpeed = 15.f;

	if (!EquippedWeapon)
	{
		return;
	}
	// 조준하지 않는 동안에는 바로 맞춰 둬서, 조준을 시작할 때 배율이 움직이지 않는다
	// 로그로 보간해 올릴 때와 내릴 때 빠르기가 같게 느껴진다
	const float Target = EquippedWeapon->GetMagnification();
	ViewMagnification = AimAlpha > 0.f
		? FMath::Exp(FMath::FInterpTo(FMath::Loge(ViewMagnification), FMath::Loge(Target), DeltaSeconds, MagnificationInterpSpeed))
		: Target;
}

void AHuntCharacter::UpdateCameraView(float AimBlend)
{
	FirstPersonCamera->SetRelativeLocation(HeadCameraLocation);
	FirstPersonCamera->SetFieldOfView(FMath::Lerp(DefaultFOV, GetAimFOV(), AimBlend));
	FirstPersonCamera->SetFirstPersonFieldOfView(FMath::Lerp(DefaultFOV, GetAimFirstPersonFOV(), AimBlend));
	// Scale은 카메라 중심으로 눌러 그려 화면 모양은 같고 깊이만 바뀐다. 0.4면 근평면(2)이 총 기준 5cm다.
	// 근평면 5일 때 조준 중 접안렌즈(눈 거리 9cm)가 잘려 조준 중에는 1로 둔다(벽 앞에서는 WallBlock이 조준을 막아 벽 뚫림이 없다)
	FirstPersonCamera->SetFirstPersonScale(FMath::Lerp(DefaultFirstPersonScale, 1.f, AimBlend));
}

void AHuntCharacter::UpdateCameraPunch(float DeltaSeconds)
{
	// 펀치 곡선은 (각속도 × 시간)이 2일 때 최고점, 이 값일 때 최고점의 10%로 줄어든다
	constexpr float SettleAngle = 6.7f;
	// 총이 없을 때(남은 펀치를 마저 되돌릴 때) 쓰는 시간(초)
	constexpr float UnarmedDuration = 0.1f;

	// 줄어드는 목표를 스프링이 따라가서 첫 프레임에 확 튀지 않고 부드럽게 출발해 올라간다. 감쇠 1(임계 감쇠): 떨지 않고 한 번에 돌아온다
	const UWeaponDefinition* Definition = GetWeaponDefinition();
	const float AngularSpeed = SettleAngle / (Definition ? Definition->PunchDuration : UnarmedDuration);
	// 목표를 스프링 앞뒤로 반씩 줄여 프레임 속도가 달라도 최고점이 거의 같게 한다
	const float HalfStepDecay = FMath::Exp(-AngularSpeed * DeltaSeconds * 0.5f);
	PunchTargetPitch *= HalfStepDecay;
	FMath::SpringDamper(PunchPitch, PunchPitchVelocity, PunchTargetPitch, 0.f, DeltaSeconds, AngularSpeed / UE_TWO_PI, 1.f);
	PunchTargetPitch *= HalfStepDecay;

	// 그려지는 시점에만 더한다(카메라 컴포넌트·컨트롤 회전은 그대로): 총과 가늠자는 계속 실제 조준점을 가리킨다
	FirstPersonCamera->ClearAdditiveOffset();
	FirstPersonCamera->AddAdditiveOffset(FTransform(FRotator(PunchPitch * GetZoomScale(), 0.f, 0.f)), 0.f);
}

FTransform AHuntCharacter::GetViewTransform() const
{
	FTransform Offset;
	float FOVOffset;
	FirstPersonCamera->GetAdditiveOffset(Offset, FOVOffset);
	return Offset * FirstPersonCamera->GetComponentTransform();
}

float AHuntCharacter::GetZoomScale() const
{
	return FMath::Tan(FMath::DegreesToRadians(FirstPersonCamera->FieldOfView * 0.5f))
		/ FMath::Tan(FMath::DegreesToRadians(DefaultFOV * 0.5f));
}

void AHuntCharacter::UpdateWeaponSway(float DeltaSeconds)
{
	// 무기 흔들림: 시선 회전 속도(도/초)에 곱해 총을 반대로 기울이는 비율
	constexpr float SwayAmount = 0.02f;
	// 흔들림 최대 각도(도)
	constexpr float MaxSwayAngle = 10.f;
	// 흔들림이 목표를 따라가고 제자리로 돌아오는 속도. 낮을수록 총이 늦게 따라온다
	constexpr float SwayInterpSpeed = 8.f;

	// 무기 흔들림: 시선을 돌린 반대 방향으로 총을 기울였다가 보간으로 제자리로 돌린다
	const FRotator ControlRotation = GetControlRotation();
	if (DeltaSeconds > 0.f)
	{
		const FRotator LookSpeed = (ControlRotation - PrevControlRotation).GetNormalized() * (1.f / DeltaSeconds);
		const float TargetPitch = FMath::Clamp(-LookSpeed.Pitch * SwayAmount, -MaxSwayAngle, MaxSwayAngle);
		const float TargetYaw = FMath::Clamp(-LookSpeed.Yaw * SwayAmount, -MaxSwayAngle, MaxSwayAngle);
		// 좌우로 돌릴 때 살짝 기울여 무게감을 준다
		WeaponSway = FMath::RInterpTo(WeaponSway, FRotator(TargetPitch, TargetYaw, TargetYaw * 0.5f), DeltaSeconds, SwayInterpSpeed);
	}
	PrevControlRotation = ControlRotation;
}

void AHuntCharacter::UpdateScopeShadow(float DeltaSeconds)
{
	// 화면이 1초에 세로 절반만큼 움직일 때 보이는 원이 밀리는 정도(평소 렌즈 반지름 = 1)
	constexpr float ShiftPerScreenSpeed = 0.045f;
	// 보이는 원이 밀리는 한도(평소 렌즈 반지름 = 1)
	constexpr float MaxShift = 0.3f;
	// 밀리고 돌아오는 스프링의 각속도(라디안/초). 낮을수록 묵직하다. 5면 멈춘 뒤 약 0.8초에 거의 돌아오고, 좌우로 짧게 흔드는 움직임에는 거의 반응하지 않는다
	constexpr float ShiftAngularSpeed = 5.f;

	if (DeltaSeconds <= 0.f)
	{
		return;
	}

	// 회전 각도가 아니라 화면이 움직인 속도로 잰다. 고배율은 감도가 낮아 회전 각도가 작지만 화면은 똑같이 빨리 움직인다
	const FRotator Look = (GetControlRotation() - PrevControlRotation - AppliedRecoil).GetNormalized();
	const float TanHalfVertical = FMath::Tan(FMath::DegreesToRadians(FirstPersonCamera->FieldOfView * 0.5f)) / FirstPersonCamera->AspectRatio;
	const FVector2D ScreenSpeed = FVector2D(FMath::DegreesToRadians(Look.Yaw), FMath::DegreesToRadians(Look.Pitch)) / (TanHalfVertical * DeltaSeconds);

	// 총 흔들림처럼 돌린 반대쪽으로 밀린다
	const FVector2D Target = (ScreenSpeed * -ShiftPerScreenSpeed).GetClampedToMaxSize(MaxShift);
	// 감쇠 1(임계 감쇠): 방향을 바꿔도 속도가 부드럽게 이어지고, 떨지 않고 한 번에 돌아온다
	FMath::SpringDamper(ScopeShadowShift, ScopeShadowShiftVelocity, Target, FVector2D::ZeroVector, DeltaSeconds, ShiftAngularSpeed / UE_TWO_PI, 1.f);
}

void AHuntCharacter::UpdateWeaponKick(float DeltaSeconds)
{
	// 총 킥이 목표 위치로 튀어 나가는 속도. 높을수록 한 발이 날카롭게 튄다
	constexpr float KickSnapSpeed = 30.f;

	// 목표는 KickRecoverySpeed로 0으로 돌아가고, 현재 값은 KickSnapSpeed로 목표를 빠르게 따라간다
	const UWeaponDefinition* Definition = GetWeaponDefinition();
	const float KickRecoverySpeed = Definition ? Definition->KickRecoverySpeed : 0.f;
	KickTargetLocation = FMath::VInterpTo(KickTargetLocation, FVector::ZeroVector, DeltaSeconds, KickRecoverySpeed);
	KickTargetRotation = FMath::RInterpTo(KickTargetRotation, FRotator::ZeroRotator, DeltaSeconds, KickRecoverySpeed);
	KickLocation = FMath::VInterpTo(KickLocation, KickTargetLocation, DeltaSeconds, KickSnapSpeed);
	KickRotation = FMath::RInterpTo(KickRotation, KickTargetRotation, DeltaSeconds, KickSnapSpeed);
}

void AHuntCharacter::UpdateFirstPersonArms(float AimBlend)
{
	// 완전 조준 시 흔들림 비율 (가늠자가 화면 중앙에서 크게 벗어나지 않게)
	constexpr float AimSwayScale = 0.4f;
	// 조준경으로 조준할 때 뒤로 밀리는 킥의 한도(cm, AimKickScale을 곱하기 전). 접안렌즈가 눈에 너무 가까워져 화면을 넘칠 만큼 커지지 않게 한다
	constexpr float ScopeKickLimit = 4.2f;

	FTransform ArmsToCamera = GetSightAlignedArmsTransform(AimBlend);

	// 총(ik_hand_gun)을 중심으로 돌려 총이 화면을 가로지르지 않고 제자리에서 기울게 한다. 조준 정렬 뒤에 적용
	const FVector Pivot = ArmsWorldToCamera(ArmsToCamera, FirstPersonArms->GetSocketLocation(WeaponBoneName));
	const FRotator Sway = WeaponSway * FMath::Lerp(1.f, AimSwayScale, AimBlend);

	// 총 킥: 조준 정렬 뒤에 더해야 정렬이 킥을 지우지 않는다
	const UWeaponDefinition* Definition = GetWeaponDefinition();
	const float KickScale = Definition ? FMath::Lerp(1.f, Definition->AimKickScale, AimBlend) : 1.f;

	ArmsToCamera = ArmsToCamera * FTransform(-Pivot) * FTransform(Sway + KickRotation * KickScale) * FTransform(Pivot);
	FVector Kick = KickLocation;
	if (GetEquippedOpticMesh())
	{
		// 한도에 가까울수록 덜 밀린다. 딱 자르면 연사 중 한도에 붙어 한 발 한 발의 킥이 사라진다
		const float LimitedBack = -ScopeKickLimit * (1.f - FMath::Exp(Kick.X / ScopeKickLimit));
		Kick.X = FMath::Lerp(Kick.X, LimitedBack, AimBlend);
	}
	ArmsToCamera.AddToTranslation(Kick * KickScale);
	FirstPersonArms->SetRelativeTransform(ArmsToCamera);
}

void AHuntCharacter::UpdateScopeLensMask(float AimBlend)
{
	// ScopeLensParameters MPC의 벡터 파라미터 이름
	static const FName ScopeLensParameterName(TEXT("ScopeLens"));
	static const FName ScopeObjectiveParameterName(TEXT("ScopeObjective"));
	static const FName ScopeShadowParameterName(TEXT("ScopeShadow"));

	if (!ScopeLensParameters)
	{
		return;
	}

	// 조준경이 없으면 조준 정도 0: 머티리얼이 아무것도 자르지 않는다
	FLinearColor Lens(0.f, 0.f, 0.f, 0.f);
	FLinearColor Objective(0.f, 0.f, 0.f, 0.f);
	FLinearColor Shadow(0.f, 0.f, 0.f, 0.f);
	const UStaticMeshComponent* OpticMesh = GetEquippedOpticMesh();
	if (OpticMesh && OpticMesh->GetStaticMesh())
	{
		// 카메라 기준(X 앞, Y 오른쪽, Z 위). 1인칭 Scale은 카메라 쪽으로 누르기만 해서 화면 위치는 같다
		const FTransform CameraTransform = GetViewTransform();
		const FVector Eyepiece = CameraTransform.InverseTransformPosition(OpticMesh->GetSocketLocation(SightSocketName));
		const FVector ObjectiveInCamera = CameraTransform.InverseTransformPosition(GetScopeObjectiveLocation(*OpticMesh));
		if (Eyepiece.X > KINDA_SMALL_NUMBER && ObjectiveInCamera.X > KINDA_SMALL_NUMBER)
		{
			// 화면 중앙 원점, 화면 세로 절반 = 1인 단위. 가로 비율은 머티리얼이 ViewSize로 맞춘다
			const float FOV = FirstPersonCamera->FirstPersonFieldOfView;
			const float Aspect = FirstPersonCamera->AspectRatio;
			const float CmToHalfHeight = CmToScreenHalfHeight(Eyepiece.X, FOV, Aspect);
			Lens = FLinearColor(Eyepiece.Y * CmToHalfHeight, Eyepiece.Z * CmToHalfHeight, EquippedWeapon->GetOptic()->EyepieceRadius * CmToHalfHeight, AimBlend);
			const float ObjectiveCmToHalfHeight = CmToScreenHalfHeight(ObjectiveInCamera.X, FOV, Aspect);
			Objective = FLinearColor(ObjectiveInCamera.Y * ObjectiveCmToHalfHeight, ObjectiveInCamera.Z * ObjectiveCmToHalfHeight, 0.f, 0.f);
			ComputeScopeShadow(Lens, Eyepiece.X, Objective, Shadow);
		}
	}
	UKismetMaterialLibrary::SetVectorParameterValue(this, ScopeLensParameters, ScopeLensParameterName, Lens);
	// M_ScopeReticle 스코프 섀도: 밝은 원(기준 반지름 B, 경계의 흐린 폭 A)이 앞 렌즈 쪽(RG)으로 간다
	UKismetMaterialLibrary::SetVectorParameterValue(this, ScopeLensParameters, ScopeObjectiveParameterName, Objective);
	// 시선을 돌려 밝은 원이 밀리는 양(RG)
	UKismetMaterialLibrary::SetVectorParameterValue(this, ScopeLensParameters, ScopeShadowParameterName, Shadow);
}

void AHuntCharacter::ComputeScopeShadow(const FLinearColor& Lens, float EyepieceDistance, FLinearColor& Objective, FLinearColor& Shadow) const
{
	// 눈에 들어오는 빛줄기의 지름(mm, 앞 렌즈 지름 ÷ 배율)이 이보다 작으면 그림자가 가장 예민하다
	constexpr float SharpExitPupil = 2.5f;
	// 그림자 경계의 흐린 폭(보이는 원 반지름 = 1). 저배율은 흐리고 고배율은 또렷하다
	constexpr float BlurryShadowWidth = 0.2f;
	constexpr float SharpShadowWidth = 0.08f;

	const UOpticAttachmentDefinition* Optic = EquippedWeapon->GetOptic();
	// 접안렌즈가 정해진 눈 거리보다 가까워지면(발사 킥) 렌즈가 커지는 만큼 다는 아니고 제곱근만큼 보이는 원도 넓어진다. 나머지는 검은 링이 된다
	// B는 기준 크기다. M_ScopeReticle이 이보다 12% 작게 그려 평소에도 검은 테두리가 보인다
	Objective.B = Optic->EyepieceRadius * CmToScreenHalfHeight(FMath::Max(EyepieceDistance, ScopeEyeRelief), FirstPersonCamera->FirstPersonFieldOfView, FirstPersonCamera->AspectRatio)
		* FMath::Sqrt(FMath::Max(1.f, ScopeEyeRelief / EyepieceDistance));
	// 배율이 높을수록 빛줄기가 좁아 눈이 조금만 벗어나도 그림자가 진다. 제곱근은 저배율에서도 움직임이 조금은 보이게 차이를 줄인 것
	const float ExitPupil = Optic->ObjectiveDiameter / ViewMagnification;
	const float ShadowSensitivity = FMath::Min(1.f, FMath::Sqrt(SharpExitPupil / ExitPupil));
	// 시선을 돌리면 보이는 원이 크기 그대로 돌린 쪽의 반대로 밀려, 돌린 쪽 테두리가 초승달처럼 두꺼워진다
	Shadow.R = ScopeShadowShift.X * ShadowSensitivity * Objective.B;
	Shadow.G = ScopeShadowShift.Y * ShadowSensitivity * Objective.B;
	// 조준 중 총이 기울어 밀리는 원(발사 킥)은 렌즈 안에 들어오는 곳까지만 움직여 동그랗게 둔다
	// 조준을 시작하고 풀 때는 총이 기운 만큼 그대로 밀어 달 모양으로 열리고 닫힌다
	const FVector2D TiltOffset(Objective.R - Lens.R, Objective.G - Lens.G);
	const FVector2D ShownOffset = FMath::Lerp(TiltOffset, TiltOffset.GetClampedToMaxSize(Lens.B - Objective.B), Lens.A);
	Objective.R = Lens.R + ShownOffset.X;
	Objective.G = Lens.G + ShownOffset.Y;
	Objective.A = FMath::Lerp(BlurryShadowWidth, SharpShadowWidth, ShadowSensitivity);
}

void AHuntCharacter::ApplyScopeReticle()
{
	// ScopeReticleMaterial의 레티클 텍스처 파라미터 이름
	static const FName ScopeReticleTextureName(TEXT("ReticleTexture"));
	static const FName ReticleRadiusMilName(TEXT("ReticleRadiusMil"));

	if (!ScopeReticleInstance)
	{
		return;
	}
	// 이전 조준경 레티클이 남지 않게 머티리얼 기본값으로 되돌린 뒤 넣는다
	ScopeReticleInstance->ClearParameterValues();
	const UOpticAttachmentDefinition* Optic = EquippedWeapon->GetOptic();
	if (Optic && Optic->Reticle)
	{
		ScopeReticleInstance->SetTextureParameterValue(ScopeReticleTextureName, Optic->Reticle);
		ScopeReticleInstance->SetScalarParameterValue(ReticleRadiusMilName, Optic->ReticleRadiusMil);
	}
}

void AHuntCharacter::UpdateLensWeaponView()
{
	if (!LensWeapon)
	{
		return;
	}

	const FTransform WeaponTransform = EquippedWeapon->GetMesh()->GetComponentTransform();
	const UStaticMeshComponent* OpticMesh = GetEquippedOpticMesh();
	if (!OpticMesh || !OpticMesh->GetStaticMesh())
	{
		LensWeapon->SetActorLocationAndRotation(WeaponTransform.GetLocation(), WeaponTransform.GetRotation());
		return;
	}

	// 실제로는 가늠쇠·총열이 조준경과 한 몸이라 흔들림·킥과 상관없이 레티클에 대해 제자리다.
	// 레티클 중심 = 접안렌즈의 화면 위치(UpdateScopeLensMask와 같은 1인칭 FOV 투영). 복제 총은 세상 FOV로 그려지므로 그 화면 위치를 세상 FOV의 방향으로 바꾼다
	const FTransform Camera = GetViewTransform();
	const FVector Eyepiece = Camera.InverseTransformPosition(OpticMesh->GetSocketLocation(SightSocketName));
	FVector ReticleDirection = FVector::ForwardVector;
	if (Eyepiece.X > KINDA_SMALL_NUMBER)
	{
		const float Aspect = FirstPersonCamera->AspectRatio;
		const float ScreenPerCm = CmToScreenHalfHeight(Eyepiece.X, FirstPersonCamera->FirstPersonFieldOfView, Aspect);
		const float WorldTanHalfVertical = FMath::Tan(FMath::DegreesToRadians(FirstPersonCamera->FieldOfView * 0.5f)) / Aspect;
		ReticleDirection = FVector(1.f, Eyepiece.Y * ScreenPerCm * WorldTanHalfVertical, Eyepiece.Z * ScreenPerCm * WorldTanHalfVertical);
	}

	// 조준경 축(메시 +Y 앞, +Z 위)을 레티클 방향·카메라 위로 돌리는 회전. 흔들림·킥으로 기운 만큼을 되돌린다
	const FQuat OpticRotation = OpticMesh->GetComponentQuat();
	const FQuat ScopeAxes = FRotationMatrix::MakeFromXZ(OpticRotation.GetAxisY(), OpticRotation.GetAxisZ()).ToQuat();
	const FQuat ReticleAxes = FRotationMatrix::MakeFromXZ(Camera.TransformVectorNoScale(ReticleDirection), Camera.GetUnitAxis(EAxis::Z)).ToQuat();
	const FQuat Correction = ReticleAxes * ScopeAxes.Inverse();

	// 실제 조준경은 앞 렌즈로 들어온 상만 보인다. 앞 렌즈를 눈(카메라) 위치에 두면
	// 앞 렌즈 뒤의 레일·리시버·가늠쇠 받침은 카메라 뒤(근평면 밖)로 가고, 앞 렌즈보다 앞의 총열·가늠쇠·총구만 렌즈 아래에 남는다
	const FVector Objective = GetScopeObjectiveLocation(*OpticMesh);
	LensWeapon->SetActorLocationAndRotation(Camera.GetLocation() + Correction.RotateVector(WeaponTransform.GetLocation() - Objective),
		Correction * WeaponTransform.GetRotation());
}

const UStaticMeshComponent* AHuntCharacter::GetEquippedOpticMesh() const
{
	return EquippedWeapon && EquippedWeapon->GetOptic() ? EquippedWeapon->GetAttachments()->FindAttachmentSocketMesh(EHuntAttachmentSlot::Optic, SightSocketName) : nullptr;
}

FVector AHuntCharacter::GetScopeObjectiveLocation(const UStaticMeshComponent& OpticMesh)
{
	FVector Local = OpticMesh.GetSocketTransform(SightSocketName, RTS_Component).GetLocation();
	Local.Y = OpticMesh.GetStaticMesh()->GetBoundingBox().Max.Y;
	return OpticMesh.GetComponentTransform().TransformPosition(Local);
}

float AHuntCharacter::GetAimFOV() const
{
	if (!GetEquippedOpticMesh())
	{
		return AimFOV;
	}
	// 렌즈 원(화면 반지름 ScopeLensScreenRadius) 가장자리가 실제 시야의 반각을 보이게: tan(세로 반각) × 렌즈 반지름 = 시야 절반 / 100m. FOV는 MaintainYFOV라 가로 값으로 돌려준다
	const float TanHalfVertical = (EquippedWeapon->GetOptic()->GetFieldOfViewAt100m(ViewMagnification) * 0.5f / 100.f) / ScopeLensScreenRadius;
	return FMath::RadiansToDegrees(2.f * FMath::Atan(TanHalfVertical * FirstPersonCamera->AspectRatio));
}

float AHuntCharacter::GetAimFirstPersonFOV() const
{
	if (!GetEquippedOpticMesh())
	{
		return AimFOV;
	}
	// 조준 정렬이 접안렌즈를 눈 거리 ScopeEyeRelief에 두므로, 그 거리에서 렌즈가 화면 반지름 ScopeLensScreenRadius가 되는 FOV
	const float TanHalfVertical = EquippedWeapon->GetOptic()->EyepieceRadius / (ScopeEyeRelief * ScopeLensScreenRadius);
	return FMath::RadiansToDegrees(2.f * FMath::Atan(TanHalfVertical * FirstPersonCamera->AspectRatio));
}

FTransform AHuntCharacter::GetSightAlignedArmsTransform(float AimBlend) const
{
	// 조준 정렬: 팔 자세는 애니메이션 그대로 두고 팔 전체를 옮겨 가늠자를 시선 축(카메라 X축) 위에 둔다
	// 가늠자의 팔 기준 위치는 팔 위치와 무관해서 옮겨도 되먹임이 없다
	FTransform ArmsToCamera = ArmsBaseTransform;
	const USkeletalMeshComponent* WeaponMesh = EquippedWeapon ? EquippedWeapon->GetMesh() : nullptr;
	// 조준경에 Socket_Sight(접안렌즈 광축)가 있으면 조준경, 없으면 총의 가늠자
	const UStaticMeshComponent* Optic = WeaponMesh ? EquippedWeapon->GetAttachments()->FindAttachmentSocketMesh(EHuntAttachmentSlot::Optic, SightSocketName) : nullptr;
	const USceneComponent* SightComponent = Optic ? static_cast<const USceneComponent*>(Optic) : WeaponMesh;
	if (WeaponMesh && SightComponent->DoesSocketExist(SightSocketName) && WeaponMesh->GetAttachParent() == FirstPersonArms)
	{
		const FVector SightInCamera = ArmsWorldToCamera(ArmsToCamera, SightComponent->GetSocketLocation(SightSocketName));
		// 배율 조준경은 앞뒤도 옮겨 접안렌즈를 눈 거리 ScopeEyeRelief에 둔다: 총마다 레일 위치·자세가 달라도 조준경이 똑같이 보인다
		const float EyeReliefOffset = GetEquippedOpticMesh() ? ScopeEyeRelief - SightInCamera.X : 0.f;
		ArmsToCamera.AddToTranslation(FVector(EyeReliefOffset, -SightInCamera.Y, -SightInCamera.Z) * AimBlend);
	}
	return ArmsToCamera;
}

FVector AHuntCharacter::ArmsWorldToCamera(const FTransform& ArmsToCamera, const FVector& WorldLocation) const
{
	// 월드 위치를 현재 팔 기준으로 바꾼 뒤, 이번 프레임에 둘 팔 위치(ArmsToCamera)로 카메라 기준 위치를 구한다
	return ArmsToCamera.TransformPosition(FirstPersonArms->GetComponentTransform().InverseTransformPosition(WorldLocation));
}

void AHuntCharacter::AddRecoil(const FRotator& Kick)
{
	const UWeaponDefinition* Definition = GetWeaponDefinition();
	PendingRecoil += Kick;
	RecoilToRecover += Kick * (Definition ? Definition->RecoilRecovery : 0.f);
}

void AHuntCharacter::AddWeaponKick()
{
	const UWeaponDefinition* Definition = GetWeaponDefinition();
	if (!Definition)
	{
		return;
	}

	// 카메라 기준: -X = 뒤(얼굴 쪽), Pitch + = 총구 위
	const FHuntAttachmentStats Stats = EquippedWeapon->GetAttachments()->ComputeFinalStats();
	const float KickYaw = Definition->KickYaw * Stats.HorizontalRecoil;
	KickTargetLocation.X -= Definition->KickBack * Stats.VerticalRecoil;
	KickTargetRotation += FRotator(Definition->KickPitch * Stats.VerticalRecoil, FMath::FRandRange(-KickYaw, KickYaw), 0.f);
}

void AHuntCharacter::AddCameraPunch()
{
	// 매 발 크기를 이 범위에서 무작위로 바꾼다(연사가 기계적으로 느껴지지 않게)
	constexpr float MinRandomScale = 0.8f;
	constexpr float MaxRandomScale = 1.2f;

	const UWeaponDefinition* Definition = GetWeaponDefinition();
	if (!Definition)
	{
		return;
	}

	const FHuntAttachmentStats Stats = EquippedWeapon->GetAttachments()->ComputeFinalStats();
	const float AimScale = FMath::Lerp(1.f, Definition->AimKickScale, GetAimBlend());
	const float Scale = CVarHuntCameraPunch.GetValueOnGameThread() * AimScale * FMath::FRandRange(MinRandomScale, MaxRandomScale);

	// 현재 각도의 최고점은 목표에 더한 값의 2/e²배다. DA 값이 곧 최고점이 되게 거꾸로 곱한다
	constexpr float TargetPerPeak = UE_EULERS_NUMBER * UE_EULERS_NUMBER * 0.5f;
	PunchTargetPitch += Definition->PunchPitch * Stats.VerticalRecoil * Scale * TargetPerPeak;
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
	EnhancedInput->BindAction(FireAction, ETriggerEvent::Started, this, &AHuntCharacter::StartFire);
	EnhancedInput->BindAction(FireAction, ETriggerEvent::Completed, this, &AHuntCharacter::StopFire);
	EnhancedInput->BindAction(AimAction, ETriggerEvent::Started, this, &AHuntCharacter::StartAim);
	EnhancedInput->BindAction(AimAction, ETriggerEvent::Completed, this, &AHuntCharacter::StopAim);
	EnhancedInput->BindAction(InteractAction, ETriggerEvent::Started, this, &AHuntCharacter::Interact);
	EnhancedInput->BindAction(ReloadAction, ETriggerEvent::Started, this, &AHuntCharacter::StartReload);
	EnhancedInput->BindAction(FireModeAction, ETriggerEvent::Started, this, &AHuntCharacter::ToggleFireMode);
	EnhancedInput->BindAction(HolsterAction, ETriggerEvent::Started, this, &AHuntCharacter::ToggleHolster);
	EnhancedInput->BindAction(ZeroAdjustAction, ETriggerEvent::Started, this, &AHuntCharacter::AdjustZero);
	// Started는 휠을 연속 프레임으로 굴리면 첫 칸만 잡으므로 Triggered
	EnhancedInput->BindAction(MagnificationAdjustAction, ETriggerEvent::Triggered, this, &AHuntCharacter::AdjustMagnification);
}

void AHuntCharacter::ToggleFireMode()
{
	if (EquippedWeapon && IsWeaponInHands())
	{
		EquippedWeapon->ToggleFireMode();
	}
}

void AHuntCharacter::ToggleHolster()
{
	// 동작 중에는 막으므로 넣은 상태에서 다른 동작이 끝나(FinishReload·FinishFireAction) 자세를 바꾸는 일은 없다
	if (!EquippedWeapon || WeaponAction != EHuntWeaponAction::None)
	{
		return;
	}
	const bool bDraw = IsWeaponHolstered();
	if (!bDraw)
	{
		// 조준·준비를 풀고 대기 자세로 두면 조준은 평소 속도로 풀린다. 연사와 총을 든 뒤 쏘기로 한 발사도 끊는다
		Stance = EHuntWeaponStance::Relaxed;
		bAimHeld = false;
		EquippedWeapon->StopFire();
		bFireAfterRaise = false;
	}
	WeaponAction = bDraw ? EHuntWeaponAction::Drawing : EHuntWeaponAction::Holstering;

	const float Duration = PlayWeaponActionAnims(EquippedWeapon->GetActionAnims(bDraw ? &FHuntWeaponActionAnimSet::DrawAnims : &FHuntWeaponActionAnimSet::HolsterAnims));
	// 동작 애니메이션이 없는 구성은 바로 바꾼다
	if (Duration > 0.f)
	{
		FTimerHandle HolsterTimer;
		GetWorldTimerManager().SetTimer(HolsterTimer, this, &AHuntCharacter::FinishHolsterAction, Duration);
	}
	else
	{
		FinishHolsterAction();
	}
}

void AHuntCharacter::SwapHolsteredWeapon()
{
	if (IsHolsterActionPlaying())
	{
		SetWeaponHolstered(WeaponAction == EHuntWeaponAction::Holstering);
	}
}

void AHuntCharacter::FinishHolsterAction()
{
	// 노티파이가 없거나 몽타주가 끊겨 못 받았을 때를 위해 끝에서도 바꾼다(이미 바꿨으면 그대로)
	SwapHolsteredWeapon();
	WeaponAction = EHuntWeaponAction::None;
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
	AttachFirstPersonWeapon();
	AttachBodyWeapon();
	UpdateWeaponVisibility();
	LinkWeaponAnimLayers();
}

void AHuntCharacter::AdjustZero(const FInputActionValue& Value)
{
	if (EquippedWeapon && IsWeaponInHands())
	{
		EquippedWeapon->AdjustZero(FMath::RoundToInt(Value.Get<float>()));
	}
}

float AHuntCharacter::GetZeroDistance() const
{
	return EquippedWeapon && EquippedWeapon->GetOptic() ? EquippedWeapon->GetZeroDistance() : 0.f;
}

void AHuntCharacter::AdjustMagnification(const FInputActionValue& Value)
{
	if (EquippedWeapon && Stance == EHuntWeaponStance::Aiming)
	{
		EquippedWeapon->AdjustMagnification(FMath::RoundToInt(Value.Get<float>()));
	}
}

float AHuntCharacter::GetMagnification() const
{
	return EquippedWeapon && EquippedWeapon->GetOptic() ? EquippedWeapon->GetMagnification() : 0.f;
}

void AHuntCharacter::Interact()
{
	if (FocusedInteractable)
	{
		FocusedInteractable->Interact(this);
	}
}

void AHuntCharacter::UpdateInteractFocus()
{
	UHuntInteractableComponent* Previous = FocusedInteractable;
	FocusedInteractable = FindInteractable();
	// shortcut: 바뀔 때만 알려서 오버레이 위젯이 구독하기 전(시작 첫 프레임)부터 보던 대상은 문구가 안 뜬다, 스폰이 대상을 보게 되면 BlueprintPure 게터로 위젯이 구독 직후 한 번 갱신
	if (FocusedInteractable != Previous)
	{
		OnInteractFocusChanged.Broadcast(FocusedInteractable);
	}
}

UHuntInteractableComponent* AHuntCharacter::FindInteractable() const
{
	// 카메라에서 상호작용 대상을 찾는 거리(cm)
	constexpr float InteractDistance = 250.f;

	const FVector Start = FirstPersonCamera->GetComponentLocation();
	const FVector End = Start + GetControlRotation().Vector() * InteractDistance;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HuntInteract), false, this);
	Params.AddIgnoredActor(EquippedWeapon);
	Params.AddIgnoredActor(BodyWeapon);
	FHitResult Hit;
	// 처음 맞은 것만 본다: 벽 너머 대상은 벽에 막혀 고를 수 없다
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) || !Hit.GetActor())
	{
		return nullptr;
	}
	UHuntInteractableComponent* Interactable = Hit.GetActor()->FindComponentByClass<UHuntInteractableComponent>();
	return Interactable && Interactable->bEnabled ? Interactable : nullptr;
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

void AHuntCharacter::StartFire()
{
	bFireHeld = true;
	// 볼트 조작이 끝나기 전이나 총을 넣은 동안에는 쏘지 않는다
	if (!EquippedWeapon || WeaponAction != EHuntWeaponAction::None || IsWeaponHolstered())
	{
		return;
	}
	if (Stance == EHuntWeaponStance::Relaxed)
	{
		EnterReadyStance();
	}
	// 총이 아직 내려가 있으면 다 든 뒤 FireAfterRaise에서 쏜다
	if (RelaxedAlpha > 0.f)
	{
		bFireAfterRaise = true;
		return;
	}
	EquippedWeapon->StartFire();
}

void AHuntCharacter::StopFire()
{
	bFireHeld = false;
	if (EquippedWeapon)
	{
		EquippedWeapon->StopFire();
	}
	// 기다리는 시간이 이미 지났으면 발사키를 뗀 지금 볼트 조작을 시작한다
	if (WeaponAction == EHuntWeaponAction::FirePending && !GetWorldTimerManager().IsTimerActive(FireActionDelayTimer))
	{
		StartFireAction();
	}
}

void AHuntCharacter::StartAim()
{
	// 맨손이거나 넣기·꺼내기 중에 누른 조준은 없던 것으로 한다(끝난 뒤 다시 눌러야 조준)
	if (!IsWeaponInHands())
	{
		return;
	}
	bAimHeld = true;
	// 재장전 중 누른 조준은 무시한다(끝난 뒤 다시 눌러야 조준). 볼트 조작 중이면 끝난 뒤 FinishFireAction이 조준한다
	if (WeaponAction != EHuntWeaponAction::Reloading && WeaponAction != EHuntWeaponAction::FireAction)
	{
		Stance = EHuntWeaponStance::Aiming;
	}
}

void AHuntCharacter::StopAim()
{
	// 무시한 조준(StartAim)이나 넣으면서 푼 조준(ToggleHolster)의 버튼을 뗀 것이면 자세를 바꾸지 않는다
	if (bAimHeld)
	{
		bAimHeld = false;
		EnterReadyStance();
	}
}

void AHuntCharacter::StartReload()
{
	if (!EquippedWeapon || WeaponAction == EHuntWeaponAction::Reloading || bBoltOpen || !IsWeaponInHands())
	{
		return;
	}
	// 탄창이 가득이면 재장전하지 않는다. 약실만 비었으면(볼트 조작 중이 아닐 때) 볼트 조작으로 장전만 한다
	if (EquippedWeapon->GetAmmo() >= EquippedWeapon->GetMagazineCapacity())
	{
		if (!EquippedWeapon->IsChambered() && EquippedWeapon->GetAmmo() > 0 && WeaponAction == EHuntWeaponAction::None)
		{
			StartChamberAction();
		}
		return;
	}
	CancelFireAction();
	WeaponAction = EHuntWeaponAction::Reloading;
	bFireAfterRaise = false;
	EquippedWeapon->StopFire();
	// 조준 중이면 풀고 총을 든 준비 자세로 재장전한다
	EnterReadyStance();

	bEmptyReload = EquippedWeapon->GetAmmo() == 0 && !EquippedWeapon->IsChambered();
	const float Duration = PlayWeaponActionAnims(EquippedWeapon->GetActionAnims(bEmptyReload ? &FHuntWeaponActionAnimSet::ReloadEmptyAnims : &FHuntWeaponActionAnimSet::ReloadAnims));
	// 1인칭 재장전 애니메이션이 없는 총은 바로 채운다(지금은 모든 총에 일반·빈 탄창 재장전이 있음)
	if (Duration > 0.f)
	{
		FTimerHandle ReloadTimer;
		GetWorldTimerManager().SetTimer(ReloadTimer, this, &AHuntCharacter::FinishReload, Duration);
	}
	else
	{
		FinishReload();
	}
}

void AHuntCharacter::CancelFireAction()
{
	if (WeaponAction != EHuntWeaponAction::FirePending && WeaponAction != EHuntWeaponAction::FireAction)
	{
		return;
	}
	// 볼트가 닫히기 전(AN_ChamberRound 전)이면 약실이 빈 채로 남아 재장전 뒤 다시 조작한다
	GetWorldTimerManager().ClearTimer(FireActionDelayTimer);
	GetWorldTimerManager().ClearTimer(FireActionTimer);
	WeaponAction = EHuntWeaponAction::None;
	// 3인칭 상체·총 메시는 재장전 애님이 덮어쓰고, 1인칭은 슬롯이 달라 직접 멈춘다
	FirstPersonArms->GetAnimInstance()->StopSlotAnimation(ActionBlendTime, FirstPersonFireActionSlot);
}

void AHuntCharacter::CompleteReload()
{
	if (WeaponAction == EHuntWeaponAction::Reloading && EquippedWeapon)
	{
		EquippedWeapon->Refill();
	}
}

void AHuntCharacter::FinishReload()
{
	WeaponAction = EHuntWeaponAction::None;
	// 빈 탄창 재장전 중에 이미 장전됐으면(멈치 치기 노티파이) 새 탄창에서 한 발 뺀 것이라 다시 채우지 않는다
	if (bEmptyReload && EquippedWeapon->IsChambered())
	{
		return;
	}
	// 노티파이가 없거나 재장전 몽타주가 끊겨 못 받았을 때를 위해 끝에서도 채운다(이미 찼으면 그대로)
	EquippedWeapon->Refill();
	if (EquippedWeapon->IsChambered())
	{
		return;
	}
	// 빈 탄창 재장전 애님은 노리쇠 멈춤 풀기까지 하므로 바로, 일반 재장전은 볼트 조작으로 장전한다
	if (bEmptyReload)
	{
		EquippedWeapon->ChamberRound();
	}
	else
	{
		StartChamberAction();
	}
}

void AHuntCharacter::ChamberRound()
{
	// 볼트 조작(AN_ChamberRound 0.93초)·빈 탄창 재장전(M4 멈치 치기) 중에만. 재장전이 끊은 볼트 애님은 블렌드 아웃(0.2초)해도
	// 0.93초에 못 닿는다(0.53초부터 R을 막음). 막는 시점·블렌드 시간을 바꾸면 끊긴 애님에서 장전될 수 있다
	if ((WeaponAction == EHuntWeaponAction::FireAction || WeaponAction == EHuntWeaponAction::Reloading) && EquippedWeapon)
	{
		EquippedWeapon->ChamberRound();
		bBoltOpen = false;
	}
}

void AHuntCharacter::OpenBolt()
{
	bBoltOpen = WeaponAction == EHuntWeaponAction::FireAction;
}

void AHuntCharacter::StartChamberAction()
{
	const FHuntWeaponActionAnims& FireAnims = EquippedWeapon->GetActionAnims(&FHuntWeaponActionAnimSet::FireAnims);
	// 팔이 움직이는 볼트 조작이 없는 총(M4)은 바로 장전한다
	if (!FireAnims.FirstPerson)
	{
		EquippedWeapon->ChamberRound();
		return;
	}
	PendingFireAnims = &FireAnims;
	StartFireAction();
}

void AHuntCharacter::PlayFireActionAnims(const FHuntWeaponActionAnims& Anims)
{
	// 쏜 뒤 볼트 조작을 시작하기까지 조준을 유지하는 시간(Hunt·Tarkov 약 0.5초)
	constexpr float FireActionDelay = 0.45f;

	// 총만 움직이는 발사 동작(M4 노리쇠)은 바로 재생하고 조준을 그대로 둔다
	if (!Anims.FirstPerson)
	{
		PlayWeaponActionAnims(Anims);
		EquippedWeapon->ChamberRound();
		return;
	}
	// 볼트 조작: 쏜 자세를 잠시 유지한다. 발사키를 누르고 있으면 뗄 때까지(StopFire)
	WeaponAction = EHuntWeaponAction::FirePending;
	PendingFireAnims = &Anims;
	FTimerDelegate OnDelayDone = FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (!bFireHeld)
		{
			StartFireAction();
		}
	});
	GetWorldTimerManager().SetTimer(FireActionDelayTimer, OnDelayDone, FireActionDelay, false);
}

void AHuntCharacter::StartFireAction()
{
	const float Duration = PlayWeaponActionAnims(*PendingFireAnims, FirstPersonFireActionSlot);
	WeaponAction = EHuntWeaponAction::FireAction;
	EnterReadyStance();
	GetWorldTimerManager().SetTimer(FireActionTimer, this, &AHuntCharacter::FinishFireAction, Duration);
}

void AHuntCharacter::FinishFireAction()
{
	WeaponAction = EHuntWeaponAction::None;
	bBoltOpen = false;
	// AN_ChamberRound를 빠뜨린 애님이어도 끝까지 조작했으면 장전한다(이미 장전됐으면 그대로)
	EquippedWeapon->ChamberRound();
	if (bAimHeld)
	{
		Stance = EHuntWeaponStance::Aiming;
	}
}

float AHuntCharacter::PlayWeaponActionAnims(const FHuntWeaponActionAnims& Anims, FName FirstPersonSlot)
{
	// 3인칭 총 동작의 블렌드 인(초). 몽타주가 상체를 덮는 동안 위아래 시선(AO)이 빠지므로, 위아래를 보다 들어갈 때 상체가 확 끌려오지 않게 늦춘다(12-09)
	constexpr float ThirdPersonActionBlendInTime = 0.35f;

	const float Duration = Anims.FirstPerson ? Anims.FirstPerson->GetPlayLength() : 0.f;
	// 다른 애니메이션은 1인칭 길이에 맞춰 재생 속도를 바꾼다(1인칭이 없으면 원래 속도)
	auto RateFor = [Duration](const UAnimSequenceBase* Anim) { return Duration > 0.f ? Anim->GetPlayLength() / Duration : 1.f; };

	if (Anims.FirstPerson)
	{
		FirstPersonArms->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(Anims.FirstPerson, FirstPersonSlot, ActionBlendTime, ActionBlendTime);
	}
	if (Anims.ThirdPerson)
	{
		GetMesh()->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(Anims.ThirdPerson, ThirdPersonActionSlot, ThirdPersonActionBlendInTime, ActionBlendTime, RateFor(Anims.ThirdPerson));
	}
	// shortcut: 렌즈 속 복제 총(LensWeapon)은 재생하지 않는다(재장전 중에는 조준하지 않음), 저배율 렌즈로 노리쇠가 보여 어색하면 같이 재생
	const TPair<USkeletalMeshComponent*, UAnimSequenceBase*> WeaponAnims[] = { { EquippedWeapon->GetMesh(), Anims.Weapon }, { BodyWeapon->GetMesh(), Anims.BodyWeapon },
		{ EquippedWeapon->GetSling(), Anims.Sling }, { BodyWeapon->GetSling(), Anims.BodySling } };
	for (const TPair<USkeletalMeshComponent*, UAnimSequenceBase*>& Pair : WeaponAnims)
	{
		if (Pair.Value)
		{
			Pair.Key->PlayAnimation(Pair.Value, false);
			Pair.Key->SetPlayRate(RateFor(Pair.Value));
		}
	}
	return Duration;
}
