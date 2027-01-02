// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Weapon/Attachment/AttachmentTypes.h"
#include "GameplayTagContainer.h"
#include "HuntWorkbenchWidget.generated.h"

class AHuntWorkbench;
class UAttachmentDefinition;
class UButton;
class UHuntWorkbenchButton;
class UHuntWorkbenchStatBar;
class UHuntWorkbenchStatRow;
class UPanelWidget;
class UTextBlock;
struct FHuntWeaponStats;

// 작업대에 보여 주는 스탯
UENUM()
enum class EHuntWorkbenchStat : uint8
{
	VerticalRecoil,
	HorizontalRecoil,
	Spread,
	AimDownSightsTime,
	MagazineCapacity,
	Magnification,
	ZeroDistance,
	MuzzleSpeed,
	FireSound
};

// 스탯 한 줄의 글자
USTRUCT()
struct FHuntWorkbenchStatText
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText Name;

	// 값에 붙일 단위. {0} = 값 (예: "{0}초")
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText Format;
};

// 막대로 보여 주는 성능. 모두 길수록 좋다
UENUM()
enum class EHuntWorkbenchBar : uint8
{
	// 수직 + 좌우 반동
	RecoilControl,
	AimSpeed,
	HipAccuracy,
	MuzzleSpeed
};

// 막대 하나의 이름과 기준. 모든 총이 같은 기준을 써서 총끼리도 비교된다
USTRUCT()
struct FHuntWorkbenchBarScale
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText Name;

	// 막대가 비는 값과 가득 차는 값. 반동처럼 작을수록 좋은 수치는 EmptyValue가 더 크다
	UPROPERTY(EditDefaultsOnly, Category = "Workbench", meta = (ClampMin = "0.01"))
	float EmptyValue = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "Workbench", meta = (ClampMin = "0.01"))
	float FullValue = 2.f;
};

/**
 * 작업대 화면. 고른 것과 드래그·휠을 작업대에 넘기고, 작업대가 바뀌었다고 알리면(OnLoadoutChanged) 목록을 다시 채운다. 마우스를 올린 부품은 작업대에 달아 보고 수치를 비교해 보여 준다. 배치와 모양은 WBP_Workbench가 정한다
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

	// 들어올 때의 구성으로
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> RevertButton;

	// 막대와 숫자 표를 바꾼다
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> DetailButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DetailLabel;

	// 기본 보기: 막대(BarList)와 요약 한 줄(SummaryText)
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> SimpleView;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> BarList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SummaryText;

	// 자세히 보기: 숫자 표
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> StatList;

	// 달아 본 부품 때문에 빠지는 부품. 없으면 숨긴다
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LostPartsText;

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	TSubclassOf<UHuntWorkbenchButton> ButtonClass;

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	TSubclassOf<UHuntWorkbenchStatRow> StatRowClass;

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	TSubclassOf<UHuntWorkbenchStatBar> StatBarClass;

	// 칸 이름. 이 순서로 보여 주고, 여기 없는 칸은 화면에 나오지 않는다
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	TMap<EHuntAttachmentSlot, FText> SlotNames;

	// 총알 칸의 이름
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText AmmoName;

	// 칸을 비우는 항목의 이름
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText EmptyName;

	// 다른 부품을 바꾸면 생기는 태그와, 그것이 없어 못 다는 부품에 적을 이유(예: Weapon.Feature.Rail.Bottom = 아래 레일이 필요합니다)
	// 여기 없는 태그(Weapon.M4 등)가 모자란 부품은 이 총에 달 방법이 없는 것이라 목록에 나오지 않는다
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	TMap<FGameplayTag, FText> LockReasons;

	// {0} = 빠지는 부품 이름들
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText LostPartsFormat;

	// 이 순서로 보여 준다
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	TMap<EHuntWorkbenchStat, FHuntWorkbenchStatText> StatTexts;

	// 이 순서로 보여 준다
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	TMap<EHuntWorkbenchBar, FHuntWorkbenchBarScale> BarScales;

	// 막대에 안 맞는 것을 모은 한 줄. {0} = 배율, {1} = 장탄수, {2} = 발사음
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText SummaryFormat;

	// DetailButton의 글자: 막대를 볼 때와 숫자 표를 볼 때
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText ShowDetailsName;

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText ShowBarsName;

	// 발사음 줄에 적는 말(숫자가 없다)
	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText LoudName;

	UPROPERTY(EditDefaultsOnly, Category = "Workbench")
	FText SuppressedName;

private:
	UFUNCTION()
	void HandleExitClicked();

	UFUNCTION()
	void HandleRevertClicked();

	UFUNCTION()
	void HandleDetailClicked();

	// 작업대가 기억하는 보기(bShowStatDetails)대로 막대나 숫자 표를 보인다
	void RefreshStatView();

	// 목록 세 개를 작업대의 지금 상태로 다시 채운다
	void Refresh();

	// 누르면 Pick을 하는 버튼을 넣는다
	UHuntWorkbenchButton* AddButton(UPanelWidget* List, const FText& Caption, const FText& Name, TFunction<void()> Pick);

	// 마우스를 올리면 Preview로 달아 보고, 떼면 원래대로 되돌리는 버튼을 ChoiceList에 넣는다. PreviewedSlot이 비어 있으면 총알
	UHuntWorkbenchButton* AddChoice(const FText& Name, TOptional<EHuntAttachmentSlot> PreviewedSlot, TFunction<void()> Pick, TFunction<void()> Preview);

	// 그 칸에서 잠가 보여 줄 부품과 이유
	TMap<UAttachmentDefinition*, FText> GetLockedParts(EHuntAttachmentSlot PartSlot) const;

	// 고른 구성과 달아 본 상태를 막대·요약·숫자 표에 적는다
	void RefreshStats();

	// 스탯 값의 글자. OutMerit = 클수록 좋은 값(좋고 나쁨이 없으면 늘 0)
	FText GetStatText(EHuntWorkbenchStat Stat, const FHuntWeaponStats& Stats, float& OutMerit) const;

	// 막대 길이(0~1). 비율로 재서, 같은 10% 차이는 어느 총에서나 같은 길이만큼 바뀐다
	float GetBarFill(EHuntWorkbenchBar Bar, const FHuntWeaponStats& Stats) const;

	// 최소와 최대가 같으면 하나만 적는다
	static FText GetRangeText(const FFloatInterval& Range);

	UPROPERTY(Transient)
	TObjectPtr<AHuntWorkbench> Workbench;

	UPROPERTY(Transient)
	TMap<EHuntWorkbenchStat, TObjectPtr<UHuntWorkbenchStatRow>> StatRows;

	UPROPERTY(Transient)
	TMap<EHuntWorkbenchBar, TObjectPtr<UHuntWorkbenchStatBar>> StatBars;

	// 고른 칸. 비어 있으면 총알 칸
	TOptional<EHuntAttachmentSlot> SelectedSlot = EHuntAttachmentSlot::Optic;
};
