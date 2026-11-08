# 몬스터 파트 정리

몬스터 파트에서 지금까지 구현한 내용과, 다른 파트(특히 아이템)에서 몬스터와 연결할 때 알아야 할 것을 정리한 문서입니다. 코드는 `Source/gogameso/Monster/`, 테스트 레벨은 `/Game/Levels/Monster_test`입니다.

## 1. 구현된 괴물

모든 괴물은 `AMonsterBase`를 상속하고, 서버에서 `PerceptionInterval`(0.15초)마다 `UpdateState()`를 돌려 상태를 정합니다. 상태는 Wander / Chase / Attack / Flee / Linger / Calm / Alert이고 클라이언트로 리플리케이트됩니다.

| 괴물 | 클래스 | 반응 | 약점·대처 |
| --- | --- | --- | --- |
| 빛을 따라오는 괴물 | `ALightSeekerMonster` | 빛 안에 있는 플레이어만 볼 수 있음. 손전등처럼 들고 있는 빛은 원점까지 달려가 공격. 발전기·맵 조명처럼 설치된 빛은 가서 그 빛 안에 있는 플레이어를 추격. 불붙은 조명탄은 미끼라 보이는 순간 플레이어든 다른 빛이든 다 버리고 꺼질 때까지 조명탄만 계속 공격하며, 조명탄 빛 속의 플레이어는 보지 못함. 빛을 직접 맞으면 더 빨라짐. 공격·처형·빛 발견 연출은 아래 "라이트 시커 연출" 참고 | 설치된 빛에 아무도 없으면 공격 없이 서성이다 떠남. 쫓던 플레이어가 어둠으로 나가면 마지막 위치를 찾아본 뒤 서성이다 배회로 복귀 |
| 빛을 피하는 괴물 | `ALightFearMonster` | 시야에 먼저 들어온 플레이어를 추격·공격 | 빛을 비추면 공격 중이어도 취소하고 도주 |
| 소리에 반응하는 괴물 | `ASoundSeekerMonster` | 들은 소리 위치로 가서 공격. 시야는 쓰지 않음 | 오르골(진정 소리) 범위 안에서는 공격성을 잃고 배회. 걸으면 들리지 않음 |
| 총을 무서워하는 괴물 | `AShotFearMonster` | 시야에 먼저 들어온 플레이어를 포효 없이 조용히 추격·공격. 이동 소리 없음. 사슴 모습이며 아래 "샷 피어 연출" 참고 | 피격되면 0.5초 움찔한 뒤 쏜 사람 반대쪽으로 멀리 도주 |

공통 규칙:

- 공격은 전부 같은 방식입니다. 목표 방향으로 돌아선 뒤 선딜(`AttackWindup`) → 전방 부채꼴 범위 피해. 방향은 공격 시작 시 고정됩니다.
  - 휘두르는 동안 멈추지 않습니다. 공격 직전의 방향으로, 최소 추격 속도 이상을 유지하며 `AttackCarryDistance` 이상 계속 전진합니다. 멈춰 있었다면 바로 추격 속도로 나갑니다.
  - 피해 판정은 공격을 시작한 위치부터 판정 순간의 위치까지 달려온 길 전체에서 부채꼴로 검사합니다. 빠르게 달려 선딜 동안 플레이어를 지나쳐도, 그 길 앞에 있던 플레이어는 맞습니다.
  - 공격 시작 후 `AttackResumeDelay`(0.75초)부터 다시 주변을 인식하고 판단합니다. 다음 공격은 `AttackCooldown`(공격 시작 기준) 뒤에야 나가고, 그 전에 공격 범위에 들어오면 멈추지 않고 대상을 지나쳐 달립니다.
