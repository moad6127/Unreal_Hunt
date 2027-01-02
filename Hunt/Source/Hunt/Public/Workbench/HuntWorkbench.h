// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Weapon/Data/WeaponTypes.h"
#include "Weapon/HuntWeapon.h"
#include "HuntWorkbench.generated.h"

class AHuntCharacter;
class UCameraComponent;
class UStaticMeshComponent;
class UHuntWorkbenchWidget;

/**
 * 허브 작업대. 들어가면 카메라가 작업대 위의 총으로 옮겨 가고, 고르는 동안은 작업대 총만 바꾼다. 나갈 때 캐릭터에 한 번 적용한다(Docs/WorkbenchPlan.md)
 */
UCLASS()
class HUNT_API AHuntWorkbench : public AActor
{
	GENERATED_BODY()

public:
	AHuntWorkbench();

	// 고른 총을 캐릭터에게 들려 주고 원래 시점과 조작으로 돌아간다
	void Exit();

	// 작업대 총의 구성이 바뀔 때마다 알린다. 화면은 이 알림으로만 다시 그린다
	FSimpleMulticastDelegate OnLoadoutChanged;

	const TArray<TObjectPtr<UWeaponDefinition>>& GetWeapons() const { return Weapons; }

	// 지금 작업대 총에 실제로 달린 상태
	const FHuntWeaponLoadout& GetLoadout() const { return Loadout; }

	// 그 칸에서 지금 고를 수 있는 부착물. nullptr = 비우기(비울 수 있는 칸만)
	TArray<UAttachmentDefinition*> GetParts(EHuntAttachmentSlot Slot) const;

	// 그 칸의 부착물 중 태그가 모자라 지금 못 다는 것과 모자란 태그. 다른 총 전용 부착물(Weapon.M4 등이 없음)도 들어 있다
	TMap<UAttachmentDefinition*, FGameplayTagContainer> GetLockedParts(EHuntAttachmentSlot Slot) const;

	// 총을 바꾼다. 전에 작업대에서 만졌던 총이면 그때 구성, 아니면 출고 상태
	void SelectWeapon(UWeaponDefinition* Weapon);

	// Part가 nullptr이면 그 칸을 비운다
	void SelectPart(EHuntAttachmentSlot Slot, UAttachmentDefinition* Part);
	void SelectAmmo(UAmmoDefinition* Ammo);

	// 들어올 때 들고 있던 총과 구성으로 되돌린다
	void RevertLoadout();

	// 고르기 전에 작업대 총에만 달아 본다. 구성(GetLoadout)과 보는 곳은 바뀌지 않는다
	void PreviewPart(EHuntAttachmentSlot Slot, UAttachmentDefinition* Part);
	void PreviewAmmo(UAmmoDefinition* Ammo);
	void EndPreview();

	// 고른 구성의 수치와, 지금 달아 본 상태의 수치(달아 보는 중이 아니면 둘이 같다)
	const FHuntWeaponStats& GetStats() const { return Stats; }
	FHuntWeaponStats GetPreviewStats() const { return BenchWeapon->GetStats(); }

	// 스탯을 막대 대신 숫자 표로 보는지. 화면은 들어올 때마다 새로 만들어지므로 고른 보기를 여기 둔다
	bool bShowStatDetails = false;

	// PreviewedSlot에 달아 본 것 때문에 다른 칸에서 빠지는 부품. 총몸에 딸린 기본 부품은 총몸과 함께 바뀌는 것이라 뺀다
	TArray<UAttachmentDefinition*> GetLostParts(EHuntAttachmentSlot PreviewedSlot) const;

	// 그 칸의 부품을 화면 가운데에 크게 본다. 비어 있으면 총 전체를 본다
	void ViewSlot(TOptional<EHuntAttachmentSlot> Slot);
	TOptional<EHuntAttachmentSlot> GetViewedSlot() const { return ViewedSlot; }

	// 화면에서 끈 거리(픽셀)만큼 총을 돌린다. 지금 화면 가운데에 보이는 곳을 중심으로 돈다
	void RotateWeapon(const FVector2D& Drag);

