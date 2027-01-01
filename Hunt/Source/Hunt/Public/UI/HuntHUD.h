// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "HuntHUD.generated.h"

class UTexture2D;
class UUserWidget;

/**
 * 로컬 플레이어 화면 UI. 크로스헤어는 DrawHUD로 그리고, 그 밖의 UI는 오버레이 위젯(OverlayWidgetClass)이 맡는다
 */
UCLASS()
class HUNT_API AHuntHUD : public AHUD
{
	GENERATED_BODY()

public:
	// 장착한 총의 크로스헤어. 상하좌우 조각은 실제 탄퍼짐 각도만큼 벌리고, 조준할수록 흐려진다
	virtual void DrawHUD() override;

	// 평소 화면(크로스헤어·오버레이)을 보이거나 숨긴다. 작업대 화면이 떠 있는 동안 숨긴다
	void SetGameplayUIVisible(bool bVisible);

protected:
	// 항상 화면에 띄우는 위젯(상호작용 안내 등 기본 정보). BP_HuntHUD에서 WBP_HuntOverlay를 지정한다
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> OverlayWidgetClass;

private:
	// 폰을 조종하기 시작한 뒤 오버레이 위젯을 한 번 만든다. 위젯 Construct가 폰의 이벤트를 구독하기 때문
	// shortcut: 폰이 바뀌면(리스폰) 위젯이 옛 폰을 구독한 채 남는다, 리스폰을 만들 때 폰 변경에 맞춰 다시 구독
	void CreateOverlayWidget();

	// Texture 중심을 Center에 맞춰 그린다
	void DrawCrosshairPiece(UTexture2D* Texture, const FVector2D& Center, float Opacity);

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> OverlayWidget;
};
