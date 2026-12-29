# Unreal_Hunt


Unreal Engine 5.8과 C++로 만들고 있는 1인칭 사냥 게임 프로젝트입니다. (현재 개발 중)

theHunter: Call of the Wild 같은 사냥 게임에 총기 부착물 개조(조준경, 손잡이, 총구, 개머리판 등) 기능을 더해, 부착물을 바꾸면 총의 반동과 조준 속도, 배율이 눈에 띄게 달라지는 것을 목표로 하고 있습니다.

이 프로젝트는 Claude Code와 언리얼 엔진 MCP를 연결해 개발하고 있습니다. 무엇을 만들지와 완료 판단은 제가 하고, 구현은 AI에 맡기는 방식으로 진행하며, 언리얼 엔진 MCP의 기본 도구로 애니메이션 블루프린트를 다룰 수 없는 부분은 MCP 도구를 플러그인으로 직접 만들어 사용하고 있습니다.




<details><summary> 구분</summary>
<p>

 * [AI 개발 환경](#AI-개발-환경)

 * [HuntAnimTools](#HuntAnimTools)

 * [Character](#Character)

 * [Weapon](#Weapon)

 * [Attachment](#Attachment)

 * [진행 상황](#진행-상황)

</p>
</details>
<br/> <br>

-----------------------------------------------------
## AI 개발 환경

| 항목 | 내용 |
|---|---|
| 엔진 | Unreal Engine 5.8.4 (Blank 템플릿, C++) |
| IDE | Visual Studio 2022 (MSVC 14.44, 언리얼 엔진 공식 문서대로 설정) |
| AI | Claude Code + 언리얼 엔진 MCP 플러그인 (`ModelContextProtocol`, `AllToolsets`, `Terminal`) |

- [CLAUDE.md](https://github.com/moad6127/Unreal_Hunt/blob/master/Hunt/CLAUDE.md)
- [.mcp.json](https://github.com/moad6127/Unreal_Hunt/blob/master/Hunt/.mcp.json)

```json
{
	"mcpServers":
	{
		"unreal-mcp":
		{
			"type": "http",
			"url": "http://127.0.0.1:8000/mcp"
		}
	}
}
```

- **MCP 연결**: 에디터의 플러그인 창에서 `ModelContextProtocol`, `AllToolsets`, `Terminal`을 켜면 에디터가 실행될 때 MCP 서버가 열립니다. 이 주소를 `.mcp.json`에 등록해 Claude Code가 에셋과 블루프린트를 직접 보고 고칠 수 있게 했습니다.

- **CLAUDE.md**: 빌드 명령, 마일스톤별 완료 기준, 설계 원칙, 작업 규칙을 적어 두고 AI가 항상 같은 기준으로 작업하도록 했습니다.

- **라이브 코딩 끄기**: 라이브 코딩이 켜져 있으면 명령줄 빌드와 충돌해서 꺼 두고 사용합니다.

***CLAUDE.md 작업 규칙 (일부)***

> 뼈대는 C++, 내용물은 에디터, 실험은 블루프린트.

> 각 작업은 "무엇이 되면 끝인지"를 마일스톤 완료 기준에 맞춰 정하고, 끝나면 그 기준으로 확인한다.

> 같은 문제로 두 번 거부되면 값 조정을 멈춘다. 원인을 다시 찾고, 방식이 다른 안 2~3개를 비교한 뒤 진행한다.

> 도구가 부족해도 바로 추가하지 않는다. 어떤 작업을 할 수 있게 되는 도구인지 사용자에게 먼저 설명하고, 허락을 받은 뒤에 추가한다.

***작업 진행 방식***

1. 원하는 동작을 말로 설명합니다.
2. AI가 원인과 수정안, 완료 기준을 계획 문서로 정리하면 확인한 뒤 진행시킵니다.
3. 에디터와 PIE에서 직접 실행해 완료 기준을 확인합니다. 발 위치처럼 눈으로 판단하기 어려운 부분은 측정 스크립트로 수치를 확인합니다.
4. 확인이 끝나면 계획 문서의 상태를 갱신하고 커밋합니다.

<br>

## HuntAnimTools

언리얼 엔진 MCP의 기본 도구로는 애니메이션 블루프린트의 스테이트 머신이나 전환, 애님 노드 삭제 같은 기능을 쓸 수 없어서, 필요한 기능을 MCP 도구 플러그인으로 직접 만들었습니다.

- [HuntAnimGraphToolset h](https://github.com/moad6127/Unreal_Hunt/blob/master/Hunt/Plugins/HuntAnimTools/Source/HuntAnimTools/Private/HuntAnimGraphToolset.h)
- [HuntAnimGraphToolset C++](https://github.com/moad6127/Unreal_Hunt/blob/master/Hunt/Plugins/HuntAnimTools/Source/HuntAnimTools/Private/HuntAnimGraphToolset.cpp)

```C++
UCLASS(BlueprintType)
class UHuntAnimGraphToolset : public UToolsetDefinition
{
	GENERATED_BODY()

public:
	UFUNCTION(meta = (AICallable), Category = "HuntAnimGraph")
	static TArray<FString> ListGraphs(UBlueprint* Blueprint);

	UFUNCTION(meta = (AICallable), Category = "HuntAnimGraph")
	static FString DescribeGraph(UEdGraph* Graph);

	...
};
```

```C++
UEdGraphNode* UHuntAnimGraphToolset::AddTransition(UEdGraphNode* From, UEdGraphNode* To)
{
	...
	UEdGraphPin* Output = FindDirectionPin(From, EGPD_Output);
	UEdGraphPin* Input = FindDirectionPin(To, EGPD_Input);

	...
	// 스키마가 사람이 화살표를 그릴 때와 같은 경로로 전환 노드를 만든다
	if (!From->GetGraph()->GetSchema()->TryCreateConnection(Output, Input))
	{
	...
}
```

- **AI 호출 도구**: `UToolsetDefinition`을 상속하고 함수에 `AICallable`을 붙여, MCP 서버에서 AI가 직접 호출할 수 있는 도구로 등록했습니다.

- **사람과 같은 편집 경로**: 전환을 만들 때 스키마의 `TryCreateConnection`을 사용해, 에디터에서 사람이 화살표를 그릴 때와 같은 방식으로 노드가 만들어지도록 했습니다.

| 도구 | 기능 |
|---|---|
| `ListGraphs`, `DescribeGraph` | 스테이트 머신, 전환 규칙까지 포함한 그래프 구조 읽기 |
| `AddState`, `AddConduit`, `AddTransition`, `SetEntryState` | 스테이트 머신에 스테이트와 전환 추가 |
| `RenameNode`, `RemoveNodes`, `CopyNodes`, `MoveNodes` | 애님 노드 편집, 그래프 간 복사와 이동 |
| `AddBlendPin`, `CompileWithMessages` | 블렌드 핀 추가, 컴파일 결과 확인 |
| `AddLayerFunction`, `ImplementLayerInterface`, `AddLinkedLayerNode` | 총 계열별 애님 레이어 만들기와 연결 |

<br>

## Character


멀티플레이를 대비해 배틀그라운드처럼 메시 3개(전신, 1인칭 팔, 하체)로 1인칭 캐릭터를 구성했습니다.

- [HuntCharacter h](https://github.com/moad6127/Unreal_Hunt/blob/master/Hunt/Source/Hunt/Public/Character/HuntCharacter.h)
- [HuntCharacter C++](https://github.com/moad6127/Unreal_Hunt/blob/master/Hunt/Source/Hunt/Private/Character/HuntCharacter.cpp)

```C++
	// 전신은 다른 사람만 본다. WorldSpaceRepresentation이 내 화면에서 숨기고 그림자만 남긴다
	GetMesh()->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	...

void AHuntCharacter::CreateFirstPersonArms()
{
	// 1인칭 팔: 카메라에 붙어 시선과 함께 움직인다
	FirstPersonArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonArms"));
	FirstPersonArms->SetupAttachment(FirstPersonCamera);
	FirstPersonArms->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	FirstPersonArms->SetOnlyOwnerSee(true);
	FirstPersonArms->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	...
}

	...
	// 하체 메시는 전신 포즈를 그대로 따라간다
	FirstPersonLegs->SetLeaderPoseComponent(GetMesh());
```

- **전신 메시**: 다른 플레이어에게만 보이고, 내 화면에는 `WorldSpaceRepresentation`으로 그림자만 남깁니다.

- **1인칭 팔**: 카메라에 붙어 시선과 함께 움직이고, 내 총은 1인칭 팔에 붙습니다.

- **하체**: `SetLeaderPoseComponent`로 전신 포즈를 따라가, 아래를 내려다보면 다리와 그림자가 보입니다.

- **카메라**: 위치는 전신의 머리 뼈를 보간으로 따라가고, 회전은 컨트롤 회전을 사용해 머리 흔들림이 화면에 실리지 않게 했습니다.

<br>

## Weapon


- [HuntWeapon h](https://github.com/moad6127/Unreal_Hunt/blob/master/Hunt/Source/Hunt/Public/Weapon/HuntWeapon.h)
- [HuntWeapon C++](https://github.com/moad6127/Unreal_Hunt/blob/master/Hunt/Source/Hunt/Private/Weapon/HuntWeapon.cpp)

### 조준과 발사

```C++
FVector AHuntWeapon::GetAimDirection(const APawn* OwnerPawn, const FVector& MuzzleLocation) const
{
	...
	const FVector ViewDirection = ViewRotation.Vector();
	const FVector AimDirection = (GetZeroPoint(ViewLocation, ViewDirection, MuzzleLocation) - MuzzleLocation).GetSafeNormal();

	// 벽에 막혀 총을 내린 만큼 크로스헤어 대신 총구가 향한 방향으로 쏜다
	const AHuntCharacter* Character = Cast<AHuntCharacter>(OwnerPawn);
	const float WallBlockAlpha = Character ? Character->GetWallBlockAlpha() : 0.f;
	return FMath::Lerp(AimDirection, Mesh->GetRightVector(), WallBlockAlpha).GetSafeNormal();
}

FVector AHuntWeapon::GetZeroPoint(const FVector& ViewLocation, const FVector& ViewDirection, const FVector& MuzzleLocation) const
{
	const FVector ZeroPoint = ViewLocation + ViewDirection * GetZeroDistance() * 100.f;
	...
	// 그 거리까지 떨어지는 양 ½·g·t²만큼 올려 겨누면 탄이 영점에서 조준선을 지난다
	return ZeroPoint + FVector::UpVector * (0.5f * Gravity * FlightTime * FlightTime);
}
```

- **발사 방향과 영점**: 탄은 총구에서 나가고, 시선 위 영점 거리 지점을 낙차만큼 올린 점을 향합니다. 그래서 영점 거리에서는 조준선에 맞고, 더 멀면 낙차만큼 아래에 맞습니다. 영점은 위·아래 화살표로 100m씩 바꿀 수 있습니다.

- **총알 데이터**: 탄속, 반동 배율, 탄피 메시는 총이 아니라 총알 DataAsset(`AmmoDefinition`)에 두고, 총은 어떤 총알을 쓰는지만 가집니다.

- **총구 위치**: 소음기 같은 총구 부착물이 있으면 부착물 끝의 `Socket_Muzzle`에서, 없으면 핸드가드 총열 끝이나 총 메시의 총구에서 탄이 나갑니다.

### 벽 앞에서 총 내리기

```C++
void AHuntCharacter::UpdateWallBlock(float DeltaSeconds)
{
	float Target = 0.f;
	if (EquippedWeapon && IsWeaponInHands())
	{
		...
		// 시작부터 벽 안이면 Distance가 0이라 총을 다 내린다
		if (GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(WallBlockSweepRadius), Params))
		{
			Target = FMath::GetMappedRangeValueClamped(FVector2D(WallBlockFullDistance, WallBlockStartDistance), FVector2D(1.f, 0.f), Hit.Distance);
		}
	}
	WallBlockAlpha = FMath::FInterpTo(WallBlockAlpha, Target, DeltaSeconds, WallBlockInterpSpeed);
}
```

- **구 스윕 검사**: 카메라 앞을 구 스윕으로 검사해 벽과의 거리에 따라 `WallBlockAlpha`(0~1)를 만들고, 애니메이션 블루프린트가 총을 내린 자세를 그만큼 섞습니다.

- **조준 제한**: 총을 내린 동안에는 조준할 수 없고, 탄은 크로스헤어 대신 총구 방향으로 나갑니다.

### 조준경이 잘리지 않게 하기

```C++
void AHuntCharacter::UpdateCameraView(float AimBlend)
{
	FirstPersonCamera->SetRelativeLocation(HeadCameraLocation);
	FirstPersonCamera->SetFieldOfView(FMath::Lerp(DefaultFOV, GetAimFOV(), AimBlend));
	FirstPersonCamera->SetFirstPersonFieldOfView(FMath::Lerp(DefaultFOV, GetAimFirstPersonFOV(), AimBlend));
	// 평소 배율(0.4)이면 근평면이 멀어져 접안렌즈가 잘려, 조준 중에는 1로 둔다
	FirstPersonCamera->SetFirstPersonScale(FMath::Lerp(DefaultFirstPersonScale, 1.f, AimBlend));
}
```

- **First Person Scale 보간**: 조준경을 달고 쏘면 반동 때문에 렌즈가 잘리는 문제가 있었습니다. 원인은 1인칭 화면 배율 0.4에서 근평면이 실제 조준경 눈 거리보다 멀어지는 것이어서, 조준 중에만 배율을 1까지 보간해 해결했습니다.

- **배율과 총 크기 분리**: 세상을 그리는 시야각과 총을 그리는 시야각을 따로 두어, 고배율로 조준해도 총은 커지지 않습니다. 조준경 화면은 별도 캡처 없이 시야각 축소와 렌즈 머티리얼 마스킹으로 만듭니다.

<br>

## Attachment


총 본체와 부착물을 `UPrimaryDataAsset`으로 만들어 코드에 수치를 넣지 않고, 장착 상태는 `WeaponAttachmentComponent` 한 곳에서 관리합니다.

- [WeaponAttachmentComponent h](https://github.com/moad6127/Unreal_Hunt/blob/master/Hunt/Source/Hunt/Public/Weapon/Attachment/WeaponAttachmentComponent.h)
- [WeaponAttachmentComponent C++](https://github.com/moad6127/Unreal_Hunt/blob/master/Hunt/Source/Hunt/Private/Weapon/Attachment/WeaponAttachmentComponent.cpp)
- [AttachmentDefinition h](https://github.com/moad6127/Unreal_Hunt/blob/master/Hunt/Source/Hunt/Public/Weapon/Attachment/AttachmentDefinition.h)
- [AttachmentTypes h](https://github.com/moad6127/Unreal_Hunt/blob/master/Hunt/Source/Hunt/Public/Weapon/Attachment/AttachmentTypes.h)

| 슬롯 | 소켓 | 바뀌는 느낌 |
|---|---|---|
| Chassis (필수) | `Socket_Chassis` | 손 자세, 반동, 조준 속도 |
| Handguard (필수) | `Socket_Handguard` | 조준 속도, 레일이 있으면 앞손잡이를 달 수 있음 |
| Magazine (필수) | `Socket_Magazine` | 장탄수, 조준 속도 |
| Optic | `Socket_Optic` | 배율, 조준 속도, 영점 범위 |
| Muzzle | `Socket_Muzzle` | 반동, 발사음, 총구 화염 |
| Underbarrel | `Socket_Underbarrel` | 반동, 탄퍼짐, 조준 속도, 왼손 자세 |
| Stock | `Socket_Stock` | 반동, 조준 속도 |
| PistolGrip | `Socket_PistolGrip` | 오른손 자리 |

```C++
bool UWeaponAttachmentComponent::EquipAttachment(UAttachmentDefinition* Attachment)
{
	...
	FString Reason;
	if (!CanEquipByTags(Attachment, Reason))
	{
		UE_LOG(LogHunt, Warning, TEXT("%s: %s 장착하지 않음"), *Attachment->GetName(), *Reason);
		return false;
	}

	// 슬롯이 붙는 소켓 이름은 Socket_<슬롯>. 소켓이 어디에도 없으면 그 총에는 이 슬롯이 없다
	...
	USceneComponent* ParentMesh = FindParentMesh(Attachment, SocketName);
	if (!ParentMesh)
	{
		...
		return false;
	}

	AttachSlotMesh(Attachment, ParentMesh, SocketName);
	SwapHiddenBone(Attachment);
	EquippedAttachments.Add(Attachment->Slot, Attachment);
	...
	return true;
}
```

```C++
bool AHuntCharacter::ApplyLoadout(const FHuntWeaponLoadout& NewLoadout)
{
	...
	// 1인칭 총이 실제로 단 결과(거부된 것은 빠짐)를 원본으로 적고, 나머지 두 총은 그 결과대로 단다
	EquippedWeapon->GetAttachments()->EquipLoadout(NewLoadout);
	Loadout = EquippedWeapon->GetAttachments()->MakeLoadout();
	BodyWeapon->GetAttachments()->EquipLoadout(Loadout);
	LensWeapon->GetAttachments()->EquipLoadout(Loadout);
	...
}
```

- **태그로 호환 판단**: 부착물마다 필요한 태그(`RequiredTags`)와 막는 태그(`BlockedTags`)를 적습니다. 레일이 있는 핸드가드만 레일 태그를 주기 때문에, 레일이 없는 클래식 핸드가드에는 앞손잡이가 달리지 않습니다. 새 총이나 부착물을 넣을 때 허용 목록을 고칠 필요가 없습니다.

- **소켓으로 슬롯 판단**: `Socket_<슬롯>` 소켓이 있으면 그 총에 그 슬롯이 있습니다. 핸드가드나 총몸 같은 필수 부품의 메시에 소켓이 있으면 총 대신 그 부품에 붙습니다.

- **개조 상태는 한 곳에**: 원본은 캐릭터가 가진 `FHuntWeaponLoadout` 하나이고, 총 액터 3개(1인칭, 전신, 조준경 렌즈 속)는 그대로 조립만 합니다. 부착물을 바꿀 때마다 처음부터 다시 달아, 바꾼 순서와 상관없이 같은 결과가 나옵니다.

- **거부되면 되돌리기**: 맞지 않는 부착물은 로그에 이유를 남기고 원래 구성으로 되돌립니다.

- **기본 부품 숨기기**: 총 메시에 뼈로 들어 있는 기본 부품(탄창 등)은 부착물을 달면 `HideBoneByName`으로 숨깁니다.

- **손잡이 그립**: 손잡이를 달면 1인칭과 3인칭 왼손이 손잡이 메시의 소켓을 기준으로 손잡이를 쥐도록 했습니다.

<br>

## 진행 상황

각 단계는 완료 기준을 에디터와 PIE에서 확인한 뒤에 다음 단계로 넘어갑니다.

| 단계 | 내용 | 완료 기준 | 상태 |
|---|---|---|---|
| M1 | 총기 기본 + 캐릭터 | 하체와 그림자가 보이고, 총 두 종의 반동이 확실히 다르고, PIE 2인에서 서로의 몸과 총이 보임 | 완료 |
| M2 | 부착물 시스템 | 에디터에서 부착물을 바꾸면 메시가 붙고 스탯이 바뀌며, 호환되지 않는 부착물은 거부됨 | 진행 중 |
| M3 | 개조 UI, 작업대 | 마우스만으로 개조를 끝낼 수 있음 | 예정 |
| M4 | 사냥 루프 (사슴, 배회 → 경계 → 도주 AI) | 사슴을 발견해 쏘고 잡을 수 있음 | 예정 |
| M5 | 진행 루프 (보상, 부착물 해금, 세이브) | 사냥 → 개조 → 재사냥이 한 바퀴 돎 | 예정 |

***M2 세부 진행***

- [x] 부착물 장착, 메시 부착, 호환되지 않는 부착물 거부
- [x] 총 두 종을 총몸, 핸드가드, 탄창으로 나누고 태그로 호환 판단
- [x] 최종 스탯 계산 `ComputeFinalStats`
- [x] 부착물 에셋 6개
- [x] 손잡이 왼손 IK (1인칭, 3인칭)
- [x] 조준경 배율, 렌즈, 레티클, 영점 조절
- [x] 발사, 볼트 조작, 재장전 애니메이션
- [x] 카메라 펀치, 총소리, 총구 화염, 탄피 배출
- [ ] 탄착 이펙트
