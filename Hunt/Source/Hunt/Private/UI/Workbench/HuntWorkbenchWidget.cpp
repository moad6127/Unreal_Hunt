// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Workbench/HuntWorkbenchWidget.h"
#include "UI/Workbench/HuntWorkbenchButton.h"
#include "UI/Workbench/HuntWorkbenchStatBar.h"
#include "UI/Workbench/HuntWorkbenchStatRow.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Weapon/Data/AmmoDefinition.h"
#include "Weapon/Attachment/Data/AttachmentDefinition.h"
#include "Weapon/Data/WeaponDefinition.h"
#include "Workbench/HuntWorkbench.h"

void UHuntWorkbenchWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 위젯 기본값은 빈 곳의 마우스를 받지 않는다. 드래그·휠을 받으려면 화면 전체가 맞아야 한다
	SetVisibility(ESlateVisibility::Visible);
	ExitButton->OnClicked.AddDynamic(this, &UHuntWorkbenchWidget::HandleExitClicked);
	RevertButton->OnClicked.AddDynamic(this, &UHuntWorkbenchWidget::HandleRevertClicked);
	DetailButton->OnClicked.AddDynamic(this, &UHuntWorkbenchWidget::HandleDetailClicked);
	for (const TPair<EHuntWorkbenchBar, FHuntWorkbenchBarScale>& Pair : BarScales)
	{
		UHuntWorkbenchStatBar* Bar = CreateWidget<UHuntWorkbenchStatBar>(this, StatBarClass);
		Bar->SetLabel(Pair.Value.Name);
		BarList->AddChild(Bar);
		StatBars.Add(Pair.Key, Bar);
	}
	for (const TPair<EHuntWorkbenchStat, FHuntWorkbenchStatText>& Pair : StatTexts)
	{
		UHuntWorkbenchStatRow* Row = CreateWidget<UHuntWorkbenchStatRow>(this, StatRowClass);
		Row->SetLabel(Pair.Value.Name);
		StatList->AddChild(Row);
		StatRows.Add(Pair.Key, Row);
	}
}

void UHuntWorkbenchWidget::Open(AHuntWorkbench* InWorkbench)
{
	Workbench = InWorkbench;
	Workbench->OnLoadoutChanged.AddUObject(this, &UHuntWorkbenchWidget::Refresh);
	RefreshStatView();
	Refresh();
}