- **몸에 닿으면 즉시 공격:** 상태와 상관없이(배회·추격·조명탄 공격 중 등) 플레이어 캡슐이 괴물 캡슐에 `TouchAttackMargin`(12 cm)만큼 가까워지면 그쪽으로 돌아 바로 공격합니다. 처형이 있는 괴물은 바로 처형에 들어갑니다.
- 상태가 바뀌어도 이동 속도가 끊기지 않습니다(`SetState`가 속도를 유지).
- 괴물끼리는 RVO 회피로 서로 비켜 갑니다(`bUseRVOAvoidance`, 고려 반경 300 cm).
- 괴물은 체력이 없어 죽지 않습니다. 괴물끼리는 서로 피해를 주지 않고, 서로가 낸 소리도 듣지 않습니다.
- 추격 대상은 "먼저 인식한 쪽"을 끝까지 유지합니다. 더 가까운 플레이어가 나타나도 바꾸지 않습니다.
- 밸런스 수치는 전부 디테일 패널의 `Monster|...` 카테고리에 노출되어 있습니다.

주요 수치 (기본값):

| 항목 | 값 | 위치 |
| --- | --- | --- |
| 배회 / 추격 속도 | 150 / 900 cm/s | `MonsterBase` |
| 빛 괴물이 빛을 맞았을 때 추격 속도 | 900 cm/s | `LightSeekerMonster` |
| 시야 거리 / 반각 | 2000 cm / 60° | `MonsterBase` |
| 빛 괴물이 빛의 원점을 알아보는 거리 | 4000 cm (시야 반각은 같음) | `LightSeekerMonster` |
| 빛 괴물 몸 크기 | 1.37배 | `LightSeekerMonster` |
| 공격 피해 / 범위 / 반각 | 25 / 250 cm / 60° | `MonsterBase` |
| 공격 선딜 / 쿨다운 | 0.4 s / 1.5 s | `MonsterBase` |
| 공격 중 다시 인식 / 계속 전진 거리 | 0.75 s / 200 cm | `MonsterBase` (`Monster|Attack`) |
| 닿으면 공격하는 여유 거리 | 12 cm | `MonsterBase` |
| 빛 발견 정지 / 머리 돌리는 시간 / 포효 시작 | 1.3 s / 0.12 s / 0.25 s | `MonsterBase` (`Monster|Alert`) |
| 처형 길이 | 약 2.8 s (잡기 0.9 + 고개 들기 0.9 + 덮기 0.65 + 물기 0.15 + 0.2) | `MonsterBase` (`Monster|Execution`) |
| 총 피격 시 도주 거리 | 6000 cm (테스트 레벨 개체만 2000) | `ShotFearMonster` |
| 총 피격 시 도주 속도 / 최대 시간 | 650 cm/s / 10 s | `ShotFearMonster` |
| 발소리가 나는 최소 속도 | 400 cm/s (걷기 250, 달리기 600) | `FootstepNoiseComponent` |
| 발소리 반경 / 간격 | 1500 cm / 0.4 s | `FootstepNoiseComponent` |
| 걷는 발소리 (괴물은 못 들음) | 50 cm/s 이상, 플레이어에게 800 cm까지, 0.6 s 간격 | `FootstepNoiseComponent` |

### 라이트 시커 연출

모델·모션은 `Content/Monster/LightSeeker/`에 있습니다. 믹사모 모션을 IK 리타게터(`Mixamo/RTG_Mixamo_LightSeeker`)로 옮겼습니다.

