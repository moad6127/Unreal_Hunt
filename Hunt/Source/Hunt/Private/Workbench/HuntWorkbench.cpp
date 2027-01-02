// Fill out your copyright notice in the Description page of Project Settings.


#include "Workbench/HuntWorkbench.h"
#include "Camera/CameraComponent.h"
#include "Character/HuntCharacter.h"
#include "Character/Component/HuntWeaponActionComponent.h"
#include "Character/Component/HuntWeaponEquipComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/HuntInteractableComponent.h"
#include "UI/HuntHUD.h"
#include "UI/Workbench/HuntWorkbenchWidget.h"
#include "Weapon/Attachment/Data/ChassisAttachmentDefinition.h"
#include "Weapon/Attachment/WeaponAttachmentComponent.h"
#include "Weapon/Data/WeaponDefinition.h"

AHuntWorkbench::AHuntWorkbench()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetRootComponent());

	WeaponPivot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponPivot"));
	WeaponPivot->SetupAttachment(GetRootComponent());
}

void AHuntWorkbench::BeginPlay()
{
	Super::BeginPlay();

	SetInUse(false);
	CameraDistance = FVector::DotProduct(WeaponPivot->GetComponentLocation() - Camera->GetComponentLocation(), Camera->GetForwardVector());

	// 들어갈 때 멈칫하지 않게 미리 불러 둔다
	UAssetManager& AssetManager = UAssetManager::Get();
	TArray<FPrimaryAssetId> PartIds;
	AssetManager.GetPrimaryAssetIdList(UAttachmentDefinition::StaticClass()->GetFName(), PartIds);
	for (const FPrimaryAssetId& PartId : PartIds)
	{
		if (UAttachmentDefinition* Part = Cast<UAttachmentDefinition>(AssetManager.GetPrimaryAssetPath(PartId).TryLoad()))
		{
			AllParts.Add(Part);
		}
	}

	for (const AActor* InteractActor : InteractActors)
	{
		if (UHuntInteractableComponent* Interactable = InteractActor ? InteractActor->FindComponentByClass<UHuntInteractableComponent>() : nullptr)
		{
			Interactable->OnInteract.AddDynamic(this, &AHuntWorkbench::Enter);
		}
	}
}

void AHuntWorkbench::Enter(AHuntCharacter* Interactor)
{
	APlayerController* PlayerController = Interactor->GetController<APlayerController>();
	// 총 동작 중에는 나갈 때 로드아웃을 적용할 수 없다(UHuntWeaponEquipComponent::ApplyLoadout)
	if (User || !PlayerController || !WidgetClass || !Interactor->GetWeaponEquip()->GetLoadout().Weapon || Interactor->GetWeaponAction()->IsWeaponActionPlaying())
	{
		return;
	}
	User = Interactor;

	DragAngles = FVector2D::ZeroVector;
	BuildWeapon(User->GetWeaponEquip()->GetLoadout());
	EnteredLoadout = Loadout;
	ViewSlot(NullOpt);
	ViewCenter = TargetViewCenter;
	ViewZoom = TargetViewZoom;
	UpdateView();
	SetActorTickEnabled(true);
	SetInUse(true);

	User->SetAtWorkbench(true);
	if (AHuntHUD* HUD = PlayerController->GetHUD<AHuntHUD>())
	{
		HUD->SetGameplayUIVisible(false);
	}
	PlayerController->SetViewTargetWithBlend(this, CameraBlendTime);

	Widget = CreateWidget<UHuntWorkbenchWidget>(PlayerController, WidgetClass);
	Widget->Open(this);
	Widget->AddToViewport();
	// 누르고 있던 이동·조준·발사 키를 뗀 것으로 처리한다. 화면(위젯)만 입력을 받아 이동·발사 키는 게임에 가지 않는다
	PlayerController->FlushPressedKeys();
	PlayerController->SetInputMode(FInputModeUIOnly());
	PlayerController->SetShowMouseCursor(true);
}

void AHuntWorkbench::Exit()
{
	if (!User)
	{
		return;
	}
	Widget->RemoveFromParent();
	Widget = nullptr;
	SetActorTickEnabled(false);
	BenchWeapon->Destroy();
	BenchWeapon = nullptr;
	SetInUse(false);

	User->GetWeaponEquip()->ApplyLoadout(Loadout);
	User->SetAtWorkbench(false);

	APlayerController* PlayerController = User->GetController<APlayerController>();
	if (AHuntHUD* HUD = PlayerController->GetHUD<AHuntHUD>())
	{
		HUD->SetGameplayUIVisible(true);
	}
	// 옮겨 가는 동안에는 1인칭 팔이 옆에서 보이므로 바로 바꾼다
	PlayerController->SetViewTarget(User);
	PlayerController->SetInputMode(FInputModeGameOnly());
	PlayerController->SetShowMouseCursor(false);
	User = nullptr;
}

