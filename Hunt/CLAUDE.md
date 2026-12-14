# CLAUDE.md


## Rules
- 항상 한국어로 답변한다.
- 코드를 작성하거나 수정할 때는 karpathy-guidelines 스킬을 먼저 불러와서 따른다.



This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

`Hunt` is an Unreal Engine **5.8** C++ project (created from the Blank template, hence the `TP_Blank` → `Hunt` game-name redirects in `Config/DefaultEngine.ini`). It has a single runtime module (`Source/Hunt`). Engine is installed at `C:\Program Files\Epic Games\UE_5.8` (a 5.7 install also exists. Don't use it).

## Build commands (PowerShell)

```powershell
$UE = "C:\Program Files\Epic Games\UE_5.8\Engine"

# Build the editor target (what you need after changing C++)
& "$UE\Build\BatchFiles\Build.bat" HuntEditor Win64 Development -Project="$PWD\Hunt.uproject" -WaitMutex

# Build the standalone game target
& "$UE\Build\BatchFiles\Build.bat" Hunt Win64 Development -Project="$PWD\Hunt.uproject" -WaitMutex

# Regenerate Visual Studio project files (after adding/removing source files or modules)
& "$UE\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe" -projectfiles -project="$PWD\Hunt.uproject" -game -engine
```

- Building `HuntEditor` fails while the editor has the project open with Live Coding enabled. Either close the editor or compile via Live Coding (Ctrl+Alt+F11 in the editor). Header changes (new `UPROPERTY`/`UFUNCTION`, new classes) generally need a full editor restart and rebuild.
- There are no automated tests or lint configuration in the project yet.

## Code layout & conventions

- Module: `Source/Hunt` (`Hunt.Build.cs`, deps: Core, CoreUObject, Engine, InputCore, EnhancedInput). Targets are `Source/Hunt.Target.cs` (Game) and `Source/HuntEditor.Target.cs` (Editor), both `BuildSettingsVersion.V7` / `EngineIncludeOrderVersion.Unreal5_8`.
- Classes are grouped by feature subfolder, mirrored between `Public/` and `Private/` (e.g. `Public/Character/HuntCharacter.h` ↔ `Private/Character/HuntCharacter.cpp`). Includes use the subfolder path: `#include "Character/HuntCharacter.h"`. Exported classes use `HUNT_API`.
- One class per header. Attachment code lives in `Weapon/Attachment/` (attachment definitions, `WeaponAttachmentComponent`); enums/structs shared by two or more attachment classes go in `Weapon/Attachment/AttachmentTypes.h`, types used by one class stay in that class's header.
- Input uses **Enhanced Input** (`DefaultInput.ini` sets `EnhancedPlayerInput` / `EnhancedInputComponent`). Bind actions through `UEnhancedInputComponent` and Input Mapping Contexts rather than legacy axis/action mappings.
- Content: `Content/Asset/Characters/Mannequins` holds the Manny/Quinn meshes and pistol/rifle/unarmed animation sets. `Content/Map/Hub.umap` is the `GameDefaultMap` (hub + shooting range blockout, targets at 25/50/100/200/300m). `EditorStartupMap` is also Hub; `Content/Map/DefaultMap.umap` is the old test map.

## Editor MCP integration

The project enables the `ModelContextProtocol`, `AllToolsets` and `Terminal` plugins. When the editor is running they expose an MCP server at `http://127.0.0.1:8000/mcp`, registered in `.mcp.json` as `unreal-mcp`. Use those tools to inspect or edit assets, levels and Blueprints. If the server is unreachable (ECONNREFUSED), the editor is not running. `.uasset`/`.umap` files are binary and cannot be edited as text.

**애니메이션 블루프린트(ABP) 작업에는 프로젝트 플러그인 `Plugins/HuntAnimTools`를 쓴다.** MCP 툴셋 이름은 `HuntAnimTools.HuntAnimGraphToolset`이다.

- 도구: `ListGraphs`, `DescribeGraph`, `AddState`, `AddConduit`, `AddTransition`, `SetEntryState`, `RenameNode`, `RemoveNodes`, `CopyNodes`, `MoveNodes`, `AddBlendPin`, `CompileWithMessages`, `AddLayerFunction`(레이어 인터페이스에 레이어·입력 포즈), `ImplementLayerInterface`(ABP가 인터페이스 구현), `AddLinkedLayerNode`(레이어 노드 배치).
- 스테이트·전환 추가, 애님 노드 삭제, 그래프 간 복사·이동은 이 도구로 직접 한다. T3D 붙여넣기나 사용자 손작업을 요청하지 않는다. 다른 프로젝트에서 잘라 온 T3D는 붙여넣지 않는다(에디터 충돌).
- 일반 노드 생성·핀 연결·전환 규칙 그래프는 `BlueprintTools`, 노드·전환 속성은 `ObjectTools`로 한다.
- 도구가 부족해도 바로 추가하지 않는다. 어떤 작업을 할 수 있게 되는 도구인지 사용자에게 먼저 설명하고, 허락을 받은 뒤에 추가한다.




# Hunt

theHunter: Call of the Wild 스타일 사냥 게임에 **총기 부착물(스코프, 손잡이, 총구, 개머리판) 개조** 기능을 넣는 프로젝트입니다.
기존 서바이벌 게임과는 **별개의 새 프로젝트**입니다.

## 목표와 범위

- **1차 목표:** 싱글플레이 수직 슬라이스로 "총기 개조가 재밌다"를 증명한다. 멀티플레이는 M5 이후에 결정한다.
- **핵심 재미 3가지**
  1. 부착물을 바꾸면 총의 느낌(반동, 조준 속도, 배율, 소음)이 눈에 띄게 달라진다.
  2. 개조 화면(작업대)을 보는 맛이 있다.
  3. 개조한 총으로 사냥하는 게 만족스럽다.
- **M5 전에는 만들지 않는다:** 멀티플레이 본격 구현, 넓은 오픈월드, 날씨·바람 시뮬레이션, 여러 동물 종, 복잡한 인벤토리, 캐릭터 커스터마이징

## 프로젝트 설정

| 항목 | 내용 |
|---|---|
| 엔진 | Unreal Engine 5.8.x |
| 생성 방식 | Games → Blank → C++ (Starter Content 없음) |
| 프로젝트(모듈) 이름 | `Hunt` (`HUNT_API`, `HuntCharacter` 등). 게임 제목은 나중에 따로 정함 |
| 시점·캐릭터 | 1인칭 + **메시 3개(전신·1인칭 팔·하체)로 구성한 배그식 캐릭터** (멀티 대비) |
| 캐릭터 에셋 | 기본 Manny (`UE5_Mannequin_Skeleton`). 5.8 Third Person 임시 프로젝트에서 에셋만 Migrate, 템플릿 코드는 가져오지 않음 |
| 입력 | Enhanced Input (`Hunt.Build.cs`에 `EnhancedInput` 모듈 필요) |

- MCP 플러그인은 5.8에서 **실험(Experimental)** 기능이다. 핵심 구조가 MCP에 의존하면 안 된다.
- Visual Studio는 `Hunt.sln`으로 연다. 5.8에는 `.slnx`로 열면 C++ 클래스 이동이 새 VS 창을 띄우는 버그가 있다.

## 핵심 시스템 설계: 본체 + 슬롯 + 부착물

| 요소 | 역할 | 구현 방식 |
|---|---|---|
| `WeaponDefinition` | 총 본체(바디)의 기본 스탯, 바디가 주는 태그(`GrantedTags`), 필수 부품(`Required Parts`: `Chassis`·`Handguard`·`Magazine` 변수, 값이 있으면 그 슬롯은 필수), 선택 출고 부착물(`DefaultAttachments`). 슬롯이 있는지는 소켓(`Socket_<슬롯>`, 바디 또는 필수 부품 메시)이 정한다 | `UPrimaryDataAsset` |
| `AttachmentDefinition` | 슬롯 종류, 메시, 숨길 바디 뼈(`HiddenBone`, 달면 숨기고 떼면 보임. 뼈 이름은 모든 총 공통: `b_gun_sight`·`b_gun_mag`·`b_gun_handguard`), 스탯 배율, 태그(`GrantedTags`·`RequiredTags`·`BlockedTags`) | `UPrimaryDataAsset` |
| 장착 가능 판단 | 총의 태그(바디 + 장착된 부착물 + 종류 태그 `Attachment.<슬롯>`)에 `RequiredTags`가 모두 있고 `BlockedTags`가 없으면 장착. 레일 장비는 레일 태그만 요구(공용), 몸체 결합 부품만 `Weapon.*` 요구. 필수 부품 → 하위 부착물 순서, 필수 부품이 바뀌면 하위만 재검사. 태그 정의는 `Config/DefaultGameplayTags.ini` | `GameplayTags` |
| `WeaponAttachmentComponent` | 장착 상태 관리, 소켓에 메시 부착, 최종 스탯 계산 | C++ `UActorComponent` |
| 최종 스탯 | 기본값 + 부착물 보정치 합산 | 한 함수로 계산 (`ComputeFinalStats`) |

### 설계 원칙

- **스탯:** 반동, 탄퍼짐, 조준 속도(ADS), 스코프 배율, 소음. 필요한게 있다면 사용자에게 필요를 설명한후 허락을 하면 추가한다.
- **동작 애님(발사·재장전) 고르기:** 총 구성 태그로 고른다. 총몸 DA → 총 DA의 `ActionAnimSets`(항목 = `RequiredTags` + 동작별 애님)에서 동작마다 태그가 맞고 칸이 비어 있지 않은 첫 항목(`AHuntWeapon::GetActionAnims`). 손잡이 DA는 애님 대신 모양 태그(`Grip.Shape.*`)만 준다. 새 총은 자기 목록만, 같은 모양 손잡이는 추가 작업 없음.
- **스코프 배율:** FOV 축소 + 렌즈 머티리얼 마스킹. SceneCapture(PIP)는 성능 비용 때문에 쓰지 않는다. 배율은 실제 시야 기준: 조준 중 접안렌즈 원이 조준경의 실제 시야(`FieldOfViewAt100mAt1x / Magnification`, 100m에서 보이는 폭)를 정확히 보이도록 세상 FOV를 정한다(`AHuntCharacter::GetAimFOV`, 레티클 mil = 실제 mil). 조준 중 접안렌즈는 모든 총에서 눈 거리 9cm(`ScopeEyeRelief`, 조준 정렬이 팔을 앞뒤로도 옮김)·렌즈 지름 화면 높이 70%(`ScopeLensScreenRadius`)로 같게 보인다. 스코프 섀도는 접안렌즈 원과 앞 렌즈(`MPC_ScopeLens`의 `ScopeObjective`) 원이 겹치는 곳만 밝게 한다(`M_ScopeReticle`, 세기 `ShadowGain` 1 = 실제). 렌즈 원 안의 1인칭 총·팔은 `MF_ScopeLensMask`가 자르고, 대신 세상 FOV로 그리는 복제 총(`LensWeapon`, Custom Primitive Data 0 = 1)을 앞 렌즈 시점으로 당겨 보여 준다(저배율에서만 총열이 보임).
- **조준(ADS) 중 이동 제한 (예정):** ADS 중에는 달리기를 할 수 없고, 걷기 속도도 평소보다 더 낮춘다. 따라서 달리기 애니메이션은 조준하지 않은 상태(허리 사격 자세)에서만 쓰인다.
- **발사 방향과 영점(Zeroing, 배그식 각도 고정):** 탄은 총구에서 나가고, 시선 위 영점 거리 지점을 그 거리의 낙차(½·g·t²)만큼 올린 점을 향한다(`AHuntWeapon::GetZeroPoint`). 그래서 영점 거리에서 크로스헤어를 지나고, 더 가까우면 조준경 높이만큼 아래, 멀면 낙차만큼 아래에 맞는다. 영점 거리는 조준경 DA `ZeroDistance`(없으면 100m). 다음 단계: PgUp/PgDn 영점 조절·화면 표시(`Docs/AttachmentPlan.md` 4단계).
- **벽 앞 총 내리기 (구현됨, 보강 예정):** 카메라 기준 총 쪽 오프셋에서 구 스윕으로 앞을 검사해 `WallBlockAlpha`(0~1)를 만들고(`AHuntCharacter::UpdateWallBlock`), 전신·1인칭 ABP가 내린 자세 애디티브(`A_Rifle_LoweredArms_Additive`)를 그만큼 섞는다. 내린 동안은 조준 불가, 전신 AO Pitch 제거, 크로스헤어 흐림, 탄은 총구 방향으로 나간다. **다음 단계에서 할 것:** ① 총 내리기는 지형지물(`WorldStatic`·`WorldDynamic`)에만 반응하고 캐릭터·동물(`Pawn`) 앞에서는 내리지 않아 근접 사격이 되게 한다(세부 규칙이 필요해지면 전용 트레이스 채널로). ② 근접 사격 판정 보강: 카메라→총구 검사(`AHuntWeapon::GetSpawnLocation`)가 `Pawn`도 막도록 해서, 총구가 상대 몸 속이면 몸 표면에서 탄이 생겨 맞게 한다. 캡슐 크기는 바꾸지 않는다. 1인칭 총이 생명체 몸에 박혀 보이는 것은 당분간 허용한다.
- **소켓 이름 규칙:** 부착 슬롯은 `Socket_<슬롯>`(`Socket_Optic`, `Socket_Muzzle`, `Socket_Underbarrel`, `Socket_Magazine`, `Socket_Stock`(개머리판), `Socket_Chassis`(총몸), `Socket_PistolGrip`(권총 손잡이, 손잡이가 따로인 총몸 메시에만. 기본 손잡이는 총몸 DA의 `DefaultPistolGrip`), `Socket_Tactical`, `Socket_Handguard`, `EHuntAttachmentSlot` 이름과 같음), ADS 정렬용 `Socket_Sight`, 3인칭 왼손 IK 목표 `Socket_LeftHand`(지향사격)·`Socket_LeftHand_ADS`(조준)·`Socket_LeftHand_Relaxed`(대기, 필요할 때만)(총 메시마다 추가, 손잡이 메시에 있으면 손잡이 것을 쓰고 회전까지 맞춤), 1인칭 왼손목 위치 `Socket_LeftHand_FP`(1인칭 그립 포즈의 hand_l이 닿는 곳, 총·손잡이 메시마다 추가). `Socket_Sight`는 기능이 없어도 M1부터 이름을 약속해 둔다.
- **1인칭 캐릭터 (배그식, 메시 3개):** 전신 메시는 다른 사람에게만 보이고 내 화면에는 그림자만 남긴다(`WorldSpaceRepresentation`). 내 화면에는 카메라에 붙은 **1인칭 팔**(`SK_Arms`, `FirstPerson`, 1인칭 ABP)과 전신 포즈를 Leader Pose로 따라가는 **하체**(`SK_Legs`)만 보인다. 카메라 위치는 전신의 머리 뼈를 보간으로 따라가고 회전은 컨트롤 회전을 쓴다. 내 총은 1인칭 팔에, 다른 사람 총은 전신 손에 붙는다. 3인칭(전신) 총 = `ik_hand_gun` ← Copy Bone(`weapon_r`). 3인칭 ABP는 총 동작 슬롯 앞에서 `weapon_r`을 `hand_r`에 고정하므로(애님마다 weapon_r 값이 달라서) 평소 총은 손 기준이고, 손이 총을 놓는 클립(볼트 조작·재장전)은 `weapon_r`에 총 위치를 굽는다(`weapon_r` = 총 × grip⁻¹, 노티파이로 총을 옮겨 붙이지 않음). 총이 카메라에 고정되므로 걸을 때 흔들림은 1인칭 애니메이션에 들어 있는 것만 보인다. 1인칭 팔 애니메이션은 LPSP 원본을 손·`ik_hand_gun`의 메시 공간 위치 그대로 Manny로 리타깃한 것(`Asset/Characters/LPSP/AnimationsFP`, 리타깃 원본·설정은 정리함)이라 메시 공간이 곧 카메라 공간(머리 = 원점, +Y = 정면)이다. 그래서 팔은 카메라에 고정(Yaw -90)으로 붙이고, 내 총은 LPSP처럼 `ik_hand_gun`에 붙인다. 1인칭 왼손은 손 모양·팔꿈치를 그립 포즈 애니메이션(`Asset/Characters/FirstPerson/A_FP_Rifle_*_Pose_Grip`)이 정하고, 손목 위치만 Two Bone IK로 총의 `Socket_LeftHand_FP`에 맞춘다(소켓이 없으면 IK 끔). ADS 정렬(가늠자를 화면 중앙에)은 팔 자세는 그대로 두고 팔 컴포넌트 전체를 옮겨 맞춘다(`Socket_Sight`). 애님 인스턴스는 메시별로 나눈다: 전신 `UHuntAnimInstance`(`ABP_Hunt_ThirdPerson`), 1인칭 팔 `UHuntFirstPersonAnimInstance`(`ABP_Hunt_FirstPersonArms`).
- **총 계열 애님 레이어 (Lyra 방식):** 메인 ABP는 총과 무관한 것(다리·이동·멈춤·기울기·시선·발 IK, 블렌드 구조와 가중치)만 맡고, 총마다 다른 포즈 자리에는 레이어 노드(`ALI_HuntWeapon3P` 15개, `ALI_HuntWeaponFP` 5개)만 둔다. 레이어 내용은 부모 레이어 ABP(`Blueprints/Character/Layers/ABP_Hunt3P_LayersBase`·`ABP_HuntFP_LayersBase`, C++ `UHuntWeaponLayersAnimInstance`·`UHuntFirstPersonWeaponLayersAnimInstance`)에 있고, 계열 자식(`Asset/Characters/WeaponAnims/<계열>/`)은 애니메이션 변수 기본값만 바꾼다. 총 DA의 `ThirdPersonAnimLayers`·`FirstPersonAnimLayers`를 장착 때 연결한다(`AHuntCharacter::LinkWeaponAnimLayers`). 레이어가 읽는 메인 값은 레이어 부모 클래스가 같은 이름으로 복사한다. 계획·기록은 `Docs/AnimLayerPlan.md`.
- **레벨 구조 (11-29 결정):** 게임 시작 맵 = 허브(사냥 기지). 허브 안에 사격장(영점용 거리별 과녁)·작업대(M3)·상점(M5)·사냥터 출발 지점(M4)을 모아 개조 → 시험 사격을 맵 이동 없이 한다. 사냥터는 맵마다 따로(`OpenLevel`), World Partition은 넓은 맵이 필요해지는 M5 이후. 맵 이동 시 개조 상태는 `GameInstance`(M4) → `SaveGame`(M5).

## 마일스톤

각 단계는 **완료 기준을 만족해야 다음 단계로** 넘어간다.

| 단계 | 내용 | 완료 기준 |
|---|---|---|
| **M1** 총기 기본 + 캐릭터 | ① 배그식 1인칭 캐릭터(팔·하체·전신) ② 총 장착·발사 ③ 총 2종 차별화 ④ PIE 2인 점검 | 아래를 내려다보면 하체와 전신 그림자가 보이고, 걸을 때 총이 화면에서 튀지 않음. 손 소켓에 총이 붙고 발사하면 표적에 맞음. 두 총의 반동·발사 느낌이 확실히 다름. PIE 2인 실행 시 서로의 몸과 총이 보임 |
| **M2** 부착물 시스템 (핵심) | 슬롯 4종, 부착물 6개 | 에디터에서 부착물을 바꾸면 메시가 붙고 스탯이 바뀌며, 호환 안 되는 부착물은 거부됨 |
| **M3** 개조 UI·작업대 | 총기 회전 보기, 슬롯 선택, 스탯 비교 | 마우스만으로 개조를 끝낼 수 있음 |
| **M4** 사냥 루프 | 동물 1종(사슴), 단순 AI(배회 → 경계 → 도주), 부위별 데미지 | 사슴을 발견해 쏘고 잡을 수 있음 |
| **M5** 진행 루프 | 사냥 보상 → 돈/재료 → 부착물 구매·해금, 세이브/로드 | 사냥 → 개조 → 재사냥이 한 바퀴 돎 |

M5 이후에 직접 재미를 판단하고, 멀티플레이와 콘텐츠 확장 여부를 결정한다.



## 작업 방식 (Claude Code용)

- **단순하게:** 현재 마일스톤의 완료 기준에 필요한 코드만 작성한다. 다음 단계를 위한 추상화는 미리 만들지 않는다.
- **최소 변경:** 요청한 부분만 수정하고, 관련 없는 코드는 정리하지 않는다.
- **가정은 먼저 밝힌다:** 불확실한 UE 5.8 API나 에셋 구조는 추측하지 말고 확인하거나 질문한다.
- **검증 가능하게:** 각 작업은 "무엇이 되면 끝인지"를 마일스톤 완료 기준에 맞춰 정하고, 끝나면 그 기준으로 확인한다.
- 데이터(스탯, 부착물 정보)는 코드에 하드코딩하지 않고 `UPrimaryDataAsset`으로 둔다.
- C++로 작성하고, Blueprint는 UI와 수치 튜닝에만 쓴다.
- UE 네이밍 규칙을 따른다 (`A`/`U`/`F`/`E` 접두사, PascalCase).
- 만약 새로운 C++파일을 생성할경우 비주얼 스튜디오를 새로고침하도록 한다.

