// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/HuntHUD.h"
#include "Character/HuntCharacter.h"
#include "Weapon/HuntWeapon.h"
#include "Weapon/Data/WeaponDefinition.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/UserInterfaceSettings.h"
#include "Blueprint/UserWidget.h"

void AHuntHUD::DrawHUD()
{
	Super::DrawHUD();

	CreateOverlayWidget();

	const AHuntCharacter* Character = Cast<AHuntCharacter>(GetOwningPawn());
	const AHuntWeapon* Weapon = Character ? Character->GetEquippedWeapon() : nullptr;
	const UWeaponDefinition* Definition = Weapon ? Weapon->Definition.Get() : nullptr;
	// 총을 넣으면(맨손) 크로스헤어를 그리지 않는다
	if (!Definition || Character->IsWeaponHolstered() || !PlayerOwner || !PlayerOwner->PlayerCameraManager)
	{
		return;
	}

	// 조준하거나 벽에 막혀 총을 내리면(탄이 크로스헤어로 가지 않음) 흐려진다. 대기 자세는 총을 다 든 뒤 쏘므로 그대로 보인다
	const float Opacity = (1.f - Character->GetAimBlend()) * (1.f - Character->GetWallBlockAlpha());
	if (Opacity <= 0.f)
	{
		return;
	}

	// 탄퍼짐 각도를 화면 픽셀로. 엔진이 세로 시야를 고정하므로 세로 기준으로 재야 화면 비율·FOV(스코프 배율)가 바뀌어도 실제 탄착 범위와 맞는다
	const float TanHalfVertical = Character->GetTanHalfVerticalFOV(PlayerOwner->PlayerCameraManager->GetFOVAngle());
	const float SpreadRad = FMath::DegreesToRadians(Character->GetCurrentSpread());
	const float Offset = FMath::Tan(SpreadRad) / TanHalfVertical * Canvas->ClipY * 0.5f;

	const FVector2D Center(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
	DrawCrosshairPiece(Definition->CrosshairCenter, Center, Opacity);
	DrawCrosshairPiece(Definition->CrosshairLeft, Center + FVector2D(-Offset, 0.f), Opacity);
	DrawCrosshairPiece(Definition->CrosshairRight, Center + FVector2D(Offset, 0.f), Opacity);
	DrawCrosshairPiece(Definition->CrosshairTop, Center + FVector2D(0.f, -Offset), Opacity);
	DrawCrosshairPiece(Definition->CrosshairBottom, Center + FVector2D(0.f, Offset), Opacity);
}

void AHuntHUD::SetGameplayUIVisible(bool bVisible)
{
	bShowHUD = bVisible;
	if (OverlayWidget)
	{
		OverlayWidget->SetVisibility(bVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void AHuntHUD::CreateOverlayWidget()
{
	if (OverlayWidget || !OverlayWidgetClass || !GetOwningPawn())
	{
		return;
	}
	OverlayWidget = CreateWidget<UUserWidget>(PlayerOwner, OverlayWidgetClass);
	OverlayWidget->AddToViewport();
}

void AHuntHUD::DrawCrosshairPiece(UTexture2D* Texture, const FVector2D& Center, float Opacity)
{
	if (!Texture)
	{
		return;
	}
	// 오버레이 글자와 같은 엔진 UI 배율(1080p = 1)을 곱해, 큰 화면에서도 1080p와 같은 비율로 보인다
	// 1080p보다 작은 화면에서는 줄이지 않는다. 2px 두께의 막대를 줄여 그리면 주변의 투명한 픽셀과 섞여 흐려진다
	const float Scale = FMath::Max(1.f, GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(FIntPoint(Canvas->SizeX, Canvas->SizeY)));
	const float Width = Texture->GetSizeX() * Scale;
	const float Height = Texture->GetSizeY() * Scale;
	DrawTexture(Texture, Center.X - Width * 0.5f, Center.Y - Height * 0.5f, Width, Height, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, Opacity));
}