TArray<UAttachmentDefinition*> AHuntWorkbench::GetParts(EHuntAttachmentSlot Slot) const
{
	const UWeaponAttachmentComponent* Attachments = BenchWeapon->GetAttachments();
	TArray<UAttachmentDefinition*> Parts;
	if (Attachments->CanEmptySlot(Slot))
	{
		Parts.Add(nullptr);
	}
	for (UAttachmentDefinition* Part : AllParts)
	{
		if (Part->Slot == Slot && Attachments->CanEquip(Part))
		{
			Parts.Add(Part);
		}
	}
	return Parts;
}

TMap<UAttachmentDefinition*, FGameplayTagContainer> AHuntWorkbench::GetLockedParts(EHuntAttachmentSlot Slot) const
{
	TMap<UAttachmentDefinition*, FGameplayTagContainer> LockedParts;
	for (UAttachmentDefinition* Part : AllParts)
	{
		if (Part->Slot == Slot)
		{
			const FGameplayTagContainer MissingTags = BenchWeapon->GetAttachments()->GetMissingTags(Part);
			if (!MissingTags.IsEmpty())
			{
				LockedParts.Add(Part, MissingTags);
			}
		}
	}
	return LockedParts;
}

void AHuntWorkbench::SelectWeapon(UWeaponDefinition* Weapon)
{
	SavedLoadouts.Add(Loadout.Weapon, Loadout);
	const FHuntWeaponLoadout* Saved = SavedLoadouts.Find(Weapon);
	BuildWeapon(Saved ? *Saved : Weapon->MakeDefaultLoadout());
	ViewSlot(NullOpt);
}

void AHuntWorkbench::SelectPart(EHuntAttachmentSlot Slot, UAttachmentDefinition* Part)
{
	BuildWeapon(MakeLoadoutWith(Slot, Part));
}

void AHuntWorkbench::SelectAmmo(UAmmoDefinition* Ammo)
{
	BuildWeapon(MakeLoadoutWith(Ammo));
}

void AHuntWorkbench::RevertLoadout()
{
	SavedLoadouts.Add(Loadout.Weapon, Loadout);
	BuildWeapon(EnteredLoadout);
	ViewSlot(NullOpt);
}

void AHuntWorkbench::PreviewPart(EHuntAttachmentSlot Slot, UAttachmentDefinition* Part)
{
	BenchWeapon->GetAttachments()->EquipLoadout(MakeLoadoutWith(Slot, Part));
}

void AHuntWorkbench::PreviewAmmo(UAmmoDefinition* Ammo)
{
	BenchWeapon->GetAttachments()->EquipLoadout(MakeLoadoutWith(Ammo));
}

void AHuntWorkbench::EndPreview()
{
	BenchWeapon->GetAttachments()->EquipLoadout(Loadout);
}

TArray<UAttachmentDefinition*> AHuntWorkbench::GetLostParts(EHuntAttachmentSlot PreviewedSlot) const
{
	const UChassisAttachmentDefinition* Chassis = Cast<UChassisAttachmentDefinition>(Loadout.Attachments.FindRef(EHuntAttachmentSlot::Chassis));
	TArray<UAttachmentDefinition*> LostParts;
	for (const TPair<EHuntAttachmentSlot, TObjectPtr<UAttachmentDefinition>>& Pair : Loadout.Attachments)
	{
		const bool bLost = Pair.Key != PreviewedSlot && BenchWeapon->GetAttachments()->GetEquippedAttachment(Pair.Key) != Pair.Value;
		if (bLost && !(Chassis && Chassis->FindDefaultPart(Pair.Key) == Pair.Value))
		{
			LostParts.Add(Pair.Value);
		}
	}
	return LostParts;
}

FHuntWeaponLoadout AHuntWorkbench::MakeLoadoutWith(EHuntAttachmentSlot Slot, UAttachmentDefinition* Part) const
{
	FHuntWeaponLoadout NewLoadout = Loadout;
	if (Part)
	{
		NewLoadout.Attachments.Add(Slot, Part);
	}
	else
	{
		NewLoadout.Attachments.Remove(Slot);
	}
	return NewLoadout;
}

FHuntWeaponLoadout AHuntWorkbench::MakeLoadoutWith(UAmmoDefinition* Ammo) const
{
	FHuntWeaponLoadout NewLoadout = Loadout;
	NewLoadout.Ammo = Ammo;
	return NewLoadout;
}