- **허공 휘두르기** (`A_LightSeeker_Attack`, 믹사모 Zombie Swipe Attack): 숨겨 둔 복제 몸(`SwingPoseMesh`)에서 재생해 `spine_01`부터 위 상체에만 입힙니다. 하체는 걷기·달리기를 그대로 해서 이동하면서 휘두릅니다. 휘두르는 순간이 피해 판정(선딜 끝)에 맞도록 재생 시작 위치를 맞춥니다.
- **처형** (`A_LightSeeker_Execute`, 믹사모 Zombie Headbutt에서 머리 젖힘을 뺌): 휘두르기에 사람이 맞거나 몸에 닿으면 가장 가까운 1명을 잡습니다. 다른 사람은 다치지 않습니다.
  1. 잡힌 플레이어를 앞으로 끌어오고(`ExecuteHoldDistance` → `ExecutePullDistance`), 양손을 IK로 어깨에 붙입니다(팔꿈치는 아래).
  2. 고개를 들며 입을 벌렸다가(`ExecuteRearTime`) 위에서 머리를 덮어(`ExecuteEngulfTime`) 한 번 콱 뭅니다.
  3. 물고 `ExecuteBiteHold`(0.2초) 뒤 놓아주면서 플레이어를 **기절**시킵니다. 게임에 완전 사망은 없고, 구급상자로 부활합니다.
  - 잡힌 플레이어: 조작이 잠기고, 시선이 괴물 입을 따라갑니다(3인칭 몸은 허리를 젖히지 않음). 손에 든 아이템은 안 보이게 하고 손전등은 끕니다. 입이 덮기 직전 화면이 까매지고(`ExecutionBlackoutDistance`), 놓여나면 0.8초에 걸쳐 돌아옵니다. 잡힌 사람 화면에만 괴물 얼굴 조명이 켜집니다.
  - 처형 중인 괴물은 다른 플레이어를 잡지 않습니다. 라운드가 끝나면 다치지 않고 놓아줍니다.
- **빛 발견** (`Alert` 상태): 배회·서성임 중 처음 빛을 감지하면 몸은 제자리에서 방향 그대로 멈추고, 머리만 빛 쪽으로 홱 돌린 뒤 입을 살짝 벌려 포효합니다(`SW_LightSeekerRoar`, 임시 합성음). 끝나면 사냥을 시작하고, 포효 중 빛이 꺼져도 빛이 있던 곳으로 갑니다.
- **눈 빛남:** 사냥 중(포효 이후·추격·공격·처형)에는 텍스처의 붉은 눈이 새빨갛게 빛나고(`M_LightSeeker`의 `EyeGlow`, 마스크 `T_LightSeeker_EyeMask`), 눈 앞의 약한 붉은 빛이 주변을 비춥니다. 사냥이 끝나면 서서히 꺼집니다. 이 빛은 괴물이 감지하지 않습니다. 수치는 `Monster|Alert`의 `EyeGlowIntensity`, `EyeGlowColor`, `EyeLightIntensity`, `EyeLightRadius`.
- 공격·처형 중에는 머리가 정면을 응시하고, 몸 전체를 앞으로 기울이며, 발은 다리 IK로 발끝을 바닥에 붙입니다(`Monster|Animation|Attack`).

### 샷 피어 연출

모델은 Meshy 사슴(`Content/Monster/ShotFear/`), 뼈대와 모션은 Animal Variety Pack(PROTOFACTOR, 무료)의 수사슴입니다.

