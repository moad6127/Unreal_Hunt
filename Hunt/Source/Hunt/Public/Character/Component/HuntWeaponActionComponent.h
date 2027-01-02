// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HuntWeaponActionComponent.generated.h"

struct FHuntWeaponActionAnims;

// 팔·총이 움직이는 동작. 동시에 둘이 될 수 없다(재장전은 볼트 조작을 끊고 시작)
// FirePending = 쏜 뒤 볼트 조작을 기다림(조준 유지, 발사 막음), FireAction = 볼트 조작 중(조준 막음), Reloading = 재장전 중(쏘기·조준·질주 막음)
// Holstering·Drawing = 총을 넣거나 꺼내는 중(쏘기·조준·재장전·질주·다시 넣기 막음). 손에 든 총이 등으로 바뀌는 시점은 자세(Holstered)가 정한다
enum class EHuntWeaponAction : uint8
{
	None,
	FirePending,
	FireAction,
	Reloading,
	Holstering,
	Drawing,
};

/**
 * 총 동작(AHuntCharacter 소유): 발사, 볼트 조작, 재장전, 총 넣기·꺼내기를 진행하고 애님을 재생한다.
 * 총 자세(대기·준비·조준·넣음)는 조준·이동과 함께 쓰므로 캐릭터가 갖고, 여기서는 캐릭터 함수로 바꾼다
 */
UCLASS()
class HUNT_API UHuntWeaponActionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// 총 동작 애니메이션 슬롯. 애님은 이 슬롯이 섞인 만큼 손 IK를 끈다(손이 총 그립을 떠나 탄창을 잡도록)
	static inline const FName FirstPersonActionSlot = FName(TEXT("DefaultSlot"));
	static inline const FName ThirdPersonActionSlot = FName(TEXT("UpperBody"));
	// 1인칭 발사 동작(볼트 조작) 슬롯. ABP가 왼팔(clavicle_l 아래)은 평소 자세로 두므로 왼손 IK가 그립에 남는다
	static inline const FName FirstPersonFireActionSlot = FName(TEXT("FireAction"));

	EHuntWeaponAction GetCurrentAction() const { return CurrentAction; }
	// 총을 넣거나 꺼내는 동작 중인지
	bool IsHolsterActionPlaying() const { return CurrentAction == EHuntWeaponAction::Holstering || CurrentAction == EHuntWeaponAction::Drawing; }
	// 총 동작(재장전·볼트 조작·넣기·꺼내기) 중인지. 이 동안은 로드아웃을 바꿀 수 없다
	bool IsWeaponActionPlaying() const { return CurrentAction != EHuntWeaponAction::None; }
	// 발사 버튼을 누르고 있는지
	bool IsFireHeld() const { return bFireHeld; }
	// 내린 채 누른 발사를 총을 다 들면 쏠지
	bool IsFireAfterRaisePending() const { return bFireAfterRaise; }
	// 내린 채 누른 발사를 없던 것으로 한다
	void CancelFireAfterRaise() { bFireAfterRaise = false; }

	void StartFire();
	void StopFire();
	// 내린 채 누른 발사를 총을 다 든 뒤에 쏜다. 캐릭터가 매 틱 자세를 갱신한 뒤 부른다
	void FireAfterRaise();
	// 탄창이 덜 찼으면 볼트 조작을 끊고 바로 재장전 애니메이션을 재생한다. 탄은 완료 노티파이(CompleteReload)에서, 노티파이가 없으면 애님 끝(FinishReload)에서 채운다.
	// 끝났을 때 약실이 비어 있으면 볼트 조작으로 장전한다(탄창이 가득이고 약실만 비었으면 볼트 조작만)
	void StartReload();
	// 넣기·꺼내기 동작을 시작한다. 다른 동작(재장전·볼트 조작·넣기·꺼내기) 중이면 무시한다
	void ToggleHolster();

	// 발사 동작 애니메이션 재생. 팔이 움직이는 동작(볼트 조작)이면 잠시 조준을 유지한 뒤(발사키를 누르고 있으면 뗄 때까지) 조준을 풀고 조작한다.
	// 끝났을 때 조준 버튼을 누르고 있으면 다시 조준한다. Anims는 총몸 DA나 총 DA의 칸이어야 한다(대기 중 주소를 들고 있음)
	void PlayFireActionAnims(const FHuntWeaponActionAnims& Anims);

	// 재장전 완료 시점(1인칭 재장전 애님의 AN_ReloadComplete 노티파이: 일반 = 탄창 꽂힘, 빈 탄창 = 멈치 치기)에 탄창을 채운다
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void CompleteReload();

	// 장전 시점(1인칭 볼트 조작 애님의 AN_ChamberRound 노티파이: 볼트가 새 탄을 물고 닫힘)에 탄창에서 약실로 한 발 옮긴다
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void ChamberRound();

	// 노리쇠가 뒤로 빠져 약실이 열린 시점(볼트 조작 애님의 AN_BoltOpen 노티파이). 장전될 때까지 재장전을 무시한다
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void OpenBolt();

	// 노리쇠가 끝까지 물러난 시점(볼트 조작·볼트액션 빈 탄창 재장전 애님의 AN_EjectCase 노티파이). 약실에 남은 탄피를 뺀다
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void EjectCase();

	// 넣기·꺼내기 동작에서 총이 등 소켓에 있는 시점(1인칭 클립의 AN_HolsterSwap 노티파이). 내 총·전신 총을 손↔등으로 옮기고 애님 레이어를 같이 바꾼다
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void SwapHolsteredWeapon();