void AHuntWorkbench::BuildWeapon(const FHuntWeaponLoadout& NewLoadout)
{
	if (!BenchWeapon || BenchWeapon->Definition != NewLoadout.Weapon)
	{
		SpawnWeapon(NewLoadout.Weapon);
	}
	BenchWeapon->GetAttachments()->EquipLoadout(NewLoadout);
	Loadout = BenchWeapon->GetAttachments()->MakeLoadout();
	Stats = BenchWeapon->GetStats();
	MeasureWeapon();
	UpdateViewTarget();
	OnLoadoutChanged.Broadcast();
}

void AHuntWorkbench::SpawnWeapon(UWeaponDefinition* Definition)
{
	if (BenchWeapon)
	{
		BenchWeapon->Destroy();
	}
	BenchWeapon = GetWorld()->SpawnActorDeferred<AHuntWeapon>(AHuntWeapon::StaticClass(), FTransform::Identity, this);
	BenchWeapon->Definition = Definition; // OnConstruction(FinishSpawning)에서 메시가 적용되도록 먼저 설정
	BenchWeapon->FinishSpawning(FTransform::Identity);
	// 멜빵끈 모양은 캐릭터가 재생하는 넣기·꺼내기 애님이 정하므로 작업대에서는 숨긴다
	BenchWeapon->GetSling()->SetVisibility(false);
}

void AHuntWorkbench::SetInUse(bool bInUse)
{
	ForEachComponent<ULightComponent>(false, [bInUse](ULightComponent* Light) { Light->SetVisibility(bInUse); });
	for (AActor* Actor : ActorsHiddenInUse)
	{
		if (Actor)
		{
			Actor->SetActorHiddenInGame(bInUse);
		}
	}
}

void AHuntWorkbench::RotateWeapon(const FVector2D& Drag)
{
	// 총을 위아래로 뒤집지 않는 한계(도)
	constexpr float MaxPitch = 80.f;

	DragAngles -= Drag * RotateSpeed;
	DragAngles.Y = FMath::Clamp(DragAngles.Y, -MaxPitch, MaxPitch);
}

void AHuntWorkbench::ViewSlot(TOptional<EHuntAttachmentSlot> Slot)
{
	ViewedSlot = Slot;
	TargetViewZoom = 1.f;
	UpdateViewTarget();
}

void AHuntWorkbench::ZoomView(float Steps, const FVector2D& Cursor)
{
	const float PreviousZoom = TargetViewZoom;
	TargetViewZoom = ClampViewZoom(TargetViewZoom * FMath::Pow(1.f - ZoomStep, Steps));
	ViewedSlot.Reset();

	// 보는 곳이 총 전체의 가운데에서 화면 가로·세로로 벗어난 거리(cm)
	const FVector Right = BenchWeapon->GetActorQuat().UnrotateVector(Camera->GetRightVector());
	const FVector Up = BenchWeapon->GetActorQuat().UnrotateVector(Camera->GetUpVector());
	const FVector Offset = TargetViewCenter - WeaponCenter;
	FVector2D ScreenOffset(Offset | Right, Offset | Up);

	// 화면에 담는 폭이 줄어든 만큼 커서 쪽으로 옮겨야 커서 아래의 것이 그 자리에 남는다. 보는 곳은 화면 가운데에서 ViewShift만큼 오른쪽에 있다
	const float HalfHeight = WeaponViewHalfWidth / ScreenAspect;
	ScreenOffset += FVector2D(Cursor.X - ViewShift * ScreenAspect, Cursor.Y) * HalfHeight * (PreviousZoom - TargetViewZoom);
	// 총 전체를 볼 때의 화면 밖으로는 나가지 않는다. 끝까지 축소하면 총이 가운데로 돌아온다
	const FVector2D Limit = FVector2D(WeaponViewHalfWidth, HalfHeight) * (1.f - TargetViewZoom);
	ScreenOffset = FVector2D(FMath::Clamp(ScreenOffset.X, -Limit.X, Limit.X), FMath::Clamp(ScreenOffset.Y, -Limit.Y, Limit.Y));
	TargetViewCenter = WeaponCenter + Right * ScreenOffset.X + Up * ScreenOffset.Y;
}

FBox AHuntWorkbench::GetWeaponBox() const
{
	FBox Box = BenchWeapon->Definition->Mesh->GetBounds().GetBox();
	BenchWeapon->ForEachComponent<UStaticMeshComponent>(false, [this, &Box](const UStaticMeshComponent* Part)
	{
		if (Part->GetStaticMesh())
		{
			Box += GetPartBox(*Part);
		}
	});
	return Box;
}