	// 휠 칸 수만큼 확대(+)·축소(-). 커서가 가리키는 곳은 화면에서 그 자리에 남는다
	// Cursor = 화면 가운데에서 커서까지(오른쪽·위가 +), 화면 높이의 절반을 1로 센다
	void ZoomView(float Steps, const FVector2D& Cursor);

protected:
	virtual void BeginPlay() override;
	// 쓰는 동안만 돈다: 보려는 곳과 크기로 부드럽게 바꾼다
	virtual void Tick(float DeltaSeconds) override;

	// 작업대에서 총을 보는 카메라. 움직이지 않고 시야각만 바뀐다. 다른 부위를 볼 때는 총이 움직인다
	UPROPERTY(VisibleAnywhere, Category = "Workbench")
	TObjectPtr<UCameraComponent> Camera;

	// 총이 놓이는 거리와 처음 방향. 총열은 이 컴포넌트의 +Y를 향한다
	UPROPERTY(VisibleAnywhere, Category = "Workbench")
	TObjectPtr<USceneComponent> WeaponPivot;

	// E를 누를 작업대 메시 액터들. 그 액터의 Interactable을 구독한다
	UPROPERTY(EditInstanceOnly, Category = "Workbench")
	TArray<TObjectPtr<AActor>> InteractActors;

	// 쓰는 동안 숨기는 액터: 평소 놓여 있는 장식 총, 한쪽만 비추는 조명
	UPROPERTY(EditInstanceOnly, Category = "Workbench")
	TArray<TObjectPtr<AActor>> ActorsHiddenInUse;

	// 작업대에서 고를 수 있는 총
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	TArray<TObjectPtr<UWeaponDefinition>> Weapons;

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	TSubclassOf<UHuntWorkbenchWidget> WidgetClass;

	// 들어갈 때 카메라가 옮겨 가는 시간(초)
	UPROPERTY(EditDefaultsOnly, Category = "Workbench", meta = (ClampMin = "0.0"))
	float CameraBlendTime = 0.4f;

	// 1픽셀 끌 때 총이 도는 각도(도)
	UPROPERTY(EditDefaultsOnly, Category = "Workbench", meta = (ClampMin = "0.0"))
	float RotateSpeed = 0.18f;

