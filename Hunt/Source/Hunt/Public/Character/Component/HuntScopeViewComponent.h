// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HuntScopeViewComponent.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMaterialParameterCollection;
class UStaticMeshComponent;

/**
 * 조준경으로 보는 화면(AHuntCharacter 소유): 배율과 조준 시야각, 렌즈 마스크, 스코프 섀도, 레티클, 렌즈 속 복제 총
 */
UCLASS()
class HUNT_API UHuntScopeViewComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// 조준 중 눈(카메라)~접안렌즈 거리(cm). 실제 조준경 아이 릴리프(S&B PM II 9cm). 모든 총·조준경이 이 거리로 조준한다
	static constexpr float ScopeEyeRelief = 9.f;
	// 조준 시 화면 중앙에 올 총의 가늠자 소켓. 조준하는 동안 팔 전체를 옮겨 이 소켓을 시선 축 위에 둔다
	static inline const FName SightSocketName = FName(TEXT("Socket_Sight"));

	// LensWeapon을 1인칭 총에 겹쳐 붙이고 렌즈 안 전용으로 설정한다. 부착물을 단 뒤에 호출
	void SetupLensWeapon();
	// 레티클 포스트프로세스에 장착된 조준경의 레티클을 넣는다(없으면 머티리얼 기본값). 부착물을 단 뒤에 호출
	void ApplyScopeReticle();

	// 화면 배율(ViewMagnification)이 총에 맞춘 배율을 부드럽게 따라가게 한다. GetAimFOV가 쓰므로 카메라 시야각을 정하기 전에 호출
	void UpdateViewMagnification(float DeltaSeconds);
	// 스코프 섀도·렌즈 마스크·렌즈 속 총을 갱신한다. 이번 프레임의 카메라와 팔·총 위치가 정해진 뒤에 호출
	void UpdateLensView(float DeltaSeconds, float AimBlend);

	// 장착된 조준경의 메시 (조준경이 없거나 Socket_Sight(접안렌즈)가 없으면 nullptr)
	const UStaticMeshComponent* GetEquippedOpticMesh() const;
	// 조준이 끝났을 때의 시야각. 조준경이 있으면 접안렌즈 원이 그 조준경의 실제 시야를 보이는 값, 없으면 AimFOV
	float GetAimFOV() const;
	// 조준이 끝났을 때 총을 그리는 시야각. 조준경이 있으면 접안렌즈 원이 화면 높이 70%가 되는 값, 없으면 AimFOV(세상과 같음)
	float GetAimFirstPersonFOV() const;

protected:
	virtual void BeginPlay() override;

	// 조준경 렌즈 마스크 MPC. 벡터 ScopeLens = (접안렌즈 중심 X 오른쪽, Y 위, 반지름, 조준 정도). 위치·반지름은 화면 중앙 원점, 화면 세로 절반 = 1
	// 조준경 머티리얼이 이 원 안을 잘라내고, 카메라 포스트프로세스가 레티클을 그린다
	UPROPERTY(EditDefaultsOnly, Category = "Camera|Aim")
	TObjectPtr<UMaterialParameterCollection> ScopeLensParameters;

	// 레티클 포스트프로세스 머티리얼(텍스처 파라미터 ReticleTexture). 시작할 때 카메라에 인스턴스로 붙이고 조준경의 Reticle을 넣는다
	UPROPERTY(EditDefaultsOnly, Category = "Camera|Aim")
	TObjectPtr<UMaterialInterface> ScopeReticleMaterial;

private:
	// 조준 시 시야각(가늠쇠 기준). 배율 있는 조준경을 달면 조준경의 실제 시야로 정한다(GetAimFOV)
	static constexpr float AimFOV = 70.f;
	// 조준을 다 했을 때 접안렌즈 유리 원의 화면 반지름(화면 세로 절반 = 1, 곧 지름 / 화면 높이). 총과 조준경에 상관없이 같은 크기로 보이게 한다
	static constexpr float ScopeLensScreenRadius = 0.7f;

	// 시선을 돌리면 조준경 그림자가 늦게 따라오게 한다
	void UpdateScopeShadow(float DeltaSeconds);
	// 접안렌즈를 1인칭 FOV로 화면에 투영해 ScopeLensParameters에 넣는다(조준경이 없으면 조준 정도 0)
	void UpdateScopeLensMask(float AimBlend);
	// 조준경에 보이는 원의 크기·경계(Objective)와 시선을 돌려 밀리는 양(Shadow)을 정한다. Objective의 RG에는 앞 렌즈의 화면 위치를 넣어 부른다
	void ComputeScopeShadow(const FLinearColor& Lens, float EyepieceDistance, FLinearColor& Objective, FLinearColor& Shadow) const;
	// 렌즈 속 복제 총을 앞 렌즈에서 본 모습으로: 앞 렌즈를 눈 위치에, 조준경 축을 레티클 중심 방향에 맞춘다(흔들림·킥이 있어도 가늠쇠가 레티클에 대해 제자리)
	void UpdateLensWeaponView();
	// 실제로 그려지는 시점(월드): 카메라 컴포넌트 + 카메라 펀치. 화면 위치를 계산할 때 쓴다
	FTransform GetViewTransform() const;
	// 카메라 앞 Distance(cm) 거리의 1cm가 화면에서 몇 "화면 세로 절반"인지. 총은 1인칭 FOV로 그려지므로 그 FOV로 잰다
	float GetScreenPerCm(float Distance) const;
	// 조준경 앞 렌즈 중심(월드): 접안렌즈 광축(Socket_Sight)을 따라 메시 앞 끝까지 간 점. 조준경 메시는 +Y가 앞이다
	static FVector GetScopeObjectiveLocation(const UStaticMeshComponent& OpticMesh);

	// 지금 화면에 보이는 조준경 배율. 휠로 바꾼 배율(AHuntWeapon::GetMagnification)을 따라간다
	float ViewMagnification = 1.f;

	// 카메라 포스트프로세스에 붙인 레티클 머티리얼 인스턴스
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ScopeReticleInstance;

	// 조준경에 보이는 원이 밀린 정도(X 오른쪽, Y 위, 평소 렌즈 반지름 = 1). 배율별 민감도를 곱하기 전
	FVector2D ScopeShadowShift = FVector2D::ZeroVector;
	FVector2D ScopeShadowShiftVelocity = FVector2D::ZeroVector;
};