private:
	// 총 동작 애니메이션의 블렌드 인·아웃(초). 재장전이 끊은 볼트 조작이 장전 노티파이에 닿지 않는 조건이 이 값에 달려 있다(ChamberRound)
	static constexpr float ActionBlendTime = 0.2f;

	// 총 동작 애니메이션을 1인칭 팔·전신 상체·두 총 메시에 같이 재생한다. 1인칭 팔 애니메이션 길이(초)를 돌려준다(없으면 0)
	float PlayWeaponActionAnims(const FHuntWeaponActionAnims& Anims, FName FirstPersonSlot = FirstPersonActionSlot);
	// 볼트 조작을 기다리거나 하는 중이면 끊는다(타이머·상태 정리, 1인칭 발사 동작 슬롯 정지)
	void CancelFireAction();
	// 볼트 조작 애님(FireAnims)을 기다림 없이 재생해 장전한다
	void StartChamberAction();
	void StartFireAction();
	void FinishFireAction();
	void FinishReload();
	void FinishHolsterAction();

	// 발사 버튼을 누르고 있는지 / 총을 다 들면 쏠지
	bool bFireHeld = false;
	bool bFireAfterRaise = false;

	// 지금 하는 동작. 동작 중에는 준비 자세를 유지한다
	// shortcut: 복제하지 않는다(다른 플레이어에게 재장전 동작이 안 보임), 멀티 점검 때 탄약과 함께
	EHuntWeaponAction CurrentAction = EHuntWeaponAction::None;
	// 빈 탄창 재장전(탄창 0, 약실 빔)인지. 빈 탄창 재장전 애님은 노리쇠 멈춤 풀기까지 하므로 끝나면 바로 장전한다
	bool bEmptyReload = false;

	// 볼트 조작 중 약실이 열려 있음(OpenBolt ~ ChamberRound). 이 동안 누른 재장전은 무시한다
	bool bBoltOpen = false;
	FTimerHandle FireActionTimer;

	// 쏜 뒤 기다리는 볼트 조작 애님. 타이머가 끝나고 발사키를 떼면 조작을 시작한다
	const FHuntWeaponActionAnims* PendingFireAnims = nullptr;
	FTimerHandle FireActionDelayTimer;
};
