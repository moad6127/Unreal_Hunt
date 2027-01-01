// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateTypes.h"
#include "HuntWorkbenchButton.generated.h"

class UButton;
class UTextBlock;

/**
 * 작업대 목록의 버튼 하나(총·칸·부품·총알 공용). 모양은 WBP_WorkbenchButton이 정한다
 */
UCLASS(Abstract)
class HUNT_API UHuntWorkbenchButton : public UUserWidget
{
	GENERATED_BODY()

public:
	// InCaption은 이름 위의 작은 글자(칸 이름). 비어 있으면 그 줄이 없어진다
	void Setup(const FText& InCaption, const FText& Name, const FSimpleDelegate& InOnPicked);

	// 고른 항목으로 보이게 한다
	void SetSelected(bool bSelected);

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Button;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Caption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Label;

	// 고른 항목의 버튼 모양. 고르지 않은 모양은 Button의 스타일이다
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FButtonStyle SelectedStyle;

private:
	UFUNCTION()
	void HandleClicked();

	// 고르지 않은 모양(WBP의 Button 스타일)
	UPROPERTY(Transient)
	FButtonStyle NormalStyle;

	FSimpleDelegate OnPicked;
};
