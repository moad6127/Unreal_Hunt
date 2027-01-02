# Hunt

theHunter: Call of the Wild 스타일 사냥 게임에 **총기 부착물(스코프, 손잡이, 총구, 개머리판) 개조** 기능을 넣는 프로젝트입니다.
기존 서바이벌 게임과는 **별개의 새 프로젝트**입니다.

## Rules
- 코드를 작성하거나 수정할 때는 karpathy-guidelines 스킬을 먼저 불러와서 따른다.

## Project

`Hunt` is an Unreal Engine **5.8** C++ project (created from the Blank template with no Starter Content, hence the `TP_Blank` → `Hunt` game-name redirects in `Config/DefaultEngine.ini`). It has a single runtime module (`Source/Hunt`, `HUNT_API`). Engine is installed at `C:\Program Files\Epic Games\UE_5.8` (a 5.7 install also exists. Don't use it). The game title will be decided later.

## Build commands (PowerShell)

```powershell
$UE = "C:\Program Files\Epic Games\UE_5.8\Engine"

# Build the editor target (what you need after changing C++)
& "$UE\Build\BatchFiles\Build.bat" HuntEditor Win64 Development -Project="$PWD\Hunt.uproject" -WaitMutex

# Build the standalone game target
& "$UE\Build\BatchFiles\Build.bat" Hunt Win64 Development -Project="$PWD\Hunt.uproject" -WaitMutex

# Regenerate Visual Studio project files (run after adding/removing C++ files or modules)
& "$UE\Build\BatchFiles\Build.bat" -projectfiles -project="$PWD\Hunt.uproject" -game -engine
```

- Building `HuntEditor` fails while the editor has the project open with Live Coding enabled. Either close the editor or compile via Live Coding (Ctrl+Alt+F11 in the editor). Header changes (new `UPROPERTY`/`UFUNCTION`, new classes) generally need a full editor restart and rebuild.
- Visual Studio는 `Hunt.sln`으로 연다. 5.8에는 `.slnx`로 열면 C++ 클래스 이동이 새 VS 창을 띄우는 버그가 있다.
- There are no automated tests or lint configuration in the project yet.

## Code layout & conventions

- Module: `Source/Hunt` (`Hunt.Build.cs`, deps: Core, CoreUObject, Engine, InputCore, EnhancedInput, GameplayTags, PhysicsCore, Niagara / private: UMG, Slate, SlateCore). Targets are `Source/Hunt.Target.cs` (Game) and `Source/HuntEditor.Target.cs` (Editor), both `BuildSettingsVersion.V7` / `EngineIncludeOrderVersion.Unreal5_8`.
- Classes are grouped by feature subfolder, mirrored between `Public/` and `Private/` (e.g. `Public/Character/HuntCharacter.h` ↔ `Private/Character/HuntCharacter.cpp`). Includes use the subfolder path: `#include "Character/HuntCharacter.h"`. Exported classes use `HUNT_API`.
- One class per header. 두 클래스 이상이 쓰는 enum·구조체는 부착물만 쓰면 `Weapon/Attachment/AttachmentTypes.h`, 총 전체가 쓰면 `Weapon/Data/WeaponTypes.h`에 둔다. 한 클래스만 쓰는 타입은 그 클래스 헤더에 둔다.
- **폴더 (1-1 결정):** DataAsset은 `Data`에(`Weapon/Data`, `Weapon/Attachment/Data`), 캐릭터 컴포넌트는 `Character/Component`, 총 계열 애님 레이어는 `Animation/WeaponLayer`, 작업대 위젯은 `UI/Workbench`에 둔다. 새 기능은 최상위에 폴더를 만든다(예: M4 `Animal`). 빈 폴더를 미리 만들지 않는다.
- **함수·상수 위치 (12-26 결정):** 클래스에는 그 클래스가 쓰는 것만 둔다.
  - 함수는 읽는 데이터를 가진 클래스의 멤버로 둔다. cpp에 이름 없는 `namespace`를 만들지 않는다. 한 번만 쓰는 한 줄짜리는 그 자리에 쓴다.
  - 상수(조정할 수치는 아래 "코드와 에디터 구분" 1번)는 한 함수만 쓰면 그 함수 안에, 여러 함수가 쓰면 클래스 헤더에 둔다. 함수 안의 `static`은 `FName`과 참조로 돌려주는 값에만 쓴다.
  - cpp 맨 위에는 콘솔 변수만 둔다. 로그는 `LogTemp` 대신 `LogHunt`(`#include "Hunt/Hunt.h"`)를 쓴다.
  - 새 함수의 `bool` 인자는 설정 함수(`SetWeaponHolstered(bool)`)에만 쓴다.
  - 함수 라이브러리는 주인 클래스가 없고 여러 곳에서 쓰는 함수가 3개쯤 모이면 주제별로 만든다(예: `HuntWeaponStatics`).
- Input uses **Enhanced Input** (`DefaultInput.ini` sets `EnhancedPlayerInput` / `EnhancedInputComponent`). Bind actions through `UEnhancedInputComponent` and Input Mapping Contexts rather than legacy axis/action mappings.
- Content: `Content/Asset/Characters/Mannequins` holds the Manny/Quinn meshes (`UE5_Mannequin_Skeleton`, migrated from a Third Person template without its code) and pistol/rifle/unarmed animation sets. `Content/Map/Hub.umap` is the `GameDefaultMap` and `EditorStartupMap` (hub + shooting range blockout, targets at 25/50/100/200/300m); `Content/Map/DefaultMap.umap` is the old test map.

## 코드와 에디터 구분 (12-26 결정)

**뼈대는 C++, 내용물은 에디터, 실험은 블루프린트.** 새 기능은 엔진 기본 기능이나 설정으로 되는지부터 보고, 에디터에서 할 수 있으면 에디터에서 한다.

1. **수치와 에셋 연결은 에디터:** 플레이해 보며 조정할 값과 에셋 참조는 DataAsset이나 `EditDefaultsOnly` 속성에 둔다. 총·부착물마다 다른 값은 `UPrimaryDataAsset`. 계산식의 일부, 단위 변환, 애님 원본에서 잰 값처럼 조정할 일이 없는 값은 코드 상수로 둔다. C++에 에셋 경로를 적지 않는다.
2. **내용물은 에디터:** 연출, UI 배치, 애니메이션 전환, 총·부착물·동물 하나하나의 동작.
3. **실험은 블루프린트:** 동작이 확정되고 여러 곳에서 쓰거나 그래프가 한 화면을 넘으면 C++로 옮긴다.
4. **처음부터 C++:** 공통 시스템(발사, 장착, 스탯 계산), 네트워크 동기화, 무거운 반복 계산, 여러 곳에서 쓰는 구조체와 enum.
5. **매 프레임 실행만으로 C++로 정하지 않는다:** 여러 개가 동시에 돌거나 계산이 무거울 때만 C++. 성능이 이유면 먼저 측정한다.
6. **잘 돌아가는 C++ 로직은 블루프린트로 옮기지 않는다.** 기존 코드 정리는 사용자가 고른 항목만 한다. 이미 정한 것은 `Docs/CodeEditorDecisions.md`.

## Editor MCP integration

The project enables the `ModelContextProtocol`, `AllToolsets` and `Terminal` plugins. When the editor is running they expose an MCP server at `http://127.0.0.1:8000/mcp`, registered in `.mcp.json` as `unreal-mcp`. Use those tools to inspect or edit assets, levels and Blueprints. If the server is unreachable (ECONNREFUSED), the editor is not running. `.uasset`/`.umap` files are binary and cannot be edited as text. MCP는 5.8에서 실험(Experimental) 기능이므로 핵심 구조가 MCP에 의존하면 안 된다.

**애니메이션 블루프린트(ABP) 작업에는 프로젝트 플러그인 `Plugins/HuntAnimTools`를 쓴다** (MCP 툴셋 `HuntAnimTools.HuntAnimGraphToolset`, 도구 목록은 `describe_toolset`으로 확인).

- 스테이트·전환 추가, 애님 노드 삭제, 그래프 간 복사·이동, 레이어 함수·노드는 이 도구로 직접 한다. T3D 붙여넣기나 사용자 손작업을 요청하지 않는다. 다른 프로젝트에서 잘라 온 T3D는 붙여넣지 않는다(에디터 충돌).
- 일반 노드 생성·핀 연결·전환 규칙 그래프는 `BlueprintTools`, 노드·전환 속성은 `ObjectTools`로 한다.
- 도구가 부족해도 바로 추가하지 않는다. 어떤 작업을 할 수 있게 되는 도구인지 사용자에게 먼저 설명하고, 허락을 받은 뒤에 추가한다.

## 목표와 범위

- **1차 목표:** 싱글플레이 수직 슬라이스로 "총기 개조가 재밌다"를 증명한다. 멀티플레이는 M5 이후에 결정한다.
- **핵심 재미 3가지**
  1. 부착물을 바꾸면 총의 느낌(반동, 조준 속도, 배율, 소음)이 눈에 띄게 달라진다.
  2. 개조 화면(작업대)을 보는 맛이 있다.
  3. 개조한 총으로 사냥하는 게 만족스럽다.
- **M5 전에는 만들지 않는다:** 멀티플레이 본격 구현, 넓은 오픈월드, 날씨·바람 시뮬레이션, 여러 동물 종, 복잡한 인벤토리, 캐릭터 커스터마이징

## 핵심 시스템 설계: 본체 + 슬롯 + 부착물

상세 구조(DA 필드, 장착 판단 규칙, 영점)는 `Docs/AttachmentPlan.md`의 "현재 구조 요약". 캐릭터의 장착 원본은 `FHuntWeaponLoadout`(바꿀 때마다 `UHuntWeaponEquipComponent::ApplyLoadout`으로 처음부터 다시 닮), 상세는 `Docs/LoadoutPlan.md`.

| 요소 | 역할 | 구현 방식 |
|---|---|---|
| `WeaponDefinition` | 총 본체의 기본 스탯·태그, 필수 부품, 출고 부착물 | `UPrimaryDataAsset` |
| `AmmoDefinition` | 총알의 발사체·탄속·반동 배율. 총 DA의 `AmmoTypes`(첫 항목이 기본)에 연결하고, 고른 총알은 로드아웃에 있다. 낙차와 영점은 모든 총알이 같다(`Docs/AmmoPlan.md`) | `UPrimaryDataAsset` |
| `AttachmentDefinition` | 슬롯 종류, 메시, 숨길 바디 뼈, 스탯 배율, 태그 | `UPrimaryDataAsset` |
| 장착 가능 판단 | 총의 태그에 `RequiredTags`가 모두 있고 `BlockedTags`가 없으면 장착. 태그 정의는 `Config/DefaultGameplayTags.ini` | `GameplayTags` |
| `WeaponAttachmentComponent` | 장착 상태 관리, 소켓에 메시 부착, 최종 스탯 계산 | C++ `UActorComponent` |
| 최종 스탯 | 기본값 + 부착물 보정치 합산 | 한 함수로 계산 (`ComputeFinalStats`) |

### 설계 원칙

- **스탯:** 반동, 탄퍼짐, 조준 속도(ADS), 스코프 배율, 소음. 필요한 게 있다면 사용자에게 필요를 설명한 뒤 허락을 받으면 추가한다.
- **소켓 이름 규칙:** 부착 슬롯은 `Socket_<EHuntAttachmentSlot 이름>`(예: `Socket_Optic`, `Socket_Handguard`), ADS 정렬용 `Socket_Sight`, 왼손 IK 목표 `Socket_LeftHand`·`Socket_LeftHand_ADS`·`Socket_LeftHand_Relaxed`(3인칭)·`Socket_LeftHand_FP`(1인칭). 예외와 왼손 소켓 상세는 `Docs/AttachmentPlan.md`·`Docs/CharacterDesign.md`.
- **동작 애님(발사·재장전):** 총 구성 태그로 총몸 DA → 총 DA의 `ActionAnimSets`에서 고른다(`AHuntWeapon::GetActionAnims`). 손잡이 DA는 애님 대신 모양 태그(`Grip.Shape.*`)만 준다.
- **1인칭 캐릭터 (배그식, 메시 3개, 멀티 대비):** 전신(남에게만 보임, 내 화면엔 그림자), 카메라에 붙은 1인칭 팔(`SKM_Manny_Arms`), 전신을 Leader Pose로 따르는 하체(`SKM_Manny_Legs`). 내 총은 1인칭 팔에, 남의 총은 전신 손에 붙는다. 애님 인스턴스는 전신 `UHuntAnimInstance`, 1인칭 팔 `UHuntFirstPersonAnimInstance`. 상세는 `Docs/CharacterDesign.md`.
- **총 계열 애님 레이어 (Lyra 방식):** 메인 ABP는 총과 무관한 것만, 총마다 다른 포즈는 레이어(`ALI_HuntWeapon3P`·`ALI_HuntWeaponFP`). 총 DA의 레이어 클래스를 장착 때 연결한다(`UHuntWeaponEquipComponent::LinkWeaponAnimLayers`). 상세는 `Docs/AnimationOverview.md`.
- **스코프 배율:** FOV 축소 + 렌즈 머티리얼 마스킹, SceneCapture(PIP)는 쓰지 않는다. 실제 시야 기준(`UHuntScopeViewComponent::GetAimFOV`, 레티클 mil = 실제 mil). 상세는 `Docs/ScopeDesign.md`.
- **영점 (배그식 각도 고정):** 탄은 총구에서 영점 지점(`AHuntWeapon::GetZeroPoint`)을 향한다. 상세와 남은 일은 `Docs/AttachmentPlan.md`.
- **총 넣기(맨손):** 구현됨(H, `UHuntWeaponActionComponent::ToggleHolster`). 총 액터는 유지하고 넣은 상태만 추가(총은 등 소켓, 맨손 애님 레이어). 넣기·꺼내기 동작은 총몸 DA의 `HolsterAnims`·`DrawAnims`, 멜빵끈은 총 DA의 `SlingMesh`라 새 총은 이 칸을 채운다. 총 변경은 허브에서만, 사냥맵에서는 총 한 자루. 상세는 `Docs/HolsterPlan.md`.
- **사격 연출·완성도 (12-21 계획):** 카메라 펀치는 구현됨(위로만 튐, 기울기·좌우·시야각은 멀미로 금지, `Docs/CameraPunch.md`). 총소리도 구현됨(발사음은 총 DA의 태그, 조작음은 1인칭 애님 노티파이, 확정된 소리는 요청 없이 변경 금지, `Docs/FireSound.md`). 총구 화염도 구현됨(총구 부착물 DA의 `MuzzleFlash`, 비면 총 DA 기본). 탄피 배출·소리도 적용됨(탄피 메시는 총알 DA, 이펙트·배출음은 총 DA). 탄착 이펙트·탄흔·소리와 바닥별 탄피 낙하음도 구현됨(재질마다 `BP_HuntProjectile`의 `Impacts`·`CaseLandSounds` 표, 새 총·총알은 할 일 없음). 나머지는 구현 전: 작업대 피드백은 M3, 숨 흔들림·탄 카메라·혈흔은 M4. 상세는 `Docs/PolishPlan.md`.
- **벽 앞 총 내리기:** 구현됨(`AHuntCharacter::UpdateWallBlock` → `WallBlockAlpha`). 보강 계획은 `Docs/CharacterDesign.md`.
- **성능·그래픽 옵션:** 병목은 그래픽 메모리(4GB), 게임 코드는 가볍다. 설정 메뉴에 둘 항목과 측정 방법은 `Docs/GraphicsOptions.md`. 옵션으로 바꿀 값은 `DefaultEngine.ini`가 아니라 `DefaultScalability.ini`에 둔다.
- **작업대 (M3):** 2단계까지 구현됨(허브 차고에서 E, `AHuntWorkbench` + `UI/Workbench`). 못 다는 이유·막대 기준은 `WBP_Workbench`에서 채운다. 단계와 남은 일은 `Docs/WorkbenchPlan.md`.
- **레벨 구조 (11-29 결정):** 허브(사냥 기지) 안에 사격장·작업대(M3)·상점(M5)·사냥터 출발 지점(M4)을 모아 개조 → 시험 사격을 맵 이동 없이 한다. 사냥터는 맵마다 따로(`OpenLevel`), World Partition은 M5 이후. 맵 이동 시 개조 상태는 `GameInstance`(M4) → `SaveGame`(M5).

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

- **검증 가능하게:** 각 작업은 "무엇이 되면 끝인지"를 마일스톤 완료 기준에 맞춰 정하고, 끝나면 그 기준으로 확인한다.
- **두 번 거부되면 방식 바꾸기:** 같은 문제로 두 번 거부되면 값 조정을 멈춘다. 원인을 다시 찾고, 방식이 다른 안 2~3개를 거친 결과물로 비교한 뒤 진행한다.
- **문제점 먼저 말하기:** 코드가 아닌 작업도 요청에 문제가 보이면 시작 전에 문제점과 대안을 한 번 말한다. 사소한 일은 묻지 않고 진행한다.
- 코드로 만들지 에디터에서 만들지는 위의 "코드와 에디터 구분"을 따른다.
- UE 네이밍 규칙을 따른다 (`A`/`U`/`F`/`E` 접두사, PascalCase).
- 새 C++ 파일을 만들면 위의 projectfiles 명령으로 Visual Studio 프로젝트를 새로고침한다.
- 상세 설계와 진행 상황은 `Docs/`에 둔다. CLAUDE.md에는 요약과 문서 위치만 적는다.

### 토큰 절약

- `HuntCharacter.cpp`처럼 긴 소스 파일은 통째로 읽지 않는다. 검색으로 위치를 찾아 필요한 구간만 읽고, 하위 에이전트에도 읽을 함수나 구간을 지정한다.
- 긴 명령 출력(빌드 로그 등)은 파일로 저장하고 오류와 요약만 본다. 원인을 못 찾으면 범위를 넓힌다.
- 비교용 이미지는 한 장으로 합치고, 눈으로 확인해야 할 때만 찍는다.
- 자료 조사와 문서 요약은 Sonnet 하위 에이전트에 맡기고 결론과 근거만 받는다. 설계 판단은 맡기지 않는다.
- 작업 하나가 끝나면 `Docs/`의 관련 문서에 상태를 갱신하고, 다음 작업은 새 세션에서 시작하도록 권한다.