	// 휠 한 칸에 화면에 담기는 폭이 줄어드는 비율
	UPROPERTY(EditDefaultsOnly, Category = "Workbench", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float ZoomStep = 0.12f;

	// 확대·축소하고 다른 부위로 옮겨 가는 빠르기. 클수록 빠르다
	UPROPERTY(EditDefaultsOnly, Category = "Workbench", meta = (ClampMin = "0.1"))
	float ViewInterpSpeed = 7.f;

	// 화면에 담는 폭: 총 전체 길이의 몇 배
	UPROPERTY(EditDefaultsOnly, Category = "Workbench", meta = (ClampMin = "1.0"))
	float WeaponViewScale = 1.35f;

	// 부위를 볼 때 화면에 담는 폭: 부품 길이의 몇 배
	UPROPERTY(EditDefaultsOnly, Category = "Workbench", meta = (ClampMin = "1.0"))
	float PartViewScale = 1.7f;

	// 가장 크게 확대했을 때 화면에 담기는 폭(cm). 작은 부품도 이보다 가까이 보지 않는다
	UPROPERTY(EditDefaultsOnly, Category = "Workbench", meta = (ClampMin = "1.0"))
	float MinViewWidth = 30.f;

	// 왼쪽 목록에 가리지 않게 총을 오른쪽으로 비키는 정도(화면 폭의 절반에 대한 비율)
	UPROPERTY(EditDefaultsOnly, Category = "Workbench", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float ViewShift = 0.1f;

private:
	UFUNCTION()
	void Enter(AHuntCharacter* Interactor);

	// 지금 구성에서 그 칸만 바꾼 것. Part가 nullptr이면 그 칸을 비운다
	FHuntWeaponLoadout MakeLoadoutWith(EHuntAttachmentSlot Slot, UAttachmentDefinition* Part) const;
	FHuntWeaponLoadout MakeLoadoutWith(UAmmoDefinition* Ammo) const;

	// 작업대 총을 이 로드아웃대로 조립하고, 실제로 달린 결과를 Loadout에 둔 뒤 알린다
	void BuildWeapon(const FHuntWeaponLoadout& NewLoadout);
	void SpawnWeapon(UWeaponDefinition* Definition);

	// 작업대를 쓰는 동안의 모습: 이 액터의 조명을 켜고 ActorsHiddenInUse를 숨긴다
	void SetInUse(bool bInUse);

	// 총과 달린 부품을 모두 담는 상자(총 기준)
	FBox GetWeaponBox() const;

	// 부품 하나를 담는 상자(총 기준)
	FBox GetPartBox(const UStaticMeshComponent& Part) const;

	// 상자를 화면에 담는 폭의 절반(cm). 높은 부품(탄창·손잡이)은 높이가 화면에 들어오게 폭으로 바꿔 센다
	static float GetViewHalfWidth(const FBox& Box);

	// 총 전체보다 넓지 않고 MinViewWidth보다 좁지 않게 한다
	float ClampViewZoom(float Zoom) const;

	// 조립한 총의 크기와 가운데를 잰다. 총 길이가 바뀌어도 지금 보이는 크기는 그대로다
	void MeasureWeapon();

	// 보는 칸에 맞춰 보려는 곳과 크기를 정한다. 휠로 확대해 둔 화면은 그대로 둔다
	void UpdateViewTarget();

	// 보는 곳이 화면 가운데에 오게 총을 놓고 시야각을 맞춘다
	void UpdateView();

	// 작업대를 쓰는 캐릭터. 아무도 없으면 nullptr
	UPROPERTY(Transient)
	TObjectPtr<AHuntCharacter> User;

	UPROPERTY(Transient)
	TObjectPtr<AHuntWeapon> BenchWeapon;

	UPROPERTY(Transient)
	TObjectPtr<UHuntWorkbenchWidget> Widget;

	UPROPERTY(Transient)
	FHuntWeaponLoadout Loadout;

	// Loadout대로 조립한 총의 수치
	FHuntWeaponStats Stats;

	// 들어올 때의 구성
	UPROPERTY(Transient)
	FHuntWeaponLoadout EnteredLoadout;

	// 총마다 마지막 구성. 맵을 나가면 사라진다
	UPROPERTY(Transient)
	TMap<TObjectPtr<UWeaponDefinition>, FHuntWeaponLoadout> SavedLoadouts;

	// 프로젝트의 부착물 전체
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAttachmentDefinition>> AllParts;

	// 끌어서 돌린 각도(도). X = 좌우, Y = 위아래
	FVector2D DragAngles = FVector2D::ZeroVector;
	float CameraDistance = 100.f;

	// 화면은 가로로 길다. 높이를 폭으로 바꿔 셀 때 쓴다(Camera의 화면비와 같다)
	static constexpr float ScreenAspect = 16.f / 9.f;

	// 크게 보는 칸. 비어 있으면 총 전체를 보거나 휠로 자유롭게 보는 중
	TOptional<EHuntAttachmentSlot> ViewedSlot;

	// 화면 가운데에 오는 곳(총 기준). 총은 이 점을 중심으로 돈다
	FVector ViewCenter = FVector::ZeroVector;
	FVector TargetViewCenter = FVector::ZeroVector;

	// 총 전체의 가운데(총 기준)와, 총 전체를 볼 때 화면에 담는 폭의 절반(cm)
	FVector WeaponCenter = FVector::ZeroVector;
	float WeaponViewHalfWidth = 50.f;

	// 화면에 담는 폭(총 전체를 볼 때가 1). 작을수록 확대
	float ViewZoom = 1.f;
	float TargetViewZoom = 1.f;
};
