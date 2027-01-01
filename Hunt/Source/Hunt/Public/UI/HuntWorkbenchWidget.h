// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Weapon/Attachment/AttachmentTypes.h"
#include "HuntWorkbenchWidget.generated.h"

class AHuntWorkbench;
class UButton;
class UHuntWorkbenchButton;
class UPanelWidget;

/**
 * 작업대 화면. 고른 것과 드래그·휠을 작업대에 넘기고, 작업대가 바뀌었다고 알리면(OnLoadoutChanged) 목록을 다시 채운다. 배치와 모양은 WBP_Workbench가 정한다
 */
UCLASS(Abstract)
class HUNT_API UHuntWorkbenchWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Open(AHuntWorkbench* InWorkbench);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	// 버튼이 없는 곳을 끌면 총이 돈다
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	// 같은 자리를 빠르게 두 번 누르면 두 번째는 누름 대신 이것이 온다
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> WeaponList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> SlotList;

	// 고른 칸의 부품이나 총알
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ChoiceList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ExitButton;

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	TSubclassOf<UHuntWorkbenchButton> ButtonClass;

	// 칸 이름. 이 순서로 보여 주고, 여기 없는 칸은 화면에 나오지 않는다
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	TMap<EHuntAttachmentSlot, FText> SlotNames;

	// 총알 칸의 이름
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText AmmoName;

	// 칸을 비우는 항목의 이름
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText EmptyName;

private:
	UFUNCTION()
	void HandleExitClicked();

	// 목록 세 개를 작업대의 지금 상태로 다시 채운다
	void Refresh();

	// 누르면 Pick을 하는 버튼을 넣는다
	UHuntWorkbenchButton* AddButton(UPanelWidget* List, const FText& Caption, const FText& Name, TFunction<void()> Pick);

	UPROPERTY(Transient)
	TObjectPtr<AHuntWorkbench> Workbench;

	// 고른 칸. 비어 있으면 총알 칸
	TOptional<EHuntAttachmentSlot> SelectedSlot = EHuntAttachmentSlot::Optic;
};