- **뼈대:** `SK_ShotFear`는 팩의 `SK_DeerStag_Skeleton`을 같이 씁니다. 관절을 Meshy 사슴 비율(1.25배)에 맞게 옮기고 턱뼈 `STAG_-Jaw`를 머리 밑에 추가했습니다. 팩 스켈레톤에도 턱뼈가 들어가 있습니다.
- **모션:** `Anim/A_ShotFear_*`는 수사슴 모션을 복제해 뼈 길이만 이 몸에 맞게 다시 구운 것입니다(걷기·달리기·둘러보기·뿔 공격·피격·죽음 등).
- **공격:** 뿔 공격(`A_ShotFear_AntlersAttack`)을 `STAG_-Spine1`부터 앞쪽 몸에만 입혀 뒷다리는 계속 달리면서 들이받습니다. 캡슐은 길찾기 메시에 맞춰 반경 35, 반높이 100 cm이고, 몸이 긴 만큼 닿으면 공격 여유 거리를 60 cm로 늘렸습니다. 달리기(갤럽)가 공중에 뜨는 모션이라 추격 중 벽이나 다른 괴물에 막혀 멈추면 달리기를 정지하지 않고 대기 모션으로 바꿉니다(`bIdleWhenStoppedHunting`).
- **처형 (뿔로 꿰어 들어 올리기):** 휘두르기에 맞거나 몸에 닿으면 처형에 들어갑니다. 약 2.6초.
  1. 찌르기(`GoreTime` 0.33초): 플레이어는 **서 있던 자리 그대로** 있고, 사슴이 머리만 `GoreHeadTilt`(75°)만큼 코끝을 숙여(목도 `GoreDipAngle` 15° 더 숙임) 뿔을 앞으로 수평하게 박습니다. 모션은 목이 아직 앞으로 뻗어 있는 `GoreHoldTime`(0.42초)에서 멈춥니다(그 뒤로 가면 머리가 가슴 위로 올라와 몸으로 파고듭니다).
  2. 들어 올리기(`LiftTime` 0.6초): 찔린 순간부터 `CarryBlendTime`(0.25초)에 걸쳐 플레이어가 축 늘어진 자세로 바뀌며 뿔 위에 얹힙니다. 서 있던 높이보다 내려가지 않고, 뿔이 올라가야 같이 들립니다. 사슴은 몸 앞쪽을 `RearAngle`(12°) 일으키고 목뼈를 `LiftAngle`(60°)만큼 고르게 나눠 세우되(`LiftNeckBaseBias` 0), 머리는 `LiftHeadTilt`(55°)만큼 앞으로 숙여 뿔이 앞쪽 위를 향합니다. 머리가 가슴보다 `MinHeadForward`(30 cm) 이상 앞에 있도록 목을 조절해 머리와 몸 사이에 목이 항상 보입니다. 플레이어는 머리 위 뿔 뿌리 쪽(`AntlerHoldPoint`)에 배를 바짝 붙여(`VictimHangDrop` -5 cm) 뿔이 몸통을 관통한 것처럼 보이게 하고, 상체를 `VictimFoldAngle`(85°) 접은 채 다리는 뒤로 처져(`VictimLegTrail` 0.6) ∧자로 걸쳐집니다.
  3. 흔들기(`ShakeTime` 1초, `ShakeAngle` 20°, `ShakeRate` 2.5회/초): 좌우로 거칠게 흔듭니다.
  4. 내던지기(`TossTime` 0.3초, `TossAngle` 50°): 사슴의 오른쪽으로 머리를 휘둘러 `TossDistance`(260 cm) 옆 바닥으로 던집니다. 떨어지면 기절합니다.
  - 사슴은 뼈를 **회전만** 합니다(위치를 옮기지 않아 목이 늘어나지 않음). 빛 괴물의 물기 연출(`ApplyChewPose`)은 쓰지 않습니다.
  - 잡힌 플레이어는 뿔 지점(`AntlerHoldPoint`, 머리를 따라감)에 박혀 있고, 머리가 좌우로 돌면 몸도 같이 돕니다. 서버가 위치를 보내지 않고 **모든 컴퓨터가 같은 시간표로 직접 놓아서** 흔드는 동안에도 뿔에서 어긋나지 않습니다. 걸려 있는 동안은 괴물과 몸이 부딪히지 않습니다.
  - 다른 사람 화면: 배를 축으로 상체가 앞으로 접히고 팔다리·머리가 땅 쪽으로 늘어져 흔들립니다(`PlayerBodyPose::HangLimp`, 뼈 회전만 사용).
  - 잡힌 사람 화면: 사슴 얼굴 대신 뿔이 박힌 내 가슴 쪽을 내려다봅니다. 흔들릴 때 시야가 `ShakeViewRoll`(18°)만큼 옆으로 기울고, 뿔이 박히는 순간 화면이 붉게 번쩍이며(`GoreFlash`) 흔들 때마다 약하게 다시 번쩍입니다. 걸려 있는 동안 1인칭 팔은 숨깁니다. 눈(카메라)은 사슴 머리에서 `VictimEyeClearance`(30 cm), 몸 가운데에서 `VictimBodyClearance`(15 cm) 이상 떨어지게 밀어 내 몸속이 보이지 않습니다. 눈·입 초록 연기는 이 사람 화면에서만 새로 만들지 않습니다. 바닥에 떨어지는 순간 화면이 까매지고, 기절한 시점으로 돌아옵니다.
  - 처형 중 총에 맞으면 놓아주고 도주합니다(플레이어는 다치지 않고 떨어집니다).
