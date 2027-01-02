// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Component/HuntScopeViewComponent.h"
#include "Character/HuntCharacter.h"
#include "Character/Component/HuntWeaponEquipComponent.h"
#include "Character/Component/HuntWeaponMotionComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Weapon/HuntWeapon.h"
#include "Weapon/Attachment/Data/OpticAttachmentDefinition.h"
#include "Weapon/Attachment/WeaponAttachmentComponent.h"

void UHuntScopeViewComponent::BeginPlay()
{
	Super::BeginPlay();

	if (ScopeReticleMaterial)
	{
		ScopeReticleInstance = UMaterialInstanceDynamic::Create(ScopeReticleMaterial, this);
		GetOwner<AHuntCharacter>()->GetFirstPersonCamera()->PostProcessSettings.AddBlendable(ScopeReticleInstance, 1.f);
	}
}

void UHuntScopeViewComponent::SetupLensWeapon()
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	AHuntWeapon* LensWeapon = Character->GetWeaponEquip()->GetLensWeapon();

	// 1인칭 총에 붙여 같이 움직인다(앞 렌즈 시점·조준경 축 보정은 UpdateLensWeaponView). 1인칭이 아닌 보통 물체라 세상 FOV로 그려져,
	// 렌즈로 본 것처럼 배율만큼 확대되고 고배율에서는 총열이 렌즈 원 밖으로 벗어난다
	LensWeapon->AttachToComponent(Character->GetEquippedWeapon()->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);

	// 조준경 자체는 렌즈 안을 가리므로, 끈은 버클이 렌즈 아래쪽에 걸려 보이므로 그리지 않는다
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

void UHuntScopeViewComponent::ApplyScopeReticle()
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
	const UOpticAttachmentDefinition* Optic = GetOwner<AHuntCharacter>()->GetEquippedWeapon()->GetOptic();
	if (Optic && Optic->Reticle)
	{
		ScopeReticleInstance->SetTextureParameterValue(ScopeReticleTextureName, Optic->Reticle);
		ScopeReticleInstance->SetScalarParameterValue(ReticleRadiusMilName, Optic->ReticleRadiusMil);
	}
}

void UHuntScopeViewComponent::UpdateViewMagnification(float DeltaSeconds)
{
	// 휠로 배율을 바꿨을 때 화면이 따라가는 속도. 높을수록 빨리 바뀐다
	constexpr float MagnificationInterpSpeed = 15.f;

	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	const AHuntWeapon* EquippedWeapon = Character->GetEquippedWeapon();
	if (!EquippedWeapon)
	{
		return;
	}
	// 조준하지 않는 동안에는 바로 맞춰 둬서, 조준을 시작할 때 배율이 움직이지 않는다
	// 로그로 보간해 올릴 때와 내릴 때 빠르기가 같게 느껴진다
	const float Target = EquippedWeapon->GetMagnification();
	ViewMagnification = Character->GetAimBlend() > 0.f
		? FMath::Exp(FMath::FInterpTo(FMath::Loge(ViewMagnification), FMath::Loge(Target), DeltaSeconds, MagnificationInterpSpeed))
		: Target;
}

void UHuntScopeViewComponent::UpdateLensView(float DeltaSeconds, float AimBlend)
{
	UpdateScopeShadow(DeltaSeconds);
	UpdateScopeLensMask(AimBlend);
	UpdateLensWeaponView();
}

void UHuntScopeViewComponent::UpdateScopeShadow(float DeltaSeconds)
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
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	const FRotator Look = Character->GetWeaponMotion()->GetPlayerLookDelta();
	const float TanHalfVertical = Character->GetTanHalfVerticalFOV(Character->GetFirstPersonCamera()->FieldOfView);
	const FVector2D ScreenSpeed = FVector2D(FMath::DegreesToRadians(Look.Yaw), FMath::DegreesToRadians(Look.Pitch)) / (TanHalfVertical * DeltaSeconds);

	// 총 흔들림처럼 돌린 반대쪽으로 밀린다
	const FVector2D Target = (ScreenSpeed * -ShiftPerScreenSpeed).GetClampedToMaxSize(MaxShift);
	// 감쇠 1(임계 감쇠): 방향을 바꿔도 속도가 부드럽게 이어지고, 떨지 않고 한 번에 돌아온다
	FMath::SpringDamper(ScopeShadowShift, ScopeShadowShiftVelocity, Target, FVector2D::ZeroVector, DeltaSeconds, ShiftAngularSpeed / UE_TWO_PI, 1.f);
}

