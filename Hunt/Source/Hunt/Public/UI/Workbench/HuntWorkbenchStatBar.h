// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HuntWorkbenchStatBar.generated.h"

class UProgressBar;
class UTextBlock;

/**
 * 작업대 스탯 막대 하나. 길수록 좋다. 모양은 WBP_WorkbenchStatBar가 정한다
 */
UCLASS(Abstract)
class HUNT_API UHuntWorkbenchStatBar : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetLabel(const FText& Name);

	// 지금 길이와 달아 본 길이(0~1). 늘어난 만큼은 BetterColor, 줄어든 만큼은 WorseColor로 칠한다
	void SetFill(float Fill, float PreviewFill);

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Label;

	// 늘거나 줄어든 부분. FillBar 뒤에 깔린다
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> ChangeBar;

	// 둘 중 짧은 길이까지. 배경이 비어 있어 뒤의 ChangeBar가 보인다
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> FillBar;

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FLinearColor BetterColor = FLinearColor::Green;

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FLinearColor WorseColor = FLinearColor::Red;
};