- **피격:** 총에 맞으면 제자리에서 피격 모션(`HitReactAnimation`, `HitReactDuration` 0.5초)을 한 뒤 도주를 시작합니다. 움찔은 `HitReactCount`로 모든 컴퓨터에서 재생됩니다.
- **눈 빛남:** 사냥 중에는 양쪽 검은 눈 6개가 초록색으로 빛납니다(`M_ShotFear`, 마스크 `T_ShotFear_EyeMask`). 라이트 시커와 같은 방식이고, 눈 조명은 주둥이 앞(`EyeLightOffset`)에 둡니다. 재질은 메시가 아니라 생성자에서 지정합니다.
- **아지랑이:** 사냥 중에만 얼굴과 등에서(재질의 기본 자세 위치 마스크) 몸을 살짝 부풀린 복제 메시(`AuraMesh`, `M_ShotFearAura`)가 눈과 함께 서서히 켜지고, 사냥이 끝나면 꺼집니다. 몸 포즈를 그대로 따라가며 윤곽을 따라 초록 아지랑이가 위로 흘러 올라가고, 눈 주변은 `T_ShotFear_EyeHalo`로 더 밝습니다(`AuraHalo` 6). 평소에는 보이지 않습니다. 밝기·색은 재질의 `AuraColor`, `BodyIntensity`, `AuraThickness`.
- **눈·입 연기:** 사냥 중에는 눈 6개와 입(`WispSources`)에서 초록 연기 조각(`M_ShotFearWisp`, 카메라를 향하는 스프라이트)이 피어올라 커지면서 흩어집니다. 머리의 이동과 회전을 `WispFollow`(0.95)만큼 그대로 따라가서 눈·입 주변에 머물고, 생기자마자 보인 뒤 천천히(`WispRiseSpeed` 10 cm/s) 올라갑니다. 연기 모양은 `T_SmokePuffLight_EOO_Loop` 플립북입니다. 수치는 `Monster|Aura`의 `WispRate`(초당 30), `WispLifetime`(1.3초), `WispStartSize`/`WispEndSize`(5→18 cm), `WispRiseSpeed`, `WispDriftSpeed`, `WispMaxCount`(64). 그리는 컴퓨터에서만 만들고 서버에는 없습니다.
- **사냥 자세:** 사냥 중에는 고개를 `HuntHeadDip`(18°)만큼 숙입니다. 절반은 목뼈(`HuntNeckBones`)가, 절반은 머리가 숙입니다.
- 턱은 `JawHingeAxis`(이 몸은 뼈의 Z축)를 중심으로 열립니다.

## 2. 감지 시스템

### 빛

- `ULightSourceComponent`를 액터에 붙이면 괴물이 그 액터의 광원(포인트/스폿/렉트 라이트)을 인식합니다. 범위와 원뿔 각도는 라이트 컴포넌트에서 읽어 옵니다.
- 이 컴포넌트가 없는 빛(태양, 스카이 라이트, 장식 조명)은 괴물이 무시합니다.
- 라이트가 보이지 않거나(`SetVisibility(false)`) 밝기가 0이면 꺼진 것으로 봅니다.
- 벽에 가려지면 비춘 것으로 치지 않습니다.

### 소리

