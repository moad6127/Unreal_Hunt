// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HuntWorkbenchStatRow.generated.h"

class UTextBlock;

/**
 * 작업대 스탯 한 줄: 이름, 지금 값, 달아 본 값. 모양은 WBP_WorkbenchStatRow가 정한다
 */
UCLASS(Abstract)
class HUNT_API UHuntWorkbenchStatRow : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetLabel(const FText& Name);

	// PreviewValue가 Value와 같으면 지금 값만 보인다. Gain = 좋아졌으면 +, 나빠졌으면 -, 좋고 나쁨이 없으면 0
	void SetValues(const FText& Value, const FText& PreviewValue, float Gain);

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CurrentText;

	// 화살표와 PreviewText를 담는다. 값이 그대로면 자리만 남기고 숨긴다
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PreviewBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewText;

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FLinearColor BetterColor = FLinearColor::Green;

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FLinearColor WorseColor = FLinearColor::Red;

	// 좋고 나쁨이 없는 변화(배율)
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FLinearColor ChangedColor = FLinearColor::White;
};