void UHuntScopeViewComponent::UpdateScopeLensMask(float AimBlend)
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
	if (OpticMesh)
	{
		// 카메라 기준(X 앞, Y 오른쪽, Z 위). 1인칭 Scale은 카메라 쪽으로 누르기만 해서 화면 위치는 같다
		const FTransform CameraTransform = GetViewTransform();
		const FVector Eyepiece = CameraTransform.InverseTransformPosition(OpticMesh->GetSocketLocation(SightSocketName));
		const FVector ObjectiveInCamera = CameraTransform.InverseTransformPosition(GetScopeObjectiveLocation(*OpticMesh));
		if (Eyepiece.X > KINDA_SMALL_NUMBER && ObjectiveInCamera.X > KINDA_SMALL_NUMBER)
		{
			// 화면 중앙 원점, 화면 세로 절반 = 1인 단위. 가로 비율은 머티리얼이 ViewSize로 맞춘다
			const float CmToHalfHeight = GetScreenPerCm(Eyepiece.X);
			Lens = FLinearColor(Eyepiece.Y * CmToHalfHeight, Eyepiece.Z * CmToHalfHeight, GetOwner<AHuntCharacter>()->GetEquippedWeapon()->GetOptic()->EyepieceRadius * CmToHalfHeight, AimBlend);
			const float ObjectiveCmToHalfHeight = GetScreenPerCm(ObjectiveInCamera.X);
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

void UHuntScopeViewComponent::ComputeScopeShadow(const FLinearColor& Lens, float EyepieceDistance, FLinearColor& Objective, FLinearColor& Shadow) const
{
	// 눈에 들어오는 빛줄기의 지름(mm, 앞 렌즈 지름 ÷ 배율)이 이보다 작으면 그림자가 가장 예민하다
	constexpr float SharpExitPupil = 2.5f;
	// 그림자 경계의 흐린 폭(보이는 원 반지름 = 1). 저배율은 흐리고 고배율은 또렷하다
	constexpr float BlurryShadowWidth = 0.2f;
	constexpr float SharpShadowWidth = 0.08f;

	const UOpticAttachmentDefinition* Optic = GetOwner<AHuntCharacter>()->GetEquippedWeapon()->GetOptic();
	// 접안렌즈가 정해진 눈 거리보다 가까워지면(발사 킥) 렌즈가 커지는 만큼 다는 아니고 제곱근만큼 보이는 원도 넓어진다. 나머지는 검은 링이 된다
	// B는 기준 크기다. M_ScopeReticle이 이보다 12% 작게 그려 평소에도 검은 테두리가 보인다
	Objective.B = Optic->EyepieceRadius * GetScreenPerCm(FMath::Max(EyepieceDistance, ScopeEyeRelief))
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

void UHuntScopeViewComponent::UpdateLensWeaponView()
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	AHuntWeapon* LensWeapon = Character->GetWeaponEquip()->GetLensWeapon();
	if (!LensWeapon)
	{
		return;
	}

	const FTransform WeaponTransform = Character->GetEquippedWeapon()->GetMesh()->GetComponentTransform();
	const UStaticMeshComponent* OpticMesh = GetEquippedOpticMesh();
	if (!OpticMesh)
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
		const float ScreenPerCm = GetScreenPerCm(Eyepiece.X);
		const float WorldTanHalfVertical = Character->GetTanHalfVerticalFOV(Character->GetFirstPersonCamera()->FieldOfView);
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

FTransform UHuntScopeViewComponent::GetViewTransform() const
{
	const UCameraComponent* Camera = GetOwner<AHuntCharacter>()->GetFirstPersonCamera();
	FTransform Offset;
	float FOVOffset;
	Camera->GetAdditiveOffset(Offset, FOVOffset);
	return Offset * Camera->GetComponentTransform();
}

float UHuntScopeViewComponent::GetScreenPerCm(float Distance) const
{
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	return 1.f / (Distance * Character->GetTanHalfVerticalFOV(Character->GetFirstPersonCamera()->FirstPersonFieldOfView));
}

const UStaticMeshComponent* UHuntScopeViewComponent::GetEquippedOpticMesh() const
{
	const AHuntWeapon* EquippedWeapon = GetOwner<AHuntCharacter>()->GetEquippedWeapon();
	return EquippedWeapon && EquippedWeapon->GetOptic() ? EquippedWeapon->GetAttachments()->FindAttachmentSocketMesh(EHuntAttachmentSlot::Optic, SightSocketName) : nullptr;
}

FVector UHuntScopeViewComponent::GetScopeObjectiveLocation(const UStaticMeshComponent& OpticMesh)
{
	FVector Local = OpticMesh.GetSocketTransform(SightSocketName, RTS_Component).GetLocation();
	Local.Y = OpticMesh.GetStaticMesh()->GetBoundingBox().Max.Y;
	return OpticMesh.GetComponentTransform().TransformPosition(Local);
}

float UHuntScopeViewComponent::GetAimFOV() const
{
	if (!GetEquippedOpticMesh())
	{
		return AimFOV;
	}
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	// 렌즈 원(화면 반지름 ScopeLensScreenRadius) 가장자리가 실제 시야의 반각을 보이게: tan(세로 반각) × 렌즈 반지름 = 시야 절반 / 100m. FOV는 MaintainYFOV라 가로 값으로 돌려준다
	const float TanHalfVertical = (Character->GetEquippedWeapon()->GetOptic()->GetFieldOfViewAt100m(ViewMagnification) * 0.5f / 100.f) / ScopeLensScreenRadius;
	return FMath::RadiansToDegrees(2.f * FMath::Atan(TanHalfVertical * Character->GetFirstPersonCamera()->AspectRatio));
}

float UHuntScopeViewComponent::GetAimFirstPersonFOV() const
{
	if (!GetEquippedOpticMesh())
	{
		return AimFOV;
	}
	const AHuntCharacter* Character = GetOwner<AHuntCharacter>();
	// 조준 정렬이 접안렌즈를 눈 거리 ScopeEyeRelief에 두므로, 그 거리에서 렌즈가 화면 반지름 ScopeLensScreenRadius가 되는 FOV
	const float TanHalfVertical = Character->GetEquippedWeapon()->GetOptic()->EyepieceRadius / (ScopeEyeRelief * ScopeLensScreenRadius);
	return FMath::RadiansToDegrees(2.f * FMath::Atan(TanHalfVertical * Character->GetFirstPersonCamera()->AspectRatio));
}