- 한 번 나는 소리: `USoundSourceSubsystem::ReportSound(위치, 반경, 낸 액터)`. 서버에서만 동작합니다.
- 계속 나는 소리: `USoundSourceComponent`를 붙이고 `SetPlaying(true/false)`. `bCalmsMonsters`를 켜면 진정 소리가 됩니다.
- 소리는 거리만 판정하고 벽을 통과합니다.
- 소리에 종류 구분은 없습니다. 소리 괴물은 들어오는 모든 소리에 반응하고, 예외는 진정 소리와 괴물이 낸 소리뿐입니다.

### 피격

- 괴물은 언리얼 표준 데미지를 받으면 `AMonsterBase::OnHit`가 호출됩니다. 지금은 `AShotFearMonster`만 반응합니다.

## 3. 아이템 파트에서 참고할 것

### 샷건

- 서버에서 `UGameplayStatics::ApplyDamage` 또는 `ApplyPointDamage`를 호출하면 됩니다. 별도 인터페이스는 없습니다.
- 데미지 값은 0보다 크기만 하면 됩니다(괴물은 체력이 없어 수치는 무시).
- **Instigator에 쏜 플레이어의 컨트롤러를 넘겨야** 괴물이 그 사람 반대쪽으로 도망갑니다.
- **괴물 캡슐은 Visibility 채널 트레이스에 맞지 않습니다.** Pawn 오브젝트 타입으로 트레이스해야 합니다. 구현은 `AShotgunItem::StartUse`에 있습니다.
- 발사음을 괴물이 듣게 하려면 발사 시 `ReportSound(총구 위치, 반경, 쏜 캐릭터)`를 호출합니다.
- 스턴 같은 다른 피격 반응이 필요하면 해당 괴물에서 `OnHit`를 오버라이드하면 됩니다.

### 손전등

- 아이템 `AFlashlightItem`으로 구현되어 있습니다. 캐릭터에는 더 이상 손전등이 없으니, 레벨에 손전등 아이템을 놓고 주워서 테스트합니다.
- 스폿 라이트와 `LightSourceComponent`가 아이템 액터에 있고, 끌 때 라이트의 `SetVisibility(false)`를 씁니다. 다른 슬롯에 넣어 두면 꺼지고, 바닥에 버리면 켜진 상태가 유지됩니다.
- 손전등은 `bIgnoreAfterAttack = false`로 둬야 합니다. 켜져 있는 동안 빛 괴물이 계속 쫓아오게 하는 설정입니다.
- 서버가 다른 플레이어의 조준 방향을 알아야 빛 판정이 맞습니다. 들고 있는 아이템은 소유자의 카메라에 붙고, `AgogamesoCharacter::Tick`이 다른 컴퓨터에서도 카메라 회전을 맞춰 줍니다.

### 조명탄

- 아이템 `AFlareItem`으로 구현되어 있습니다. 좌클릭 한 번에 불을 붙여 조준 방향으로 던지고, 슬롯에서 빠집니다. 1개가 1슬롯을 차지합니다.
- 포인트 라이트 + `LightSourceComponent`가 있어 빛 괴물은 끌려오고, 빛을 피하는 괴물은 빛을 맞으면 도망갑니다.
- `LightSourceComponent`의 `bDecoy`가 켜져 있어 미끼 빛입니다. 빛 괴물은 조명탄을 감지하면 쫓던 플레이어나 다른 빛을 버리고 조명탄으로 가서, 꺼질 때까지 계속 공격합니다. 조명탄 빛 안에 서 있는 플레이어는 보이지 않습니다. 단, 공격 범위 안에 있으면 맞습니다.
- 걸어서 닿을 수 없는 곳의 조명탄은 `LightIgnoreAfterAttack` 동안 무시합니다.
- 던진 조명탄은 물리로 날아가고 `BurnDuration`(기본 30초) 뒤 사라집니다. 다시 주울 수 없습니다. 불을 붙이지 않은 조명탄은 G로 버리고 다시 주울 수 있습니다.
- 수치는 `Item|Flare` 카테고리(`BurnDuration`, `ThrowSpeed`, `ThrowUpAngle`, `ThrowStartDistance`), 빛 범위는 `PointLight`의 감쇠 반경입니다.
- **블루프린트에서 단순 충돌이 있는 메시를 지정해야** 날아갑니다. 메시가 없으면 손에서 놓은 자리에 떠 있습니다.