FBox AHuntWorkbench::GetPartBox(const UStaticMeshComponent& Part) const
{
	return Part.CalcBounds(Part.GetComponentTransform().GetRelativeTransform(BenchWeapon->GetActorTransform())).GetBox();
}

float AHuntWorkbench::GetViewHalfWidth(const FBox& Box)
{
	return FMath::Max(Box.GetExtent().Y, Box.GetExtent().Z * ScreenAspect);
}

float AHuntWorkbench::ClampViewZoom(float Zoom) const
{
	return FMath::Clamp(Zoom, MinViewWidth * 0.5f / WeaponViewHalfWidth, 1.f);
}

void AHuntWorkbench::MeasureWeapon()
{
	const FBox WeaponBox = GetWeaponBox();
	const float PreviousHalfWidth = WeaponViewHalfWidth;
	WeaponViewHalfWidth = GetViewHalfWidth(WeaponBox) * WeaponViewScale;
	WeaponCenter = WeaponBox.GetCenter();
	// 배율은 총 전체 폭이 기준이라, 총 길이가 바뀌면 배율을 고쳐야 지금 보이는 크기가 튀지 않는다
	const float WidthChange = PreviousHalfWidth / WeaponViewHalfWidth;
	ViewZoom *= WidthChange;
	if (TargetViewZoom < 1.f)
	{
		TargetViewZoom = ClampViewZoom(TargetViewZoom * WidthChange);
	}
}

void AHuntWorkbench::UpdateViewTarget()
{
	if (!ViewedSlot.IsSet())
	{
		if (TargetViewZoom == 1.f)
		{
			TargetViewCenter = WeaponCenter;
		}
		return;
	}

	const UWeaponAttachmentComponent* Attachments = BenchWeapon->GetAttachments();
	FBox PartBox;
	if (const UStaticMeshComponent* Part = Attachments->GetAttachmentMesh(ViewedSlot.GetValue()))
	{
		PartBox = GetPartBox(*Part);
	}
	else
	{
		// 빈 칸은 부품이 붙을 자리를 본다
		const FName SocketName = UWeaponAttachmentComponent::GetSlotSocketName(ViewedSlot.GetValue());
		const USceneComponent* SocketMesh = Attachments->FindSocketComponent(ViewedSlot.GetValue(), SocketName);
		if (!SocketMesh->DoesSocketExist(SocketName))
		{
			// 지금 구성에는 붙을 자리가 없는 칸(레일 없는 핸드가드의 아래 손잡이)은 총 전체를 본다
			TargetViewCenter = WeaponCenter;
			TargetViewZoom = 1.f;
			return;
		}
		const FVector Socket = SocketMesh->GetSocketLocation(SocketName);
		PartBox = FBox::BuildAABB(BenchWeapon->GetActorTransform().InverseTransformPosition(Socket), FVector::ZeroVector);
	}
	TargetViewCenter = PartBox.GetCenter();
	TargetViewZoom = ClampViewZoom(GetViewHalfWidth(PartBox) * PartViewScale / WeaponViewHalfWidth);
}

void AHuntWorkbench::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ViewCenter = FMath::VInterpTo(ViewCenter, TargetViewCenter, DeltaSeconds, ViewInterpSpeed);
	ViewZoom = FMath::FInterpTo(ViewZoom, TargetViewZoom, DeltaSeconds, ViewInterpSpeed);
	UpdateView();
}

void AHuntWorkbench::UpdateView()
{
	// 좌우는 세상의 위 축, 위아래는 화면의 가로 축으로 돌려야 총이 어느 쪽을 보든 끄는 방향으로 돈다
	const FQuat Yaw(FVector::UpVector, FMath::DegreesToRadians(DragAngles.X));
	const FQuat Pitch(Camera->GetRightVector(), FMath::DegreesToRadians(DragAngles.Y));
	const FQuat Rotation = Pitch * Yaw * WeaponPivot->GetComponentQuat();

	const float HalfWidth = WeaponViewHalfWidth * ViewZoom;
	const FVector Forward = Camera->GetForwardVector();
	const FVector ScreenCenter = Camera->GetComponentLocation() + Forward * CameraDistance + Camera->GetRightVector() * HalfWidth * ViewShift;
	// 총의 가운데는 늘 같은 거리에 둔다. 총 끝을 보며 돌려도 총이 카메라나 벽에 닿지 않는다
	const FVector Depth = Forward * (Forward | Rotation.RotateVector(ViewCenter - WeaponCenter));
	BenchWeapon->SetActorLocationAndRotation(ScreenCenter - Rotation.RotateVector(ViewCenter) + Depth, Rotation);
	Camera->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(HalfWidth / CameraDistance)));
}
