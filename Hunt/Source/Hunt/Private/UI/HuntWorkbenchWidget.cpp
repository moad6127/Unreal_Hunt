// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/HuntWorkbenchWidget.h"
#include "UI/HuntWorkbenchButton.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Weapon/AmmoDefinition.h"
#include "Weapon/Attachment/AttachmentDefinition.h"
#include "Weapon/WeaponDefinition.h"
#include "Workbench/HuntWorkbench.h"

void UHuntWorkbenchWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 위젯 기본값은 빈 곳의 마우스를 받지 않는다. 드래그·휠을 받으려면 화면 전체가 맞아야 한다
	SetVisibility(ESlateVisibility::Visible);
	ExitButton->OnClicked.AddDynamic(this, &UHuntWorkbenchWidget::HandleExitClicked);
}

void UHuntWorkbenchWidget::Open(AHuntWorkbench* InWorkbench)
{
	Workbench = InWorkbench;
	Workbench->OnLoadoutChanged.AddUObject(this, &UHuntWorkbenchWidget::Refresh);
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

void UHuntWorkbenchWidget::Refresh()
{
	WeaponList->ClearChildren();
	SlotList->ClearChildren();
	ChoiceList->ClearChildren();

	const FHuntWeaponLoadout& Loadout = Workbench->GetLoadout();
	for (UWeaponDefinition* Weapon : Workbench->GetWeapons())
	{
		AddButton(WeaponList, FText::GetEmpty(), Weapon->Display.Name, [this, Weapon] { Workbench->SelectWeapon(Weapon); })->SetSelected(Weapon == Loadout.Weapon);
	}

	// 고를 것이 하나뿐인 칸은 눌러도 할 일이 없어 숨긴다
	TArray<TOptional<EHuntAttachmentSlot>> Slots;
	for (const TPair<EHuntAttachmentSlot, FText>& Pair : SlotNames)
	{
		if (Workbench->GetParts(Pair.Key).Num() > 1)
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
			AddButton(ChoiceList, FText::GetEmpty(), Part ? Part->Display.Name : EmptyName, [this, PartSlot, Part] { Workbench->SelectPart(PartSlot, Part); })->SetSelected(Loadout.Attachments.FindRef(PartSlot) == Part);
		}
		return;
	}
	for (UAmmoDefinition* Ammo : Loadout.Weapon->AmmoTypes)
	{
		AddButton(ChoiceList, FText::GetEmpty(), Ammo->Display.Name, [this, Ammo] { Workbench->SelectAmmo(Ammo); })->SetSelected(Ammo == Loadout.Ammo);
	}
}

UHuntWorkbenchButton* UHuntWorkbenchWidget::AddButton(UPanelWidget* List, const FText& Caption, const FText& Name, TFunction<void()> Pick)
{
	UHuntWorkbenchButton* Button = CreateWidget<UHuntWorkbenchButton>(this, ButtonClass);
	Button->Setup(Caption, Name, FSimpleDelegate::CreateWeakLambda(this, MoveTemp(Pick)));
	List->AddChild(Button);
	return Button;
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