### 오르골

- 아이템 액터에 `USoundSourceComponent`를 붙이고 `bCalmsMonsters = true`, `Sound`에 `/Game/Audio/Monster/SW_MusicBox`를 지정합니다.
- 켜고 끌 때 서버에서 `SetPlaying()`을 호출합니다. 재생 상태는 리플리케이트되고 오디오도 컴포넌트가 직접 켜고 끕니다. 추가 연출이 필요하면 `OnPlayingChanged` 델리게이트를 쓰면 됩니다.
- **아이템 액터가 리플리케이트되어야** 클라이언트에서도 소리가 켜지고 꺼집니다.
- 진정 판정 기준은 **괴물이 오르골 반경 안에 있는지**입니다. 플레이어 위치는 보지 않습니다.
- 꺼진 상태로 시작해서 플레이어가 켜는 것을 전제로 합니다. 켜진 상태로 레벨에 배치하면 시작 시 소리 범위 밖에 있던 플레이어에게 음악이 들리지 않을 수 있습니다.

### 무전기·음성 채팅

- 말하는 동안 일정 간격으로 서버에서 `ReportSound(말하는 캐릭터 위치, 반경, 캐릭터)`를 호출하면 소리 괴물이 인식합니다. 블루프린트에서도 호출할 수 있습니다.
- 근접 음성채팅은 `AHorrorCharacter`의 `UVoiceChatComponent`(`Source/gogameso/Voice/`)가 처리합니다. 엔진 VoIP(Steam OSS)를 쓰며, 기본은 상시 마이크입니다(`DefaultGame.ini`의 `bRequiresPushToTalk=false`).
  - 다른 플레이어의 목소리는 그 캐릭터 위치에서 3D로 재생되고 `VoiceRadius`(기본 15m)에서 들리지 않게 됩니다. `VoiceAttenuation` 에셋을 지정하면 반경 대신 그 감쇠를 씁니다.
  - 말하는 동안 서버가 `NoiseInterval`(기본 0.5초)마다 `NoiseRadius`(기본 15m)로 `ReportSound`를 호출합니다. 죽은 캐릭터는 보고하지 않습니다.
  - `IsTalking()`과 `OnTalkingChanged`는 모든 머신에서 쓸 수 있습니다(말하는 중 아이콘 등).
  - 무전기(`ARadioItem`, `/Game/Items/BP_Item_Radio`): 손에 들고 좌클릭을 누르는 동안 송신합니다. 인벤토리에 무전기를 가진 플레이어가 근접 음성 범위(`VoiceRadius`) 밖에 있으면, 그 목소리를 위치와 상관없이 같은 크기로, 기계음(대역 통과 필터 + 비트크러셔)을 입혀 듣습니다. 범위 안에 있으면 원래 목소리로 듣습니다.
  - 기계음 수치는 `UVoiceChatComponent`의 `Voice Chat|Radio` 카테고리에 있습니다(`RadioFilterFrequency`, `RadioFilterQ`, `RadioSampleRate`, `RadioBitDepth`, `RadioVolume`). `RadioEffectChain`에 이펙트 체인 에셋을 지정하면 이 수치 대신 그 에셋을 씁니다.
  - 엔진은 음성 설정을 **말이 끊겼다가 다시 시작될 때** 적용합니다. 말하는 도중에 송신을 시작하거나 끝내면, 다음에 말이 끊길 때까지 그 목소리가 음소거됩니다. 무전이 끝난 뒤에도 목소리가 맵 전체에 들리는 것을 막기 위해서입니다.
  - 받는 쪽 무전기에서 나는 목소리도 괴물이 듣게 하려면 `ReceiverNoiseRadius`를 0보다 크게 설정합니다. 기본값은 0이라 꺼져 있습니다. 송신 시작·끝 효과음(`TransmitStartSound`/`TransmitEndSound`)도 비어 있습니다.
  - 테스트 레벨 `/Game/Levels/Item_test`에 무전기 2개가 있습니다(x 450, y 300 / 450).
  - 음성은 한 프로세스 PIE에서는 확인하기 어렵습니다. 서로 다른 PC·Steam 계정으로 테스트합니다.