void UHuntWorkbenchWidget::NativeDestruct()
{
	if (Workbench)
	{
		Workbench->OnLoadoutChanged.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UHuntWorkbenchWidget::HandleExitClicked()
{
	Workbench->Exit();
}

void UHuntWorkbenchWidget::HandleRevertClicked()
{
	Workbench->RevertLoadout();
}

void UHuntWorkbenchWidget::HandleDetailClicked()
{
	Workbench->bShowStatDetails = !Workbench->bShowStatDetails;
	RefreshStatView();
}

void UHuntWorkbenchWidget::RefreshStatView()
{
	const bool bShowDetails = Workbench->bShowStatDetails;
	SimpleView->SetVisibility(bShowDetails ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	StatList->SetVisibility(bShowDetails ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	DetailLabel->SetText(bShowDetails ? ShowBarsName : ShowDetailsName);
}

void UHuntWorkbenchWidget::Refresh()
{
	WeaponList->ClearChildren();
	SlotList->ClearChildren();
	ChoiceList->ClearChildren();
	LostPartsText->SetVisibility(ESlateVisibility::Collapsed);
	RefreshStats();

	const FHuntWeaponLoadout& Loadout = Workbench->GetLoadout();
	for (UWeaponDefinition* Weapon : Workbench->GetWeapons())
	{
		AddButton(WeaponList, FText::GetEmpty(), Weapon->Display.Name, [this, Weapon] { Workbench->SelectWeapon(Weapon); })->SetSelected(Weapon == Loadout.Weapon);
	}

	// 고를 것이 하나뿐인 칸은 눌러도 할 일이 없어 숨긴다
	TArray<TOptional<EHuntAttachmentSlot>> Slots;
	for (const TPair<EHuntAttachmentSlot, FText>& Pair : SlotNames)
	{
		if (Workbench->GetParts(Pair.Key).Num() > 1 || !GetLockedParts(Pair.Key).IsEmpty())
		{
			Slots.Add(Pair.Key);
		}
	}
	if (Loadout.Weapon->AmmoTypes.Num() > 1)
	{
		Slots.Add(NullOpt);
	}
	// 총을 바꿔 고른 칸이 없어졌으면 첫 칸으로
	if (!Slots.Contains(SelectedSlot) && !Slots.IsEmpty())
	{
		SelectedSlot = Slots[0];
	}
	for (const TOptional<EHuntAttachmentSlot>& ListedSlot : Slots)
	{
		// 칸 이름 아래에 지금 달린 것을 함께 보여 준다
		FText Caption = AmmoName;
		FText Name = Loadout.Ammo ? Loadout.Ammo->Display.Name : EmptyName;
		if (ListedSlot.IsSet())
		{
			const UAttachmentDefinition* Part = Loadout.Attachments.FindRef(ListedSlot.GetValue());
			Caption = SlotNames[ListedSlot.GetValue()];
			Name = Part ? Part->Display.Name : EmptyName;
		}
		AddButton(SlotList, Caption, Name, [this, ListedSlot]
		{
			// 보던 칸을 다시 누르면 총 전체로 돌아간다
			Workbench->ViewSlot(Workbench->GetViewedSlot() == ListedSlot ? NullOpt : ListedSlot);
			SelectedSlot = ListedSlot;
			Refresh();
		})->SetSelected(ListedSlot == SelectedSlot);
	}

	if (SelectedSlot.IsSet())
	{
		const EHuntAttachmentSlot PartSlot = SelectedSlot.GetValue();
		for (UAttachmentDefinition* Part : Workbench->GetParts(PartSlot))
		{
			AddChoice(Part ? Part->Display.Name : EmptyName, PartSlot,
				[this, PartSlot, Part] { Workbench->SelectPart(PartSlot, Part); },
				[this, PartSlot, Part] { Workbench->PreviewPart(PartSlot, Part); })->SetSelected(Loadout.Attachments.FindRef(PartSlot) == Part);
		}
		for (const TPair<UAttachmentDefinition*, FText>& Pair : GetLockedParts(PartSlot))
		{
			AddButton(ChoiceList, Pair.Value, Pair.Key->Display.Name, [] {})->SetLocked();
		}
		return;
	}
	for (UAmmoDefinition* Ammo : Loadout.Weapon->AmmoTypes)
	{
		AddChoice(Ammo->Display.Name, NullOpt,
			[this, Ammo] { Workbench->SelectAmmo(Ammo); },
			[this, Ammo] { Workbench->PreviewAmmo(Ammo); })->SetSelected(Ammo == Loadout.Ammo);
	}
}

UHuntWorkbenchButton* UHuntWorkbenchWidget::AddButton(UPanelWidget* List, const FText& Caption, const FText& Name, TFunction<void()> Pick)
{
	UHuntWorkbenchButton* Button = CreateWidget<UHuntWorkbenchButton>(this, ButtonClass);
	Button->Setup(Caption, Name, FSimpleDelegate::CreateWeakLambda(this, MoveTemp(Pick)));
	List->AddChild(Button);
	return Button;
}

UHuntWorkbenchButton* UHuntWorkbenchWidget::AddChoice(const FText& Name, TOptional<EHuntAttachmentSlot> PreviewedSlot, TFunction<void()> Pick, TFunction<void()> Preview)
{
	UHuntWorkbenchButton* Button = AddButton(ChoiceList, FText::GetEmpty(), Name, MoveTemp(Pick));
	Button->SetHover(
		FSimpleDelegate::CreateWeakLambda(this, [this, PreviewedSlot, Preview = MoveTemp(Preview)]
		{
			Preview();
			RefreshStats();
			TArray<FText> LostNames;
			if (PreviewedSlot.IsSet())
			{
				for (const UAttachmentDefinition* Part : Workbench->GetLostParts(PreviewedSlot.GetValue()))
				{
					LostNames.Add(Part->Display.Name);
				}
			}
			LostPartsText->SetText(FText::Format(LostPartsFormat, FText::Join(INVTEXT(", "), LostNames)));
			LostPartsText->SetVisibility(LostNames.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		}),
		FSimpleDelegate::CreateWeakLambda(this, [this]
		{
			Workbench->EndPreview();
			RefreshStats();
			LostPartsText->SetVisibility(ESlateVisibility::Collapsed);
		}));
	return Button;
}

TMap<UAttachmentDefinition*, FText> UHuntWorkbenchWidget::GetLockedParts(EHuntAttachmentSlot PartSlot) const
{
	TMap<UAttachmentDefinition*, FText> LockedParts;
	for (const TPair<UAttachmentDefinition*, FGameplayTagContainer>& Pair : Workbench->GetLockedParts(PartSlot))
	{
		TArray<FText> Reasons;
		for (const FGameplayTag& Tag : Pair.Value)
		{
			if (const FText* Reason = LockReasons.Find(Tag))
			{
				Reasons.Add(*Reason);
			}
		}
		if (Reasons.Num() == Pair.Value.Num())
		{
			LockedParts.Add(Pair.Key, FText::Join(INVTEXT(", "), Reasons));
		}
	}
	return LockedParts;
}

void UHuntWorkbenchWidget::RefreshStats()
{
	const FHuntWeaponStats PreviewStats = Workbench->GetPreviewStats();
	for (const TPair<EHuntWorkbenchStat, TObjectPtr<UHuntWorkbenchStatRow>>& Pair : StatRows)
	{
		float Merit;
		float PreviewMerit;
		const FText Value = GetStatText(Pair.Key, Workbench->GetStats(), Merit);
		const FText PreviewValue = GetStatText(Pair.Key, PreviewStats, PreviewMerit);
		Pair.Value->SetValues(Value, PreviewValue, PreviewMerit - Merit);
	}
	for (const TPair<EHuntWorkbenchBar, TObjectPtr<UHuntWorkbenchStatBar>>& Pair : StatBars)
	{
		Pair.Value->SetFill(GetBarFill(Pair.Key, Workbench->GetStats()), GetBarFill(Pair.Key, PreviewStats));
	}

	TArray<FFormatArgumentValue> SummaryTexts;
	for (const EHuntWorkbenchStat Stat : { EHuntWorkbenchStat::Magnification, EHuntWorkbenchStat::MagazineCapacity, EHuntWorkbenchStat::FireSound })
	{
		float Merit;
		const FText Value = GetStatText(Stat, Workbench->GetStats(), Merit);
		const FText PreviewValue = GetStatText(Stat, PreviewStats, Merit);
		SummaryTexts.Add(Value.EqualTo(PreviewValue) ? Value : FText::Format(INVTEXT("{0} > {1}"), Value, PreviewValue));
	}
	SummaryText->SetText(FText::Format(SummaryFormat, SummaryTexts));
}

float UHuntWorkbenchWidget::GetBarFill(EHuntWorkbenchBar Bar, const FHuntWeaponStats& Stats) const
{
	float Value = 0.f;
	// default 없이 두어 막대를 추가하고 빠뜨리면 컴파일러 경고가 난다
	switch (Bar)
	{
	case EHuntWorkbenchBar::RecoilControl: Value = Stats.VerticalRecoil + Stats.HorizontalRecoil; break;
	case EHuntWorkbenchBar::AimSpeed:      Value = Stats.AimDownSightsTime; break;
	case EHuntWorkbenchBar::HipAccuracy:   Value = Stats.Spread; break;
	case EHuntWorkbenchBar::MuzzleSpeed:   Value = Stats.MuzzleSpeed; break;
	}
	// 0이면 로그를 낼 수 없다(반동 배율은 0까지 적을 수 있다)
	Value = FMath::Max(Value, UE_KINDA_SMALL_NUMBER);
	const FHuntWorkbenchBarScale& Scale = BarScales[Bar];
	return FMath::Clamp(FMath::Loge(Value / Scale.EmptyValue) / FMath::Loge(Scale.FullValue / Scale.EmptyValue), 0.f, 1.f);
}

FText UHuntWorkbenchWidget::GetStatText(EHuntWorkbenchStat Stat, const FHuntWeaponStats& Stats, float& OutMerit) const
{
	FNumberFormattingOptions TwoDecimals;
	TwoDecimals.SetMinimumFractionalDigits(2).SetMaximumFractionalDigits(2);

	FText Value;
	OutMerit = 0.f;
	// default 없이 두어 스탯을 추가하고 빠뜨리면 컴파일러 경고가 난다
	switch (Stat)
	{
	case EHuntWorkbenchStat::VerticalRecoil:
		Value = FText::AsNumber(Stats.VerticalRecoil, &TwoDecimals);
		OutMerit = -Stats.VerticalRecoil;
		break;
	case EHuntWorkbenchStat::HorizontalRecoil:
		Value = FText::AsNumber(Stats.HorizontalRecoil, &TwoDecimals);
		OutMerit = -Stats.HorizontalRecoil;
		break;
	case EHuntWorkbenchStat::Spread:
		Value = FText::AsNumber(Stats.Spread, &TwoDecimals);
		OutMerit = -Stats.Spread;
		break;
	case EHuntWorkbenchStat::AimDownSightsTime:
		Value = FText::AsNumber(Stats.AimDownSightsTime, &TwoDecimals);
		OutMerit = -Stats.AimDownSightsTime;
		break;
	case EHuntWorkbenchStat::MagazineCapacity:
		Value = FText::AsNumber(Stats.MagazineCapacity);
		OutMerit = Stats.MagazineCapacity;
		break;
	case EHuntWorkbenchStat::Magnification:
		// 높은 배율은 멀리 보는 대신 시야가 좁아져 좋고 나쁨을 정하지 않는다
		Value = GetRangeText(Stats.Magnification);
		break;
	case EHuntWorkbenchStat::ZeroDistance:
		Value = GetRangeText(Stats.ZeroDistance);
		OutMerit = Stats.ZeroDistance.Max;
		break;
	case EHuntWorkbenchStat::MuzzleSpeed:
		Value = FText::AsNumber(Stats.MuzzleSpeed, &FNumberFormattingOptions::DefaultNoGrouping());
		OutMerit = Stats.MuzzleSpeed;
		break;
	case EHuntWorkbenchStat::FireSound:
		Value = Stats.bSuppressed ? SuppressedName : LoudName;
		OutMerit = Stats.bSuppressed ? 1.f : 0.f;
		break;
	}
	// 숫자 표에서 뺀 스탯도 요약 한 줄이 쓸 수 있다
	const FHuntWorkbenchStatText* StatText = StatTexts.Find(Stat);
	return StatText ? FText::Format(StatText->Format, Value) : Value;
}

FText UHuntWorkbenchWidget::GetRangeText(const FFloatInterval& Range)
{
	const FText Min = FText::AsNumber(Range.Min, &FNumberFormattingOptions::DefaultNoGrouping());
	const FText Max = FText::AsNumber(Range.Max, &FNumberFormattingOptions::DefaultNoGrouping());
	return Range.Min == Range.Max ? Min : FText::Format(INVTEXT("{0}-{1}"), Min, Max);
}

FReply UHuntWorkbenchWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UHuntWorkbenchWidget::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UHuntWorkbenchWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	Workbench->RotateWeapon(InMouseEvent.GetCursorDelta());
	return FReply::Handled();
}

FReply UHuntWorkbenchWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UHuntWorkbenchWidget::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const FVector2D HalfSize = InGeometry.GetLocalSize() * 0.5f;
	const FVector2D FromCenter = FVector2D(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition())) - HalfSize;
	Workbench->ZoomView(InMouseEvent.GetWheelDelta(), FVector2D(FromCenter.X, -FromCenter.Y) / HalfSize.Y);
	return FReply::Handled();
}