### 그 밖의 기믹 (발전기, 문, 함정 등)

- 한 번 나는 소리는 `ReportSound`, 작동 중 계속 나는 소리는 `USoundSourceComponent`(진정 꺼짐)를 쓰면 괴물 코드 수정 없이 인식됩니다.

### 괴물이 내는 소리

- 라이트 시커의 빛 발견 포효(`AlertSound`)는 모든 컴퓨터에서 괴물 머리에 붙여 재생하며, 괴물 감지에는 보고하지 않습니다.
- 앞으로 공격음·울음소리를 괴물이 듣게 할 때는 낸 주체로 그 괴물 자신을 넘깁니다. 플레이어에게는 들리고 다른 괴물은 무시합니다.

## 4. 테스트 방법

레벨: `/Game/Levels/Monster_test` (괴물 4종, 오르골 대용 큐브 `MusicBox_Test`, 괴물이 인식하는 스폿/포인트 라이트 배치)

손전등·샷건·오르골은 아이템을 주워서 사용합니다 (E 줍기, 1·2 슬롯 전환, 좌클릭 사용, R 샷건 재장전, G 버리기). 오르골은 좌클릭을 누르고 있는 동안 재생됩니다.

| 키 | 동작 |
| --- | --- |
| Shift | 달리기 — 발소리 발생 |

콘솔 명령:

| 명령 | 동작 |
| --- | --- |
| `Monster.ShowSoundSources 1` | 발소리·소리 발생원 범위 표시 |
| `Monster.ShowLightSources 1` | 괴물이 인식하는 빛 범위 표시 |
| `Monster.ToggleCalmingSounds` | 오르골 켜기/끄기 (호스트에서 실행) |

괴물 머리 위에는 `종류: 상태`가 표시되고, 몸통 색·시야 원뿔·목표 지점 선이 상태에 맞춰 그려집니다. 괴물 개체의 `bShowDebug`로 끌 수 있습니다.

## 5. 기획과 다른 점·정해야 할 것

- **오르골 효과:** README에는 "괴물 반응을 유발"로만 되어 있습니다. 현재 구현은 소리 괴물을 진정시키는 효과입니다.
- **미구현:** 괴물 스폰·디스폰(플레이어 근처 생성, 멀어지면 제거), 스턴, 라이트 시커 외 3종의 실제 메시·애니메이션(지금은 임시 실린더), 숨소리·발소리·공격음 같은 괴물 소리.

## 6. 확인하지 못한 것

- 멀티플레이: 라이트 시커의 처형(잡힌 사람 시점·암전·옆에서 보는 화면)은 에디터 2인 PIE로 확인했습니다. 실제 두 PC(Steam) 환경과 소리 괴물·총 피격 괴물은 2인 이상으로 돌려 보지 않았습니다.
- `MusicBox_Test`는 리플리케이트되지 않는 일반 큐브라, 클라이언트 화면에서는 `Monster.ToggleCalmingSounds`로 켜도 음악이 들리지 않습니다. 괴물 반응은 서버 기준으로 정상입니다.
- 발소리(달리기 `SW_Footstep`, 걷기 `SW_FootstepWalk`)와 오르골은 직접 합성한 임시 사운드입니다. 발소리는 숲 바닥을 조용히 밟는 느낌으로 맞췄고 에셋 `Volume`은 0.25입니다. 라이트 시커 포효(`SW_LightSeekerRoar`)도 임시 합성음입니다. 원본 wav는 `SourceAssets/Audio/Monster/`에 있습니다.
