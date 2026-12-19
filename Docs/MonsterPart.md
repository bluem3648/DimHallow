# 몬스터 파트 정리

몬스터 파트에서 지금까지 구현한 내용과, 다른 파트(특히 아이템)에서 몬스터와 연결할 때 알아야 할 것을 정리한 문서입니다. 코드는 `Source/Dimhallow/Monster/`, 테스트 레벨은 `/Game/Levels/Monster_test`입니다.

## 1. 구현된 괴물

모든 괴물은 `AMonsterBase`를 상속하고, 서버에서 `PerceptionInterval`(0.15초)마다 `UpdateState()`를 돌려 상태를 정합니다. 상태는 Wander / Chase / Attack / Flee / Linger / Calm / Alert이고 클라이언트로 리플리케이트됩니다.

| 괴물 | 클래스 | 반응 | 약점·대처 |
| --- | --- | --- | --- |
| 빛을 따라오는 괴물 | `ALightSeekerMonster` | 빛 안에 있는 플레이어만 볼 수 있음. 손전등처럼 들고 있는 빛은 원점까지 달려가 공격. 발전기·맵 조명처럼 설치된 빛은 가서 그 빛 안에 있는 플레이어를 추격. 불붙은 조명탄은 미끼라 보이는 순간 플레이어든 다른 빛이든 다 버리고 꺼질 때까지 조명탄만 계속 공격하며, 조명탄 빛 속의 플레이어는 보지 못함. 빛을 직접 맞으면 더 빨라짐. 공격·처형·빛 발견 연출은 아래 "라이트 시커 연출" 참고 | 설치된 빛에 아무도 없으면 공격 없이 서성이다 떠나고, 그 빛과 1500 cm 안의 다른 설치된 빛을 5분(`EmptyLightIgnoreDuration`·`EmptyLightIgnoreRadius`) 동안 무시하고 배회함. 그동안에도 그 빛 안에 선 플레이어가 보이면 추격(조명탄은 제외). 쫓던 플레이어가 어둠으로 나가면 마지막 위치를 찾아본 뒤 서성이다 배회로 복귀 |
| 빛을 피하는 괴물 | `ALightFearMonster` | 시야에 먼저 들어온 플레이어를 추격·공격 | 빛을 비추면 공격 중이어도 취소하고 도주 |
| 소리에 반응하는 괴물 | `ASoundSeekerMonster` | 들은 소리 위치로 가서 공격. 시야는 쓰지 않음. 거미 모습이고 가끔 나무 줄기나 벽에 매달려 있다가 소리를 들으면 떨어져 덮침. 아래 "사운드 시커 연출" 참고 | 오르골(진정 소리) 범위 안에서는 공격성을 잃고 배회. 오르골 범위 안에서 난 소리는 밖으로 들리지 않음. 걸으면 들리지 않음 |
| 총을 무서워하는 괴물 | `AShotFearMonster` | 시야에 먼저 들어온 플레이어를 발견하면 울음(`ChaseSound`)과 함께 추격·공격. 발굽 소리가 남. 사슴 모습이며 아래 "샷 피어 연출" 참고 | 총·근접 등 데미지를 받으면 다른 괴물처럼 HP가 깎이고 잠깐 멈칫만 함(도망 안 감). 플레이어가 마이크로 소리를 지르면(`ShoutDecibels` 이상, `ShoutHearRadius` 3000 cm 안) 소리 낸 사람 쪽으로 돌아 앞다리를 들고 일어섰다가 반대쪽으로 멀리 도주 |
| 얼굴에 붙는 가면 괴물 | `AFaceClingerMonster` | 평소 완전 투명, 땅을 기어 다님. 플레이어를 보면 근처를 맴돌며 키득거리다 3~5초마다 50% 확률로 얼굴에 달려들어 붙음. 붙으면 그 사람 화면은 가면 안쪽 얼굴로 가려지고 천천히 걷기만 가능(달리기·아이템 불가), 화면 가장자리 피 효과. 아래 "가면 괴물" 참고 | 동료가 다가가 E를 5초 누르면 떨어져 떼어 준 동료 손에서 잠깐 발버둥친 뒤, 옆으로 폴짝 뛰어내려 투명해져 도망가거나(120초 동안 안 붙음) 30% 확률로 떼어 준 동료 얼굴에 옮겨 붙음(이때는 30초 만에 기절). 가면이 떨어진 사람은 반동으로 떼어 준 사람 반대쪽으로 살짝 뛰듯 물러남. 샷건은 효과 없음. 붙어 있는 동안 체력을 같은 빠르기로 빨아먹어(체력 100이면 45초, 옮겨 붙으면 30초 만에 다 닮) 남은 체력이 적을수록 빨리 쓰러짐(최소 `MinClingDownTime` 3초). 다 닳으면 처형(3초) 후 기절, 그 전에 떼면 깎인 체력은 남아 붕대로 회복해야 함. 가면은 죽일 수 없음 |
| 납치범(산타) | `AKidnapperMonster` | 시야만 씀(소리 무시, 경계 단계 없음). 처음 본 플레이어를 놓칠 때까지 추격(2500 cm/s, 시야 75 m. 메고 도망칠 때는 1200 cm/s)하고, 덮쳐 잡으면 다치게 하지 않고 어깨에 메고 20초 동안 도망쳐 아무 데나 내려놓음. 메인 사람은 관전 시점으로 보고 남은 시간 바가 뜸. 아래 "납치범" 참고 | 샷건에 맞으면 메고 있던 사람을 내려놓고 도망. 손전등·오르골·쳐다보기에 겁먹는 기능도 있지만 기본은 꺼짐. 내려놓은 뒤 15초 동안 메고 달리던 방식 그대로 멀리 달아나고, 90초 동안은 아무도 안 건드림. 총 맞으면 15초 도망 + 30초 더 안 건드림 |

공통 규칙:

- 공격은 전부 같은 방식입니다. 목표 방향으로 돌아선 뒤 선딜(`AttackWindup`) → 전방 부채꼴 범위 피해. 방향은 공격 시작 시 고정됩니다.
  - 휘두르는 동안 멈추지 않습니다. 공격 직전의 방향으로, 최소 추격 속도 이상을 유지하며 `AttackCarryDistance` 이상 계속 전진합니다. 멈춰 있었다면 바로 추격 속도로 나갑니다.
  - 피해 판정은 공격을 시작한 위치부터 판정 순간의 위치까지 달려온 길 전체에서 부채꼴로 검사합니다. 빠르게 달려 선딜 동안 플레이어를 지나쳐도, 그 길 앞에 있던 플레이어는 맞습니다.
  - 공격 시작 후 `AttackResumeDelay`(0.75초)부터 다시 주변을 인식하고 판단합니다. 다음 공격은 `AttackCooldown`(공격 시작 기준) 뒤에야 나가고, 그 전에 공격 범위에 들어오면 멈추지 않고 대상을 지나쳐 달립니다.
- **몸에 닿으면 즉시 공격:** 상태와 상관없이(배회·추격·조명탄 공격 중 등) 플레이어 캡슐이 괴물 캡슐에 `TouchAttackMargin`(12 cm)만큼 가까워지면 그쪽으로 돌아 바로 공격합니다. 처형이 있는 괴물은 바로 처형에 들어갑니다. 지난 확인 때 자리부터 지금까지 지나온 길 전체로 판정해서, 프레임이 낮아 한 번에 많이 움직여도 스친 사람을 놓치지 않습니다. 한 번에 `TouchSweepMaxDistance`(10m)보다 크게 옮겨졌으면(매달린 데서 떨어지기 등 순간 이동) 지금 자리만 봅니다.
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
| 시야 거리 / 반각 | 2000 cm / 90° (전방 180°, 소리 괴물은 시야를 쓰지 않음) | `MonsterBase` |
| 빛 괴물이 빛의 원점을 알아보는 거리 | 4000 cm (시야 반각은 같음) | `LightSeekerMonster` |
| 빛 괴물 몸 크기 | 1.37배 | `LightSeekerMonster` |
| 공격 피해 / 범위 / 반각 | 25 / 250 cm / 60° | `MonsterBase` |
| 공격 선딜 / 쿨다운 | 0.4 s / 1.5 s | `MonsterBase` |
| 공격 중 다시 인식 / 계속 전진 거리 | 0.75 s / 200 cm | `MonsterBase` (`Monster|Attack`) |
| 닿으면 공격하는 여유 거리 | 12 cm | `MonsterBase` |
| 빛 발견 정지 / 머리 돌리는 시간 / 포효 시작 | 1.3 s / 0.12 s / 0.25 s | `MonsterBase` (`Monster|Alert`) |
| 처형 길이 | 약 2.8 s (잡기 0.9 + 고개 들기 0.9 + 덮기 0.65 + 물기 0.15 + 0.2) | `MonsterBase` (`Monster|Execution`) |
| 총 피격 시 도주 거리 | 12000 cm (테스트 레벨 개체만 2000) | `ShotFearMonster` |
| 총 피격 시 도주 속도 / 최대 시간 | 650 cm/s / 20 s | `ShotFearMonster` |
| 사슴 도망 구간 이어 주기 | 구간 끝에 닿기 0.4 s(+판단 간격) 전 (`FleeChainLeadTime`) | `ShotFearMonster` |
| 빛을 맞았을 때 도주 거리 / 최대 시간 | 7000 cm / 30 s | `LightFearMonster` |
| 납치범 추격 / 메고 도망 / 총 맞고 도망 속도 | 추격 2500 cm/s, 메고 도망·겁먹고 도망 1200 cm/s (배회 150) | `KidnapperMonster` |
| 납치범 시야 거리 | 7500 cm (반각 130°, 놓친 뒤 3 s면 포기) | `KidnapperMonster` |
| 납치범 메고 가는 시간 / 총 맞고 도망 시간 | 20 s / 7 s (움찔 포함, 빛에 겁먹으면 2.4 s) | `KidnapperMonster` |
| 납치범 내려놓은 뒤 계속 달림 / 아무도 안 건드림 | 4 s / 45 s | `KidnapperMonster` |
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
- **빛 발견** (`Alert` 상태): 배회·서성임 중 처음 빛을 감지하면 몸은 제자리에서 방향 그대로 멈추고, 머리만 빛 쪽으로 홱 돌린 뒤 입을 살짝 벌려 포효합니다(`LS_Roar`). 끝나면 사냥을 시작하고, 포효 중 빛이 꺼져도 빛이 있던 곳으로 갑니다.
- **눈 빛남:** 사냥 중(포효 이후·추격·공격·처형)에는 텍스처의 붉은 눈이 새빨갛게 빛나고(`M_LightSeeker`의 `EyeGlow`, 마스크 `T_LightSeeker_EyeMask`), 눈 앞의 약한 붉은 빛이 주변을 비춥니다. 사냥이 끝나면 서서히 꺼집니다. 이 빛은 괴물이 감지하지 않습니다. 수치는 `Monster|Alert`의 `EyeGlowIntensity`, `EyeGlowColor`, `EyeLightIntensity`, `EyeLightRadius`. 라이트 시커·라이트 피어는 눈이 약하게(`EyeGlowIntensity` 15, `EyeLightIntensity` 1) 빛나고, 손전등이 닿는 정도인 15 m 안으로 화면이 다가와야 보입니다(`EyeShowDistance`, 그 뒤 `EyeShowFadeDistance` 3 m에 걸쳐 사라짐). 관전 중이면 보고 있는 사람 시점 기준입니다.
- 공격·처형 중에는 머리가 정면을 응시하고, 몸 전체를 앞으로 기울이며, 발은 다리 IK로 발끝을 바닥에 붙입니다(`Monster|Animation|Attack`).

### 사운드 시커 연출

모델은 Meshy 거미(귀가 박힌 살덩이 + 사람 팔 다리 8개), 뼈대와 모션은 Mixall 거미(`Content/Monster/SoundSeeker/`)입니다. 크기 2.5배(키 약 113 cm, 다리 폭 약 235 cm). 가져온 피부가 너무 창백해 손전등에 하얗게 날아가서, 텍스처를 `SkinTint`(0.15)로 어둡게 하는 `M_SoundSeekerSkin`을 생성자에서 입힙니다.

- **모션:** 배회·추격 모두 걷기(`SoundSeekerwalk`). 걷기는 느리게 재생하고 어깨·팔꿈치 스윙을 `StrideScale`(1.8배)만큼 넓혀 큰 보폭으로 걷습니다. 머리·턱·척추 뼈가 없어 몸통 뼈(`body_018`) 하나와 다리만 다룹니다.
- **추격 (`Monster|Animation|Chase`):** 보폭이 `ChaseStrideScale`(2.4배)로 커지고 걸음도 빨라집니다. 맨 앞 두 팔(`ClawHands`)은 걷기에서 빠져 앞쪽 허공을 번갈아 움켜쥐고(`ClawReach`, `ClawSweep`, `ClawRate`), 몸통이 0.3~1초마다 다리는 그대로 둔 채 홱 비틀립니다(`TwistAngles` 좌우 50°·앞뒤 20°·옆 35°).
- **벽 넘기·지붕 (`Monster|Climb`):** 추격 중 4 m 안에 폭 2 m 이상, 높이 4.5 m 이하의 벽이 있고 반대편에 내려설 곳이 있으며 길찾기로 돌아가는 길이 직선의 1.4배를 넘으면, 서버가 트레이스로 벽→위→반대편 표면 경로를 만들어 복제하고 모든 컴퓨터가 몸을 면에 붙여 기어 넘습니다(`ClimbSpeed` 380 cm/s). 나무처럼 좁은 것은 돌아갑니다. 소리가 지붕 아래(실내)에서 나면 벽을 타고 지붕으로 올라가 소리 위를 돌아다니고, 밖에서 소리가 나면 내려가 쫓으며, `RoofGiveUpTime`(8초) 동안 소리가 없으면 올라온 길로 내려와 추격을 끝냅니다.
- **처형 (`Monster|Execution`):** 닿거나 덮친 플레이어를 붙잡아 약 3초 동안:
  1. 몸통 앞을 들며 덮치고, 팔 6개(`WrapHands`)가 차례로 허벅지→위팔→옆머리를 자기 쪽에서 움켜쥡니다. 뼈 이름의 L/R은 실제와 반대라 "_L_" 팔이 거미 오른쪽입니다.
  2. 플레이어를 몸 쪽으로 끌어당겨 들어 올리고 몸통을 숙입니다.
  3. 1.5초부터 팔들이 뒷다리로 몸을 일으키며(`FaceRiseHeight` 70 cm) 차례로 얼굴 앞으로 와서, 잡힌 사람 화면을 손바닥으로 덮습니다. 손마다 화면 칸(`FaceCoverSlots`), 거리(`FaceCoverDepths`), 기울기(`FaceCoverTilts`)가 달라 불규칙하게 겹치고, 손바닥 방향(`WrapPalmNormals`)은 메시에서 잰 값입니다. 시선은 아래로 `FaceLookDown`(25°) 숙여 몸통이 보입니다. 마지막 손이 덮으면 화면이 까매지고 기절합니다.
  - 손이 하나 붙을 때마다 질척한 소리(`SS_Squelch_01~08` 중 하나, 음높이 ±15%)가 나고 잡힌 사람 화면에 핏자국이 번집니다(`GetVictimHurtFlash`).
- **손목·팔:** 손마다 아래쪽(매달렸을 때는 몸 쪽도)으로 트레이스해서 실제 표면을 찾고, 어깨·팔꿈치 2관절 IK로 손목을 그 표면 위에 놓습니다. 둥근 줄기에서는 옆 다리가 줄기를 감싸고, 경사·바위에서도 손이 붙습니다(`bHandsOnSurface`, 화면에 보일 때만, 데디케이티드 서버 제외). 짚은 손은 손바닥이 그 표면에 평평하게 붙고, 든 손은 팔뚝에서 땅 쪽으로 `HandHangAngle`(55°) 처집니다. `Monster|Animation|Hand`.
- **매달리기 (`Monster|Perch`):** 배회하다 멈춰 있을 때 `PerchCheckInterval`(4초)마다 `PerchChance`(30%) 확률로 `PerchSearchRadius`(15 m) 안의 나무 줄기나 벽을 찾습니다. `PerchMinHeight`(2 m) 높이에서 수평 트레이스(삼각형 충돌까지)를 쏴서 거의 수직인 면을 찾고, 바닥부터 50 cm 간격으로 면이 끊김 없이 이어지는 높이를 잽니다. 붙는 높이는 매번 `PerchHeightRange`(345~690 cm) 안에서 무작위로 정하되, 면이 그보다 낮으면 면 꼭대기에서 `PerchSurfaceAbove`(60 cm) 아래에 붙습니다(최소 2 m). 붙을 지점 양옆으로 `PerchMinWidth`(80 cm) 폭만큼 면이 이어져야 해서 얇은 벽 끝면이나 가는 나무에는 붙지 않습니다. 나무와 벽을 구분하지 않아 어떤 맵에서든 동작합니다.
  1. 면 앞(`PerchStandOff` 70 cm)까지 걸어가서 면을 보고, 줄기를 타고 올라가 끝에 반 바퀴 돌아 머리를 아래로 매달립니다(`ClimbUpTime` 1.4초, `ClimbReferenceHeight` 345 cm 기준이고 높을수록 비례해서 길어짐).
  2. `PerchDuration`(20~60초) 동안 대기 모션으로 버팁니다. 오르골 소리 안에서는 내려오지 않습니다.
  3. 소리를 들으면 손을 놓고 소리 쪽으로 몸을 틀며 떨어져(`DropTime` 0.45초) 바로 추격합니다. 시간이 다 되면 머리부터 기어 내려옵니다(`ClimbDownTime` 1.1초). 내려온 뒤 `PerchCooldown`(30초) 동안은 다시 붙지 않습니다.
  - 캡슐은 바닥에 그대로 두고 보이는 몸만 `PerchPivot`으로 옮깁니다. 매달린 동안은 캡슐이 플레이어와 부딪히지 않고, 닿으면 공격하는 판정도 꺼집니다. 단계(`Perch`)와 붙은 지점만 복제하고 몸 움직임은 각 컴퓨터가 계산합니다.

### 샷 피어 연출

모델은 Meshy 사슴(`Content/Monster/ShotFear/`), 뼈대와 모션은 Animal Variety Pack(PROTOFACTOR, 무료)의 수사슴입니다.

- **뼈대:** `SK_ShotFear`는 팩의 `SK_DeerStag_Skeleton`을 같이 씁니다. 관절을 Meshy 사슴 비율(1.25배)에 맞게 옮기고 턱뼈 `STAG_-Jaw`를 머리 밑에 추가했습니다. 팩 스켈레톤에도 턱뼈가 들어가 있습니다.
- **추격 중 기괴한 움직임:** 플레이어를 쫓는 동안(`Chase`)에만 서서히 바뀌고 평소 배회는 그대로입니다. ① 끊기며 돌진: `ChaseStutterCycle`(0.55초)마다 끝에서 `ChaseHitchTime`(0.08~0.2초) 동안 속도를 `ChaseHitchSpeed`(25%)로 떨어뜨리고 달리기 모션을 얼렸다가, 나머지 동안 더 빨리 달려 평균 속도는 `ChaseSpeed` 그대로입니다. 멈칫하는 순간은 서버 시간과 복제되는 시드(`StutterSeed`)로 계산해서 모든 화면이 같습니다. ② 머리 고정: 몸이 출렁여도 머리는 쫓는 플레이어 쪽을 향한 채 흔들리지 않습니다(`ChaseHeadLockMaxAngle` 80°까지). ③ 고개 꺾기: `ChaseHeadTiltInterval`(2~4.5초)마다 고개가 옆으로 `ChaseHeadTiltAngle`(80°) 확 꺾였다가 `ChaseHeadTiltHold`(0.5~1.2초) 버티고 홱 돌아옵니다. ④ 목(가슴과 머리 사이) 꺾임: 목뼈 3개가 박자를 조금씩 밀어 뱀처럼 좌우·위아래로 `ChaseNeckSwayAngle`(45°) 꿈틀대고(`ChaseNeckSwayRate` 초당 2.2번), `ChaseNeckJerkInterval`(0.35~1초)마다 목 전체가 마디마다 반대 방향으로 `ChaseNeckJerkAngle`(75°)씩 꺾여 지그재그로 부러진 것처럼 접혔다가 `ChaseNeckJerkHold`(0.15~0.45초) 버티고 돌아옵니다(위아래·옆·비스듬히 중 무작위). 목이 움직여도 머리는 플레이어에 고정됩니다. 뼈를 늘리지 않고 회전만 씁니다.
- **모션:** `Anim/A_ShotFear_*`는 수사슴 모션을 복제해 뼈 길이만 이 몸에 맞게 다시 구운 것입니다(걷기·달리기·둘러보기·뿔 공격·피격·죽음 등).
- **공격:** 뿔 공격(`A_ShotFear_AntlersAttack`)을 `STAG_-Spine1`부터 앞쪽 몸에만 입혀 뒷다리는 계속 달리면서 들이받습니다. 캡슐은 길찾기 메시에 맞춰 반경 35, 반높이 100 cm이고, 몸이 긴 만큼 닿으면 공격 여유 거리를 60 cm로 늘렸습니다. 달리기(갤럽)가 공중에 뜨는 모션이라 추격 중 벽이나 다른 괴물에 막혀 멈추면 달리기를 정지하지 않고 대기 모션으로 바꿉니다(`bIdleWhenStoppedHunting`).
- **처형 (뿔로 꿰어 들어 올리기):** 휘두르기에 맞거나 몸에 닿으면 처형에 들어갑니다. 약 2.6초.
  1. 찌르기(`GoreTime` 0.33초): 플레이어는 **서 있던 자리 그대로** 있고, 사슴이 머리만 `GoreHeadTilt`(75°)만큼 코끝을 숙여(목도 `GoreDipAngle` 15° 더 숙임) 뿔을 앞으로 수평하게 박습니다. 모션은 목이 아직 앞으로 뻗어 있는 `GoreHoldTime`(0.42초)에서 멈춥니다(그 뒤로 가면 머리가 가슴 위로 올라와 몸으로 파고듭니다).
  2. 들어 올리기(`LiftTime` 0.6초): 찔린 순간부터 `CarryBlendTime`(0.25초)에 걸쳐 플레이어가 축 늘어진 자세로 바뀌며 뿔 위에 얹힙니다. 서 있던 높이보다 내려가지 않고, 뿔이 올라가야 같이 들립니다. 사슴은 몸 앞쪽을 `RearAngle`(12°) 일으키고 목뼈를 `LiftAngle`(60°)만큼 고르게 나눠 세우되(`LiftNeckBaseBias` 0), 머리는 `LiftHeadTilt`(55°)만큼 앞으로 숙여 뿔이 앞쪽 위를 향합니다. 머리가 가슴보다 `MinHeadForward`(30 cm) 이상 앞에 있도록 목을 조절해 머리와 몸 사이에 목이 항상 보입니다. 플레이어는 머리 위 뿔 뿌리 쪽(`AntlerHoldPoint`)에 배를 바짝 붙여(`VictimHangDrop` -5 cm) 뿔이 몸통을 관통한 것처럼 보이게 하고, 상체를 `VictimFoldAngle`(85°) 접은 채 다리는 뒤로 처져(`VictimLegTrail` 0.6) ∧자로 걸쳐집니다.
  3. 흔들기(`ShakeCount` 3번, `ShakeAngle` 70°, `ShakeRate` 0.6회/초, `ShakeSharpness` 0.75, `ShakeWindUp` 1.6 — 휘두를 때 출발은 천천히 하다가 빨라짐, `ShakeHold` 0.4 — 한 번 넘어가는 시간의 40%는 끝에서 멈춰 있음, 매번 좌우 각도를 `ShakeAngleJitter`(±45%), 휘두르는 속도를 `ShakeSpeedJitter`(±35%), 끝에서 멈추는 시간을 `ShakeHoldJitter`(±60%) 안에서, 위아래 기울기를 `ShakeNodAngle`(±25°) 안에서 무작위로 정해 대각선으로 불규칙하게 휘두름 — 무작위 값은 서버가 잡을 때 정한 `ShakeSeed`로 뽑아 모든 컴퓨터가 똑같이 봄, 시간 제한 없이 횟수만큼 흔들고, 기본값이면 약 2.9초): 좌우로 확확 휘두릅니다. 좌우 회전은 지금 목이 뻗은 방향에 수직인 축으로 어깨 쪽 목뼈에 많이 나눠 줘서, 세운 목이 제자리에서 비틀리지 않고 목 전체가 옆으로 기울며 휘둘립니다. 한 번 넘어갈 때마다 가운데는 확 빠르게 지나가고 양쪽 끝에 가까워질수록 서서히 감속해 멈춘 뒤 반대로 휘두릅니다(tanh 곡선). `ShakeSharpness`가 클수록 가운데가 빠르고 감속이 끝에 몰립니다. 가운데에서 한쪽 끝으로 간 뒤 끝에서 끝으로 `ShakeCount`번 넘어가고, 마지막은 늘 던지는 반대쪽(사슴의 왼쪽) 끝에서 끝나 거기서 오른쪽으로 크게 휘둘러 던집니다.
  4. 내던지기(`TossTime` 0.3초, `TossAngle` 50°): 사슴의 오른쪽으로 머리를 휘둘러 `TossDistance`(260 cm) 옆 바닥으로 던집니다. 떨어지면 기절합니다.
  - 사슴은 뼈를 **회전만** 합니다(위치를 옮기지 않아 목이 늘어나지 않음). 빛 괴물의 물기 연출(`ApplyChewPose`)은 쓰지 않습니다.
  - 잡힌 플레이어는 뿔 지점(`AntlerHoldPoint`, 머리를 따라감)에 박혀 있고, 머리가 좌우로 돌면 몸도 같이 돕니다. 서버가 위치를 보내지 않고 **모든 컴퓨터가 같은 시간표로 직접 놓아서** 흔드는 동안에도 뿔에서 어긋나지 않습니다. 걸려 있는 동안은 괴물과 몸이 부딪히지 않습니다.
  - 다른 사람 화면: 배를 축으로 상체가 앞으로 접히고 팔다리·머리가 땅 쪽으로 늘어져 흔들립니다(`PlayerBodyPose::HangLimp`, 뼈 회전만 사용).
  - 잡힌 사람 화면: 찔리기 전에는 박힐 곳을 봅니다. **뿔에 찔린 순간부터 던져질 때까지 시점이 사슴 머리에 고정**됩니다. 찔리는 동안(`CarryBlendTime`)은 머리 한가운데를 바라보고, 뿔 위에 완전히 걸친 순간 몸 위치·방향과 시야 각도를 머리뼈 기준으로 기억해 둔 뒤 몸 전체와 시야를 머리에 통째로 붙여 움직입니다. 머리를 휘두르고 비틀면 몸도 바로 같이 휘둘립니다(다른 사람이 보기엔 함께 움직임). 본인 1인칭 시야 각도만 머리 회전을 `VictimSwingLag`(0.3초)만큼 늦게 부드럽게 따라가, 휘두르는 순간 화면에서 머리가 살짝 먼저 움직였다가 시야가 끌려가며 따라잡습니다. 멈춰 있을 때는 화면에서는 머리 정수리가 처음 모양 그대로 가운데에 멈춰 있고 세상이 휘둘립니다. 던져지면 고정을 풀고 부드럽게 따라갑니다. 뿔이 박히는 순간 화면이 붉게 번쩍이며(`GoreFlash`) 흔들 때마다 약하게 다시 번쩍입니다. 걸려 있는 동안 1인칭 팔은 숨깁니다. 눈(카메라)은 사슴 머리에서 `VictimEyeClearance`(30 cm), 몸 가운데에서 `VictimBodyClearance`(15 cm) 이상 떨어지게 밀어 내 몸속이 보이지 않습니다. 눈·입 초록 연기는 이 사람 화면에서만 새로 만들지 않습니다. 바닥에 떨어지는 순간 화면이 까매지고, 기절한 시점으로 돌아옵니다.
  - 몸 방향: 찔린 뒤로 사슴 머리가 실제로 수평으로 돈 만큼 몸도 돌고, 던져지면 마지막 방향을 유지합니다.
  - 처형 중 총에 맞으면 놓아주고 도주합니다(플레이어는 다치지 않고 떨어집니다).
- **피격:** 총에 맞으면 제자리에서 피격 모션(`HitReactAnimation`, `HitReactDuration` 0.5초)을 한 뒤 도주를 시작합니다. 움찔은 `HitReactCount`로 모든 컴퓨터에서 재생됩니다.
- **눈 빛남:** 사냥 중에는 양쪽 검은 눈 6개가 초록색으로 빛납니다(`M_ShotFear`, 마스크 `T_ShotFear_EyeMask`). 라이트 시커와 같은 방식이고, 눈 조명은 주둥이 앞(`EyeLightOffset`)에 둡니다. 재질은 메시가 아니라 생성자에서 지정합니다.
- **아지랑이:** 사냥 중에만 얼굴과 등에서(재질의 기본 자세 위치 마스크) 몸을 살짝 부풀린 복제 메시(`AuraMesh`, `M_ShotFearAura`)가 눈과 함께 서서히 켜지고, 사냥이 끝나면 꺼집니다. 몸 포즈를 그대로 따라가며 윤곽을 따라 초록 아지랑이가 위로 흘러 올라가고, 눈 주변은 `T_ShotFear_EyeHalo`로 더 밝습니다(`AuraHalo` 6). 평소에는 보이지 않습니다. 밝기·색은 재질의 `AuraColor`, `BodyIntensity`, `AuraThickness`.
- **눈·입 연기:** 사냥 중에는 눈 6개와 입(`WispSources`)에서 초록 연기 조각(`M_ShotFearWisp`, 카메라를 향하는 스프라이트)이 피어올라 커지면서 흩어집니다. 머리의 이동과 회전을 `WispFollow`(0.95)만큼 그대로 따라가서 눈·입 주변에 머물고, 생기자마자 보인 뒤 천천히(`WispRiseSpeed` 10 cm/s) 올라갑니다. 연기 모양은 `T_SmokePuffLight_EOO_Loop` 플립북입니다. 수치는 `Monster|Aura`의 `WispRate`(초당 30), `WispLifetime`(1.3초), `WispStartSize`/`WispEndSize`(5→18 cm), `WispRiseSpeed`, `WispDriftSpeed`, `WispMaxCount`(64). 그리는 컴퓨터에서만 만들고 서버에는 없습니다.
- **사냥 자세:** 사냥 중에는 고개를 `HuntHeadDip`(18°)만큼 숙입니다. 절반은 목뼈(`HuntNeckBones`)가, 절반은 머리가 숙입니다.
- 턱은 `JawHingeAxis`(이 몸은 뼈의 Z축)를 중심으로 열립니다.

### 처형 화면 효과 (공용)

- **핏자국:** 괴물의 `GetVictimHurtFlash`(사슴은 뿔이 박힐 때·흔들 때, 거미는 손이 붙을 때) 세기만큼 잡힌 사람 화면 가장자리에 반투명 핏자국(`UBloodOverlayWidget`, `Content/UI/Textures/T_BloodVignette`)이 번지고, 새로 다칠 때마다 화면 전체가 같은 검붉은 색으로 잠깐 물듭니다(`BloodWashOpacity`, `BloodWashFadeSpeed`). 세질수록 안쪽까지 번지고 천천히 마릅니다(`BloodFadeSpeed`).
- **깨어나기:** 처형이 끝나 까만 화면이 걷히면 약 4초 동안 색이 빠지고 어둡고 흐릿한 화면이 심장 박동처럼 맥박치며 돌아옵니다(`ExecutionWake*`). 괴물이 준 피해에는 빨간 피격 테두리(`HitEffectComponent`)를 띄우지 않습니다.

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

### 안전 구역

- `AMonsterSafeZone`(`Monster/MonsterSafeZone.h`)은 모듈 레벨에 놓는 박스입니다. 쉘터 모듈이 씁니다.
- 박스 안에 있는 사람은 **모든 괴물에게 숨겨집니다**: 보이지 않고(`CanSeePoint`), 들고 있는 빛이 무시되고(`IsLightSourceRelevant`), 내는 소리가 들리지 않습니다(`ASoundSeekerMonster::HearSound`). 진정 소리도 밖으로 나가지 않습니다.
- 괴물의 길찾기에서도 빠집니다. 배회 지점으로 뽑히지 않고(`PickWanderPoint`), 그 안으로 가라는 이동 명령은 무시되며(`MoveToward`), `UNavModifierComponent`가 박스를 내비메시에서 잘라 내므로 지나가지도 못합니다.
- 플레이어와 아이템은 아무 제약이 없습니다(충돌 없음). 에디터에서만 초록 박스와 `Monster Safe Zone` 라벨로 보입니다.
- 새 괴물을 만들 때 따로 할 일은 없습니다. 위 네 곳은 `AMonsterBase`에 들어 있어서, 감지를 직접 다시 구현할 때만 `AMonsterSafeZone::IsPointSafe(this, 위치)`를 같이 보면 됩니다.

### 피격

- 괴물은 HP(`MaxHealth`, 기본 300)가 있고, 언리얼 표준 데미지를 받으면 깎이며 잠깐 경직·넉백됩니다. 0이 되면 그 자리에 쓰러져 죽습니다. 추가 반응은 `AMonsterBase::OnHit`에서 합니다(지금은 납치범만 도망). 사슴은 데미지로는 도망치지 않고 소리를 질러야 도망칩니다.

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
- 서버가 다른 플레이어의 조준 방향을 알아야 빛 판정이 맞습니다. 들고 있는 아이템은 소유자의 카메라에 붙고, `ADimhallowCharacter::Tick`이 다른 컴퓨터에서도 카메라 회전을 맞춰 줍니다.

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
- 켜진 오르골 반경 안에서 난 소리(발소리·말소리·총소리 등)는 반경 밖의 소리 괴물에게도 들리지 않습니다. 쫓던 사람이 오르골 범위로 들어가면 마지막으로 들은 곳까지만 갑니다.
- 꺼진 상태로 시작해서 플레이어가 켜는 것을 전제로 합니다. 켜진 상태로 레벨에 배치하면 시작 시 소리 범위 밖에 있던 플레이어에게 음악이 들리지 않을 수 있습니다.

### 무전기·음성 채팅

- 말하는 동안 일정 간격으로 서버에서 `ReportSound(말하는 캐릭터 위치, 반경, 캐릭터)`를 호출하면 소리 괴물이 인식합니다. 블루프린트에서도 호출할 수 있습니다.
- 근접 음성채팅은 `AHorrorCharacter`의 `UVoiceChatComponent`(`Source/Dimhallow/Voice/`)가 처리합니다. 엔진 VoIP(Steam OSS)를 쓰며, 기본은 상시 마이크입니다(`DefaultGame.ini`의 `bRequiresPushToTalk=false`).
  - 다른 플레이어의 목소리는 그 캐릭터 위치에서 3D로 재생되고 `VoiceRadius`(기본 15m)에서 들리지 않게 됩니다. `VoiceAttenuation` 에셋을 지정하면 반경 대신 그 감쇠를 씁니다.
  - 말하는 동안 서버가 `NoiseInterval`(기본 0.5초)마다 `NoiseRadius`(기본 15m)로 `ReportSound`를 호출합니다. 죽은 캐릭터는 보고하지 않습니다.
  - 마이크 크기가 `MinHeardLevel`(기본 0.03, 약 -30 dB)보다 작으면 숨소리·키보드 소리로 보고 괴물에게 알리지 않습니다.
  - `IsTalking()`과 `OnTalkingChanged`는 모든 머신에서 쓸 수 있습니다(말하는 중 아이콘 등).
  - 무전기(`ARadioItem`, `/Game/Items/BP_Item_Radio`): 손에 들고 좌클릭을 누르는 동안 송신합니다. 인벤토리에 무전기를 가진 플레이어가 근접 음성 범위(`VoiceRadius`) 밖에 있으면, 그 목소리를 위치와 상관없이 같은 크기로, 기계음(대역 통과 필터 + 비트크러셔)을 입혀 듣습니다. 범위 안에 있으면 원래 목소리로 듣습니다.
  - 기계음 수치는 `UVoiceChatComponent`의 `Voice Chat|Radio` 카테고리에 있습니다(`RadioFilterFrequency`, `RadioFilterQ`, `RadioSampleRate`, `RadioBitDepth`, `RadioVolume`). `RadioEffectChain`에 이펙트 체인 에셋을 지정하면 이 수치 대신 그 에셋을 씁니다.
  - 엔진은 음성 설정을 **말이 끊겼다가 다시 시작될 때** 적용합니다. 말하는 도중에 송신을 시작하거나 끝내면, 다음에 말이 끊길 때까지 그 목소리가 음소거됩니다. 무전이 끝난 뒤에도 목소리가 맵 전체에 들리는 것을 막기 위해서입니다.
  - 받는 쪽 무전기에서 나는 목소리도 괴물이 듣게 하려면 `ReceiverNoiseRadius`를 0보다 크게 설정합니다. 기본값은 0이라 꺼져 있습니다. 송신 시작·끝 효과음(`TransmitStartSound`/`TransmitEndSound`)도 비어 있습니다.
  - 테스트 레벨 `/Game/Levels/Item_test`에 무전기 2개가 있습니다(x 450, y 300 / 450).
  - 음성은 한 프로세스 PIE에서는 확인하기 어렵습니다. 서로 다른 PC·Steam 계정으로 테스트합니다.

### 그 밖의 기믹 (발전기, 문, 함정 등)

- 한 번 나는 소리는 `ReportSound`, 작동 중 계속 나는 소리는 `USoundSourceComponent`(진정 꺼짐)를 쓰면 괴물 코드 수정 없이 인식됩니다.
- **발전기 배터리:** 발전기는 계기판 상자에 배터리(`ABatteryItem`)를 넣어야 고칠 수 있습니다(`AGeneratorActor::bRequiresBattery`).
  - 배터리는 일반 아이템처럼 E로 줍고 G로 버립니다. 주우면 바로 두 손으로 들고, 드는 동안은 걷기만 되며 칸 바꾸기·다른 아이템 줍기·수리가 막힙니다. 기절하거나 괴물에게 잡히면 발밑에 떨어집니다.
  - 상자(`AGeneratorBatteryBox`, 서버가 발전기마다 만들어 붙임)를 배터리를 든 채 E로 누르면 배터리가 상자 안으로 옮겨지고 뚜껑이 닫힙니다. 배터리 없이 보면 "배터리가 없습니다", 발전기를 보면 "배터리를 넣으세요"가 뜹니다.
  - 괴물이 듣는 소리: 배터리를 내려놓을 때(`DropNoiseRadius`, 1500 cm), 뚜껑이 닫힐 때(`LidNoiseRadius`, 1500 cm).
  - 2026-12-19부터 발전기는 탈출 조건이 아니라 쉘터 의뢰 단말기의 "발전기 돌리기" 의뢰입니다. 의뢰를 받으면 배터리가 없는 발전기 수만큼 배터리가 쉘터 시작 리프트로 올라옵니다(`URepairGeneratorsMission`). 맵에 배터리를 까는 것은 `AMapGenDirector::bScatterBatteries`를 켤 때만입니다(기본 꺼짐, 켜면 발전기 수 + `SpareBatteries`개). 자세한 내용은 `docs/MAP_GENERATION.md`의 "키카드 발권기와 의뢰 단말기".
  - 들기 자세는 화면 고정(`bFixedInView`)이고, 두 손이 배터리 아래 양쪽 모서리를 받칩니다. 손가락은 `HandFingerJointCurls`로 하나씩, 왼손 방향은 `SupportHandRotation`으로 정합니다.

### 문 (`ADoorActor`)

- 여닫는 소리는 괴물이 듣지 않는다. 그냥 돌아다니던 괴물은 닫힌 문을 무시하고 돌아선다
- 쫓거나 소리·빛을 따라가던 괴물(`IsHunting`)이 닫힌 문에 막히면 문 닫는 걸 못 봤어도 5초(`DoorKnockTime`) 두드린다. 쫓던 괴물이 문 닫히는 걸 봤으면 문까지 달려와 두드린다(2026-12-13, 안에서 총을 쏴도 문 앞에서 돌아가던 것을 바꿈)
- 두드리는 동안 안에서 소리나 빛이 나면 부수고 들어오고, 조용하고 어두우면 포기하고 12초(`DoorGiveUpTime`) 동안 떠난다. 포기하면 따라온 소리·빛을 잊어서(`OnGaveUpDoor`) 바로 되돌아오지 않고, 새 소리·빛이 나야 다시 온다
- 괴물마다 감지 방식대로 온다
  - 사운드 시커: 닫힌 문 너머 방에서 소리가 나면 지붕으로 오르지 않고 문으로 와서 두드린다(`GoKnockOnDoorInto`). 문 없는 건물이나 열린 문이면 예전처럼 지붕으로 오른다
  - 라이트 시커: 창이나 틈으로 새어 나온 빛이 보이면 그 빛이 있는 방의 문으로 와서 두드린다. 안이 안 보이면 오지 않는다
  - 라이트 피어(`BreaksDoorUnlessLit`): 반대로 동작한다. 쫓던 사람이 문 너머로 들어가면 5초 두드리고, 그동안 빛을 받으면(문틈으로 새어 나온 빛이든 누가 비춘 빛이든) 바로 도망가고, 끝까지 어두우면 부수고 들어온다. 문 너머 소리는 상관없다
  - 샷 피어(사슴): 쫓는 중이면 두드린다. 시야에서 놓쳐도 몇 초(`LoseSightTime`)는 계속 쫓기 때문에 못 봤어도 문으로 온다
  - 가면 괴물은 문을 두드리지 않는다(`CanBreakDoors` false). 맴돌던 사람이 안 보이는 채로 닫힌 문 너머에 있으면 그 사람을 놓고 배회한다
  - 납치범은 문을 부수지 않고 돌아간다(`CanBreakDoors`)
- 문 너머 방 찾기(`FindDoorInto`)는 길찾기로 보지 않는다. 목표에서 문까지 트여 있고 괴물이 문 반대편에 있는 닫힌 문을 찾는다(훈제실처럼 문틀이 좁아 길찾기 데이터가 실내로 이어지지 않는 건물도 찾는다)
- 부서진 문은 그 판 동안 닫을 수 없다

#### 문틀과 실내 높이
- 문틀보다 큰 괴물은 열리거나 부서진 문 앞(`DoorSqueezeDistance` 250cm)에서 충돌 크기를 문틀에 맞게 줄여(`SqueezeSize`, 복제) 비집고 들어간다. 몸은 줄지 않고 허리를 숙여(`ApplyDuckPose`) 머리를 낮춘다. 지나간 뒤 자리가 비면 원래 크기로 돌아온다
  - 사슴은 허리 대신 목을 숙여 뿔부터 들어간다(`AShotFearMonster::ApplyDuckPose`). 달리기 동작이 1m 넘게 뛰어오르므로 문간에서는 도약을 낮추고 몸을 수평으로 되돌린 뒤, 뿔이 문틀 아래로 들어올 만큼만 숙인다(`DoorNeckDip`, `DoorHeadDip`, `DoorDipSpeed`). 쫓을 때의 목 꿈틀거림도 그동안 멈춘다
- 건물 문 근처(`DoorCeilingCheckDistance` 20m)에서는 머리 위 천장에도 맞춰 웅크린다(오두막 처마 밑 등)
- 실내 높이(`ADoorActor::GetInsideClearance`, 문 안쪽 바닥 여러 곳에서 잰 천장 높이의 가운데값)가 괴물 키 + 20cm(`DoorInsideHeadroom`)보다 낮은 건물은 그 괴물이 문을 부수지도, 열린 문으로 들어가지도 않는다(`IsTooTallFor`)
  - 2026-12-13 잰 값: 헛간 899, 교회 1481, 온실 336·354, 사냥꾼 작업장 본채 310·325, **훈제실 219**, 오두막 319
  - 괴물 키(충돌 크기): 라이트 피어·라이트 시커 242, 사슴 200, 사운드 시커 112. 그래서 훈제실에는 사운드 시커만 들어간다
  - 문틀: 오두막 99×195, 온실 132~138×205, 작업장 본채 104×202, 훈제실 86×184, 교회 221×320, 헛간 440×458
- 처형할 자리가 없으면(웅크린 상태, 머리 위 `ExecuteHeadroom` 30cm 부족, 붙잡은 사람을 놓을 앞자리가 벽·물건에 막힘. 땅은 막힌 것으로 치지 않아 경사지에서도 처형한다) 처형 대신 한 번 쳐서 그 자리에서 기절시킨다(`HasRoomToExecute`)
- 처리 위치: `AMonsterBase::HandleDoor()`가 `UpdateState()`보다 먼저 돈다. 수치는 `Monster|Door`, `Monster|Execution`

### 괴물이 내는 소리

- 라이트 시커의 빛 발견 포효(`AlertSound`)는 모든 컴퓨터에서 괴물 머리에 붙여 재생하며, 괴물 감지에는 보고하지 않습니다.
- 소리 에셋은 `Content/Audio/Monster/<괴물>/`에 있고, 원본을 자르고 단발로 나눈 wav는 `C:\SoundLibrary\prepared`(git 밖)에 있습니다. 모든 소리는 각 컴퓨터가 복제된 상태를 보고 직접 재생하며, 괴물 감지에는 보고하지 않습니다.
  - **발소리 (`Monster|Sound`):** `FootstepSounds` 중 하나를 발이 땅에 닿는 순간마다 재생합니다. 발이 움직이는 높이 범위를 잊는 속도(`FootstepRangeForgetRate`, 초당 3cm)가 시간 기준이라 프레임과 상관없이 같은 빠르기로 납니다. `log LogDimhallow Verbose`를 켜면 발소리마다 `[Footstep]` 로그가 찍힙니다. `FootstepBones`(다리 끝 뼈)의 몸 기준 높이가 스윙의 바닥에 닿는 순간을 잡습니다(`FootstepMinGap`, `FootstepMinLift`). 라이트 시커·피어는 `ball_l/r`에 공용 `MonsterStep_01~10`, 거미는 다리 끝 8개에 `SS_Step`, 사슴은 앞뒤 발 4개에 `SF_Step`. 뼈를 못 찾으면 `FootstepFallbackInterval` 간격으로 냅니다. `FootstepSounds`가 비어 있으면 예전처럼 `MoveSound`를 반복합니다. 가면 괴물과 납치범은 생성자에서 `FootstepSounds.Reset()`으로 공용 발소리를 비웁니다(각각 무음, 방울 소리).
  - **공격·처형:** `AttackSound`는 휘두르기가 시작될 때(맞든 안 맞든), `ExecuteSound`는 처형이 시작될 때, `ExecuteBiteSound`는 턱이 머리 위로 닫히는 순간(`ExecuteBiteSoundTime`이 0 이상이면 그 시각)에 납니다. 라이트 시커·피어만 깨무는 소리가 있습니다.
  - **상태 변화:** `FleeSound`는 도망칠 때(라이트 피어), `ChaseSound`는 경계 단계 없이 바로 추격할 때(사슴) 납니다. 사슴이 총에 맞아 일어설 때 `RearSound`(울음).
  - **거미:** 땅에서 배회할 때 `IdleSoundInterval`(5~10초)마다 `IdleSounds` 중 하나, 매달렸다 떨어져 착지할 때 `LandSound`.
  - **납치범:** 추격을 시작할 때 웃음(`LaughSound`, 8000 cm까지, 12초에 한 번), 움직이는 동안 방울 소리(`MoveSound`, 3000 cm까지 반복). 발소리는 내지 않습니다 — 공용 `FootstepSounds`를 비워 방울 소리만 남깁니다. 웃음 원본 클립은 앞에 약 0.8초의 정적이 있고 뒤에 징글이 붙어 있어, 에셋을 자르는 대신 재생할 때 양쪽을 잘라냅니다: `ChaseSoundStartTime`(0.8초)에서 시작해 `ChaseSoundLength`(2.3초, 둘 다 클립 시작 기준)에서 `ChaseSoundFadeOut`(0.35초)으로 페이드아웃합니다. 공용 `ChaseSound`와 이름이 겹쳐 웃음만 `LaughSound`로 따로 둡니다.
  - **가면:** 근처를 맴돌거나 손에 잡혀 있을 때 `GiggleSounds`(근처 1·2)를 하나씩(앞 소리가 끝나야 다음), 손에서 뛰어내릴 때도 하나. 얼굴에 붙는 순간 `LatchSound`(라이트 시커 처형 시작 소리), 붙어 있는 동안 `ClingLoopSound` 반복 + `ClingSounds`를 `ClingSoundInterval`마다(본인 화면에서는 시간이 줄수록 더 자주), 처형 시작에 `ExecuteSounds` 중 하나, 피가 뿜을 때마다 `BloodSpurtSounds` 중 하나, 동료가 떼는 동안 `PullSound`(놓으면 끊김).
- 앞으로 공격음·울음소리를 괴물이 듣게 할 때는 낸 주체로 그 괴물 자신을 넘깁니다. 플레이어에게는 들리고 다른 괴물은 무시합니다.

## 4. 테스트 방법

동작 확인은 실제 게임 맵 `/Game/MapGen/Level/Lv_MapGen_Main`에서 합니다. 테스트 전용 맵에서는 헛간·작업등 갓에 빛이 가리는 것처럼 실제 맵에서만 생기는 문제를 못 찾기 때문입니다. `/Game/Levels/Monster_test`는 사운드 시커 1마리만 남아 있는 예전 레벨입니다.

아이템은 주워서 사용합니다(E 줍기, 1~4 슬롯 전환, 좌클릭 사용, R 샷건 재장전, G 버리기). 오르골은 좌클릭을 누르고 있는 동안 재생됩니다.

| 키 | 동작 |
| --- | --- |
| Shift | 달리기 — 발소리 발생 |

콘솔 명령:

| 명령 | 동작 |
| --- | --- |
| `Monster.ShowSoundSources 1` | 발소리·소리 발생원 범위 표시 |
| `Monster.ShowLightSources 1` | 괴물이 인식하는 빛 범위 표시 |
| `Monster.ToggleCalmingSounds` | 오르골 켜기/끄기 (호스트에서 실행) |
| `TestSpawnMonster 종류 [거리cm] [1]` | 내 앞에 괴물 소환(나를 바라보게). 종류는 `LightSeeker`·`LightFear`·`SoundSeeker`·`ShotFear`·`FaceClinger`·`Kidnapper`, 거리 기본 1500, 마지막에 1을 주면 나머지 괴물을 모두 지움. `TestSpawnSoundSeeker` 등 종류별 명령도 있음 |
| `TestSpawnSanta [거리cm] [1]` | 납치범 소환. 시야가 넓고 빨라서 기본 거리가 4000. `TestSpawnKidnapper`도 같음 |
| `TestSantaShotFlee [횟수] [대기초]` | 방장 전용. 산타를 15 m 앞에 불러 0.5초 뒤 내가 쏜 것처럼 맞히고, 9초 동안 1초마다 맞은 곳에서 몇 m 갔는지 로그(`[Test] SantaShotFlee`)로 남김 |
| (소환 위치) | 모든 소환 명령은 앞쪽 지점에서 나무·바위를 건너뛰고 땅(지형)을 찾은 뒤 길찾기 지도 위로 맞춰 놓습니다 |
| `TestClearMonsters` | 맵의 괴물 모두 지우기 |
| `TestThirdPerson [거리] [각도]` | 내 몸 둘레 3인칭 카메라 켜기/끄기. 각도는 시작 위치로 180이 정면, 90·270이 옆 |
| `TestClingMask [1]` / `TestPullMask 1·0·2` | 가면 괴물을 내 얼굴(1이면 가장 가까운 동료)에 붙이기 / 가장 가까운 동료의 가면 떼기 시작·중지, 2는 방장에서 거꾸로 가장 가까운 동료가 내 가면을 떼기 시작(떼는 사람 앞모습 확인용) |
| `TestDown` | 내 캐릭터 기절 |
| `TestGiveItem 이름` | 아이템 받기 |
| `TestGiveItem Battery` | 배터리 받기(바로 두 손으로 듦) |
| `TestSpawnBattery 개수` | 내 앞 바닥에 배터리 놓기(기본 1개, 최대 10개) |
| `TestInsertBattery` | 들고 있는 배터리를 가장 가까운 빈 발전기에 넣기 |

괴물 머리 위에는 `종류: 상태`가 표시되고, 몸통 색·시야 원뿔·목표 지점 선이 상태에 맞춰 그려집니다. 괴물 개체의 `bShowDebug`(기본 꺼짐)로 켤 수 있습니다. 이름만 띄우려면 `bShowName`을 켭니다.

## 5. 기획과 다른 점·정해야 할 것

- **오르골 효과:** README에는 "괴물 반응을 유발"로만 되어 있습니다. 현재 구현은 소리 괴물을 진정시키는 효과입니다.
- **내비게이션:** 괴물마다 `NavInvoker`(Navigation Invoker)가 있어 주변 35m만 실행 중에 내비메시를 만들고 50m 밖은 지운다. 플레이어 주변은 40/60m. 프로젝트 설정은 `RuntimeGeneration=Dynamic`, `bGenerateNavigationOnlyAroundNavigationInvokers=True`, 지오메트리 수집은 워커 스레드(`bDoFullyAsyncNavDataGathering`)라서 맵에 내비메시를 미리 구워 둘 필요가 없고, 맵에는 범위(`NavMeshBoundsVolume`)만 있으면 된다. 게임 맵 로딩 화면은 첫 내비메시 작업이 끝날 때까지 기다린다(최대 15초). 맵 전체 빌드는 지형 충돌이 준비되기 전에 돌아 지형에 내비메시가 깔리지 않으므로 쓰지 않는다(아래 "내비메시 검사 테스트").
- **생성:** 생성 맵(`Lv_MapGen_Main`)에서는 `AMapGenDirector`가 판 시작 때 6종(납치범 포함) 25마리(종류마다 최소 2, 모듈 근처 8, 시작 지점 근처 제외)를 놓고 판 내내 항상 활성으로 둔다(자세한 규칙은 `docs/MAP_GENERATION.md`). 플레이어 근처에서만 활성화하는 방식은 필요해지면 추가한다.
- **스턴:** 사슴이 총에 맞을 때 일어서는 것만 있습니다. 다른 괴물의 샷건·조명탄 피격 스턴은 넣지 않기로 했습니다.
- **사운드:** 2026-11-18 사용자가 고른 소리로 전부 교체했습니다(위 "괴물이 내는 소리"). 라이트 피어는 라이트 시커의 포효·휘두르기·깨무는 소리를 같이 씁니다.

## 6. 확인하지 못한 것

- 멀티플레이: 라이트 시커의 처형(잡힌 사람 시점·암전·옆에서 보는 화면)은 에디터 2인 PIE로 확인했습니다. 실제 두 PC(Steam) 환경과 소리 괴물·총 피격 괴물은 2인 이상으로 돌려 보지 않았습니다.
- 멀티(2인 이상) 확인은 팀원들이 모일 때 한 번에 하기로 했습니다. 가면 괴물이 다른 사람 머리에 붙은 모습도 그때 확인합니다.
- 플레이어 발소리는 바닥별입니다(`FootstepNoiseComponent::SurfaceSounds`: 흙·풀·자갈·나무·돌·금속, 콘크리트는 돌, 건초는 풀). 밟은 곳의 Physical Surface 이름(Project Settings > Physics에 6종 추가)을 먼저 보고, 없으면 재질 이름의 단어(예: `MI_Cabin_FloorBoards`→나무, `MI_Floor_Concrete`→돌), 외곽 갈대밭(플레이 영역 밖, `EdgeFieldSurface`)은 위치로 판정해 풀이고(갈대·풀 메시는 충돌이 없음), 맵 지형(숲 바닥, `LandscapeSurface`)은 흙입니다. 나무 그루터기·이름 없는 소품처럼 알 수 없는 것을 밟으면 그것을 빼고 아래를 다시 봐서(`UnknownGroundLayers` 3겹, `UnknownGroundSeeThrough` 300cm) 밑에 깔린 바닥 소리를 내고, 그래도 모르면 마지막으로 알아낸 바닥을 이어서 씁니다. 처음부터 모를 때만 돌(`DefaultSurface`)입니다. 착지할 때는 그 바닥 발소리를 `LandingVolume`(1.4배)로 냅니다. 맵 재질에 Physical Material을 지정하는 일은 맵 담당 팀원과 맞춰야 합니다. 오르골은 `MusicBox_Loop`입니다.
- 소리는 오프스크린 PIE에서 `au.DumpActiveSounds`로 재생 목록을 찍어 확인했습니다(괴물 발소리·거미·사슴·가면 붙음·발전기 폭발·심장·결과 화면 등). 라이트 시커 포효·공격, 라이트 피어 도망, 거미 공격·착지, 가면 처형·떼기, 아이템·상점 소리는 직접 재생되는 것까지는 보지 못했습니다.

## 내비메시 검사 테스트

- `GameMap.MonsterNavigation`: 실제 게임 맵(`Lv_MapGen_Main`)을 PIE로 띄워, 괴물이 전부 내비메시 위에 서는지 확인합니다(보통 15초 안쪽, 최대 90초).
- 실행: `UnrealEditor-Cmd.exe Dimhallow.uproject -ExecCmds="Automation RunTests GameMap;Quit" -unattended -nopause -NullRHI`
- `Dimhallow` 묶음과 따로 돌립니다. 묶음 안에서 돌리면 앞선 테스트들이 남긴 임시 월드 때문에 맵을 불러오다 에디터가 크래시합니다.
- 내비메시는 괴물·플레이어 주변만 만듭니다(인보커 35/50m). 맵 전체 빌드는 지형 충돌이 준비되기 전에 돌아 지형에 내비메시가 깔리지 않으므로 쓰지 않습니다. 이 테스트가 그 경우를 잡아냅니다.

## 가면 괴물

모델은 Meshy로 만든 가면(앞면: 금 간 도자기 웃는 얼굴, 뒷면: 생살·눈알 4개·입)에 블렌더에서 눈알 구슬 4개, 벌레 다리 24개, 뼈를 붙인 것입니다(`Content/Monster/FaceClinger/`).

- **뼈:** `eye_0`~`eye_3`, `jaw`, `leg_00_1`~`leg_23_3`(다리마다 3마디). 언리얼 컴포넌트 기준 뒷면(얼굴에 닿는 쪽)이 -Y, 위가 +Z입니다.
- **포즈:** 애니메이션 없이 `UPoseableMeshComponent`(`MaskMesh`)의 뼈를 코드로 돌립니다. 붙어 있는 동안 다리는 머리를 감싸며 꿈틀대고 가끔 경련, 눈알은 각자 8방향·가운데로 확 움직였다 부르르, 턱은 이빨 딱딱과 부르르를 번갈아 합니다. 수치는 `Monster|Cling|Pose`.
- **남은 시간 표시 (붙은 사람 화면에서만):** 기절까지 남은 시간을 가면 움직임으로 보여 줍니다. 다른 사람이 보는 모습은 그대로입니다. 진행도 `DreadStartProgress`(50%)부터 다리가 머리를 더 조이고(`DreadLegCurl` 20°), 다리·턱·눈알·키득 소리가 빨라지며(`DreadTempo` 1.8배), 눈알이 점점 가운데(피해자)를 보고, 가면이 `ViewDistance` 17cm에서 `DreadViewDistance` 14cm로 다가옵니다(더 가까우면 눈알이 카메라에 잘림). `FrenzyStartProgress`(80%)부터는 마지막 발작으로 더 조이고(`FrenzyLegCurl` 35°) 더 빨라지며(`FrenzyTempo` 3.5배) 눈알 4개가 정면에 고정된 채 점점 세게 떱니다(`FrenzyEyeTremble` 6°). 진행도 기준이라 옮겨 붙어 30초 만에 기절할 때도 같은 모습이 1.5배 빠르게 나옵니다. 붙은 시각과 기절 시간을 복제해 피해자 컴퓨터가 계산합니다. 수치는 `Monster|Cling|Dread`. 화면도 진행도 `ClingRedStartProgress`(20%)부터 점점 붉어져 마지막에는 초록·파랑이 `ClingRedGreenBlueGain`(0.3)만 남고, 80%부터는 심장 박동처럼 맥박칩니다(플레이어 `Downed|FaceClinger`, 1인칭 카메라 후처리 색 조절).
- **처형:** 45초(옮겨 붙었으면 30초)가 다 되면 바로 기절하지 않고 `ExecuteTime`(3초) 동안 처형한 뒤 기절시키고 떨어져 도망갑니다. 떼고 있던 동료는 손을 놓고(떼기 취소), 처형 중에는 새로 뗄 수 없습니다. 몸 모션은 쥐어뜯기 그대로입니다. 피해자 화면에서는 가면이 `ExecuteRamTime`(0.25초) 만에 `ExecuteRamDistance`(4cm) 더 박히며 떨고, 입이 `ExecuteMouthGape`(42°)까지 벌어지고, 눈알이 입 쪽으로 몰리며(`ExecuteEyeGather`) 화면 쪽으로 튀어나옵니다(`ExecuteEyeRush` 5cm). 화면은 `ExecuteRedShare`(45%)까지 새빨개지고 `ExecuteBlackShare`(70%)부터 검게 꺼지며, 기절 뒤에는 다른 처형처럼 검은 화면에서 깨어나는 연출로 이어집니다. 다른 사람(과 3인칭으로 보는 본인)에게는 가면 모습은 그대로이고, 가면과 얼굴 사이 가장자리에서 피가 `BloodSpurtInterval`(0.14~0.3초)마다 `BloodSpurtLength`(0.16초) 동안 2~4갈래로 분무기처럼 뿜어집니다. 아주 작은 방울(`BloodDropSize` 0.15~0.5cm)을 줄기당 초당 `BloodDropsPerSecond`(900)개 넓게 뿌리고, 공기 저항(`BloodDrag`)으로 금방 느려져 `BloodMistLife`(0.35~0.9초) 떠 있다 사라집니다. 바닥 자국은 남기지 않습니다(맵 생성 모듈 바닥은 데칼을 받지 않고, 판으로 깐 자국은 어울리지 않아 뺐습니다). 뿜을 때마다 `BloodSpurtSounds` 중 하나가 납니다. 피는 엔진 구체를 인스턴스로 그리는 코드 효과라 에셋이 없습니다. 처형 시작 시각을 복제해 모든 컴퓨터가 같은 진행도로 그립니다. 자동 테스트 `Dimhallow.Monster.FaceClingerExecute`가 남은 시간 연출 단계, 시간이 다 되면 처형 시작·떼기 취소, 처형 중 떼기 불가, 피해자 화면 붉어짐·암전, 처형 뒤 기절·가면 도망을 확인합니다. 수치는 `Monster|Cling|Execute`, `Monster|Cling|Execute|Blood`.
- **붙은 모습:** 붙은 사람 화면에서는 1인칭 카메라 앞 `ViewDistance`에, 다른 사람에게는 몸의 `head` 뼈 앞 `FaceOffset`에 붙습니다.
- **붙은 사람 몸짓:** 다른 사람 눈에는 붙은 사람이 양손으로 가면을 감싸 쥐고 허리를 숙였다 펴며 몸부림칩니다. Meshy 모션 Head Hold in Pain을 플레이어 모델에 리깅해 뽑아 블렌더에서 마네킹 뼈대로 옮긴 `A_Player_MaskHeadHold`(3.7초 반복)를 `spine_01`부터 위 상체에만 덮고(`ADimhallowCharacter::ApplyMaskClawPose`), 다리는 걷기 그대로입니다. 원래 모션은 손이 머리 위를 잡아서, 위팔을 아래로 `MaskClawShoulderDrop`(40°) 내리고 팔꿈치를 `MaskClawElbowBend`(40°, 쥐어뜯듯 ±`MaskClawScratch` 8°) 더 굽히고 손끝을 얼굴 쪽으로 `MaskClawWristTurn`(30°) 돌립니다. 0.3초에 걸쳐 들어가고 빠지며(`Mask|Animation`), 머리를 숙이면 가면도 머리를 따라갑니다. 붙어 있는 동안은 손에 든 아이템이 안 보이고(맨손) 손전등도 꺼집니다.
- **텍스처:** 가면 텍스처는 작은 조각이 많아 낮은 밉에서 번지므로 NeverStream·밉 없음으로 둡니다. 재질은 양면입니다.
- **살 꿈틀거림:** 붙어 있는 동안 가면 안쪽 근육이 띠처럼 미끄러지며 불룩거리고(가끔 한 부분이 빠르게 경련), 몸체 전체가 숨 쉬듯 부풀었다 줄며 물결치고 가끔 옆으로 움찔합니다. 뼈가 아니라 재질의 정점 이동(World Position Offset)입니다. `M_FaceClinger_Mask`의 부모를 엔진 FBX 재질에서 복사한 `M_FaceClinger_Base`로 바꾸고, 그 Custom 노드 `Writhe`에서 계산합니다. 정점은 위치로만 움직여서(법선 사용 안 함) 같은 자리의 경계 정점이 벌어지지 않고, 안쪽 면의 불룩한 곳은 색이 살짝 밝아집니다. 재질 파라미터(`Writhe` 그룹): `InnerAmp` 0.7cm, `BodyAmp` 0.65cm, `BreatheRate` 0.55회/초, `Speed` 1, `ShadeAmount` 0.45. 세기 `Writhe`는 코드가 정합니다. 평소 0, 붙으면 `MaskWrithe`(1), 동료가 떼는 중 `MaskWritheWhilePulled`(1.8), 붙은 사람 자기 화면에서는 `MaskWritheOwnViewScale`(0.8)배이고, 초당 `MaskWritheChangeRate`(2.5)씩 바뀝니다(`Monster|Cling|Writhe`).
- **떼어 주는 모션:** 동료가 E를 누르기 시작하면 두 사람이 마주 선 채 고정됩니다(둘 다 걷기·점프 불가, 떼는 사람은 아이템 사용 불가). 떼는 사람은 피해자 정면 `PullStanceDistance`(35cm) 자리로 `MaskPullStepSpeed`(350cm/s)로 미끄러져 서고, 그동안 두 사람 캡슐은 서로 막지 않습니다(양쪽 모두 무시해야 합니다. 한쪽만 무시하면 겹친 몸을 풀려고 엔진이 피해자를 뒤로 밀어내 손이 닿지 않음). 두 사람 시선은 서로를 향해 돌아갑니다. 흐름은 다음과 같습니다.
  1. 잡기: `PullGripTime`(0.4초) 동안 양손을 뻗어 가면 양옆 가장자리(`PullGripPoint`)를 쥡니다. 발전기 수리 팔과 같은 코드 IK라 움직이는 가면을 따라가고, 1인칭 팔도 화면에서 가면 위에 보이게 맞춥니다. 손 회전은 각도 값이 아니라 뼈대 기준 자세의 손가락·손바닥 방향에서 계산합니다(`MakeGripRotation`): 손바닥은 서로 마주 보고, 손목은 가면 양쪽 가장자리에서 가면 앞면보다 뒤쪽(`PullGripPoint` 14, -2, 0)에 둬서, 손등이 가면 옆선 뒤에 숨고 손이 가면 옆을 직접 쥡니다. 이 값은 가면 메시 공간 단위라 메시 축소 비율만큼 작아집니다(1 ≈ 0.5cm). 손 방향도 가면 축에 고정해(손가락은 가면 앞면에서 얼굴 쪽, 손바닥은 가면 가운데), 피해자 자기 화면에서는 가면이 머리가 아니라 눈앞 17cm에 떠 있으므로 손 자리를 따로(`PullGripPointOwnView` 15, 6, 0) 둬서 네 손가락이 화면 속 가면 양쪽 가장자리를 넘어 안쪽에 걸친 모습이 보이게(가면 밖 허공으로 삐져나오지 않음) 하고, 가면이 돌거나 기울어도 손이 붙어 따라갑니다. 손이 가면 뒤까지 닿으려면 팔이 닿는 거리여야 해서, 마주 서는 거리를 35cm로 두고 몸 젖히기도 10°로 작게 둡니다(거리가 멀면 팔이 다 펴져도 손이 가면 앞에서 멈추고 손가락이 앞면에 드러남). 엄지를 뺀 네 손가락은 거의 편 채 마디마다 조금씩만 굽혀(`MaskPullFingerJointCurl` 뿌리 38°·가운데 28°·끝 12°, 당길 때마다 `MaskPullYankTighten` 6°씩 더) 가장자리를 돌아 가면 안쪽(얼굴과 닿는 면)에 대고 가면을 끌어당기며, 앞에서는 보이지 않습니다. 엄지는 굽히지 않고(`MaskPullThumbCurl` 0°) 뿌리를 벌려(`MaskPullThumbRootLeft/Right` yaw 35°) 가면 옆 위쪽으로 보이게 둡니다. 마디별 굽힘은 `PlayerBodyPose::FArmSettings::FingerJointCurl`로 다른 손 자세에도 쓸 수 있습니다.
  - 1인칭 팔은 벽을 뚫지 않게 카메라 쪽으로 눌러 그리고(`FirstPersonScale` 0.6) 시야각도 따로 써서(`FirstPersonFieldOfView` 70°, 화면은 90°) 늘 세상보다 앞에 보입니다. 가면을 쥐는 동안만 이 둘을 화면과 같게(1, 90°) 풀어, 1인칭에서도 3인칭과 똑같이 손가락이 가면 뒤로 가려지게 하고, 끝나면 되돌립니다.
  2. 당기기: 초당 `PullTugRate`(1.4)번 홱 당겼다 늦춥니다. 세기는 진행도에 따라 `PullTugStartStrength`(0.35)에서 1로 커집니다. 당길 때마다 떼는 사람이 `MaskPullLeanBack`(10°)까지 몸을 젖히고 손가락을 더 꽉 쥡니다. 가면은 진행도만큼 `PullLift`(7cm), 당길 때마다 `PullTugLift`(5cm) 더 얼굴에서 들리고, 다리는 `PullLegClutch`(28°)만큼 머리를 더 감아쥡니다. 피해자는 숙였던 상체가 펴지고, 목·머리는 쥐어뜯는 모션이 끄덕이지 못하게 걷기 자세의 곧은 방향에 고정한 뒤 `MaskPulledHeadLift`(22°)만큼 들어 얼굴이 떼는 사람을 봅니다(고개가 숙여지면 가면이 기울어 그 뒤에 숨은 떼는 사람 손가락이 드러나기 때문). 두 손은 계속 머리(가면)를 쥐어뜯습니다. 피해자 화면에서는 가면이 멀어지며 양옆으로 떼는 사람의 손이 보입니다.
  3. 뜯어내기: 진행도가 다 차면 가면이 얼굴에서 떨어져 떼는 사람 손에 들립니다(피해자는 이때부터 자유). 떼는 사람이 팔을 뻗어 몸에서 떼어 든 가슴 아래(`HeldOffset` 눈에서 앞 35·아래 15cm, 피해자는 이미 뒤로 물러나 있어 겹치지 않음, 들고 있는 동안은 시선을 따라 고개를 숙이지 않음)에서 `HeldStruggleTime`(1.2초) 동안 이리저리 비틀고 홱홱 움직이며(`HeldShake` 3cm, `HeldTwist` 22°, 가끔 크게 경련) 다리를 벌려 허우적거리고(`HeldLegFlail` 40°, 두 배 빠르게), 떼는 사람 손은 흔들리는 가면을 그대로 쥐고 따라갑니다. 그 뒤
     - 옆으로 뛰어내리기(70%): 떼는 사람 왼쪽이나 오른쪽 `HopDistance`(170cm)로 `HopHeight`(50cm) 포물선을 그리며 `HopTime`(0.55초) 동안 뛰어내리고, 공중에서 몸을 뒤집어 등을 아래로 다리부터 내려앉습니다. 땅에 닿으면 투명해져 도망갑니다. 떼는 사람 두 손은 `MaskPullRipTime`(0.7초) 동안 뒤로 튕깁니다.
     - 옮겨 붙기(`JumpToPullerChance` 30%): 손에서 그대로 떼는 사람 얼굴로 뛰어올라 붙습니다. 이때는 `ClingDownTimeOnPuller`(30초) 만에 기절합니다(처음 붙었을 때는 `ClingDownTime` 45초).
     - 서버만 결과를 정하고, 들고 있는 사람(`Holder`)·시작 시각·뛰어내리는 출발·도착 지점과 시각을 복제해 모든 컴퓨터가 같은 모습을 그립니다.
  4. 중간에 놓으면 손이 `MaskPullLetGoTime`(0.3초)에 걸쳐 아래로 떨어지고, 피해자는 다시 숙입니다.
  - 모든 단계는 시간이 아니라 진행도와 고정 길이 값으로 움직이므로, `PullTime`(5초)을 바꿔도 모션이 그대로 맞습니다(길어지면 당기는 횟수만 늘어남). 수치는 `Monster|Cling|Pull`(가면)과 `Mask|Pull`(플레이어)에 있습니다. 새로 복제하는 값은 떼는 사람이 설 자리(`PullSpot`) 하나이고, 나머지는 이미 복제되던 떼는 사람·시작 시각으로 각 컴퓨터가 계산합니다. 자동 테스트 `Dimhallow.Monster.FaceClingerPull`이 고정·자리·놓기를 확인합니다.
- **소리:** 근처에서는 `FC_Near_01·02`를 하나씩 번갈아 냅니다(`GiggleSounds`). 나머지는 위 "괴물이 내는 소리"의 가면 항목 참고.
- **테스트 명령:** `TestClingMask`(내 얼굴에 바로 붙이기), `TestPullMask 1/0`(가장 가까운 붙은 동료의 가면 떼기 시작/중지), `TestSpawnFaceClinger`는 없고 `TestSpawnMonster FaceClinger 거리 1`을 씁니다.

## 납치범

맵 생성 담당 팀원(`map_generation` 브랜치)이 만든 괴물을 2026-11-19 `YW_Branch`에 합쳤습니다. 모델·모션은 `Content/Monster/Kidnapper/`, 코드는 `KidnapperMonster`, 끌려가는 사람의 남은 시간 바는 `Variant_Horror/UI/CarriedBarWidget`입니다.

- **추격:** 시야로만 찾고, 소리에는 반응하지 않습니다. 처음 본 플레이어를 놓칠 때까지(3초) 쫓습니다. 경계 포효 없이 바로 달려오며 웃음소리를 냅니다.
- **잡기:** 3 m 안에서 덮치는(잡는 범위는 반경 4 m, 앞쪽 좌우 90°) 전신 모션(`bFullBodyAttackAnimation`, 발이 땅에 붙어 제자리에서 덮침)으로 잡습니다. 피해는 주지 않고(`TakeAttackVictim`) 어깨에 메고(`SeatShoulderBone`~`SeatNeckBone`) 다른 플레이어들에게서 먼 쪽으로 한 방향씩 달아납니다.
- **메고 달리는 방향:** 길(내비게이션)은 괴물·플레이어 주변 약 35~40m만 실행 중에 만들어집니다. 그래서 메고 있는 동안은 다음을 함께 씁니다.
  - 정찰점(`NavScoutActor`): 최고 속도로 `CarryNavScoutLeadTime`(1.5초) 거리 앞에 두어, 앞쪽 길을 반경 30m로 미리 만듭니다.
  - 큰 방향: 잡을 때 다른 플레이어에게서 멀어지고, 바로 앞에 길이 있으며, 플레이 영역 끝까지 가장 멀리(`CarryBearingReach` 500m까지) 뻗는 방향을 고릅니다. 길 끝에서 다시 고를 때도 이 방향과 맞는 정도를 세제곱(`CarryBearingSharpness` 3)으로 강하게 반영해서, 돌아가더라도 다시 그 방향으로 갑니다.
  - 이어 주기: 목표에 닿기 `FleeChainLeadTime`(0.4초)에 판단 간격을 더한 시간 전에 다음 목표를 넘겨, 구간마다 멈췄다 다시 달리지 않습니다.
  - 가속력: 메고 있는 동안 `CarryMaxAcceleration`(8000)으로 올렸다가 내려놓으면 되돌립니다.
  - 사람을 메고는 플레이 영역 끝 `CarryPlayAreaMargin`(10m) 안쪽까지만 갑니다.
  - 결과(맵 안쪽 6곳 평균, 20초): 메고 도망 속도가 3750 cm/s일 때 초당 50프레임 이상이면 약 400m(최고 490m), 초당 13프레임이면 약 250m였습니다. 낮은 프레임에서 짧은 건 길 조각이 지도에 붙는 속도가 프레임에 묶여 있어서이고, 길찾기 설정을 건드려야 해서 그대로 뒀습니다. 속도를 1200 cm/s로 낮춘 뒤로는 거리도 그만큼(약 0.32배, 130m 안팎) 줄어듭니다 — 다시 재지는 않았습니다. 멀리 끌고 가는 쪽이 중요하면 속도 대신 `CarryDuration`(현재 20초)을 늘리는 편이 모션과 어울립니다.
- **끼었을 때:** 몸이 길찾기 기준(반지름 약 34cm)보다 넓어 나무와 바위 사이 같은 틈에 낄 수 있습니다. `FleeStuckTime`(0.7초) 동안 `FleeStuckSpeed`(100cm/s)만큼도 못 움직이면 그 방향(앞뒤 45°)을 빼고 다시 고르고, 바위 충돌 안에 끼어 어느 쪽도 길이 없으면 마지막으로 잘 움직이던 자리(몇 m 뒤)로 옮겨 놓고 다시 고릅니다.
- **메인 사람:** 조작이 잠기고, 괴물 둘레를 도는 관전 카메라(`SpectatesWhileHeld`)로 보며 남은 시간 바가 뜹니다. `CarryDuration`(20초)이 지나면 그 자리에 내려놓습니다(괴물 뒤쪽).
- **속도:** 추격은 2500 cm/s로 멀리서도 따라잡고, 메고 도망·겁먹고 도망은 1200 cm/s입니다. 메고 달리는 모션(`CarryRunAnimation`)은 이 속도에서 재생 배율 약 1.9배로 `PostureAnimationMaxRate`(2.2) 안에 들어와 발이 미끄러지지 않습니다. 추격 모션은 `MoveAnimationSpeed`(300)에 비해 여전히 빨라 2.2배에서 걸립니다.
- **겁먹기 (`Monster|Fear`):** 샷건(`bFearsShots`, 켜짐), 손전등(`bFearsLight`), 오르골(`bFearsMusicBox`), 쳐다보기(`bFearsStare`, 화면 가운데 12° 안에 0.3초) 넷이 있고 지금은 샷건만 켜져 있습니다. 겁먹으면 팔로 얼굴을 가리며 움찔한 뒤 위협 반대쪽으로 도망가고, 메고 있던 사람은 내려놓습니다. 도망은 메고 달릴 때와 같은 방식(`CarryMaxAcceleration` 가속, 구간 이어 달리기, 정찰점으로 앞길 만들기)이고, 큰 방향은 길이 멀리 뚫린 쪽 중 쏜 사람 반대쪽을 크게 쳐서 고릅니다. 총은 `ShotScaredDuration`(15초), 빛은 `ScaredDuration`(2.4초) 동안 달립니다(7초일 때 약 40~70 m). 총 맞은 뒤에는 도망이 끝나고도 `ShotCalmTime`(30초) 동안 배회만 하고 아무도 안 건드립니다. 사람을 내려놓은 뒤에도 `DropRunTime`(15초) 동안 같은 방식으로 멀리 달아나고, `DropCalmTime`(90초) 동안 안 건드립니다.
- **괴물 공통 코드 변경:** 납치범을 위해 `MonsterBase`에 `bPlayClipsAsMade`(코드 자세 덧씌우기 끔), `bFullBodyAttackAnimation`, `TakeAttackVictim`, `SpectatesWhileHeld`·`GetSpectatePivot`·`GetHeldProgress`가 생겼습니다. 모두 기본값이 꺼져 있어 다른 괴물에는 영향이 없습니다.
- **주의:** 시작 리프트처럼 높은 곳이나 구조물 안에 있는 플레이어는 시야선이 막혀 쫓다가 놓칠 수 있습니다(정상 동작).


## 시체와 잔해

- 2026-12-19부터 시체는 끌지 않는다. 죽은 몸은 `CorpseLifetime`(3초) 동안 쓰러진 채 누워 있다가 사라지고, 그 자리 바닥에 **괴물 잔해**(`AMonsterRemainsItem`)를 하나 떨어뜨린다(`AMonsterBase::VanishCorpse`, 서버)
  - 잔해는 `AValuableItem`이라 평범한 판매품처럼 주워 들고 다니며, 쉘터 시작 리프트에 올려 판다. 판매가는 떨어뜨린 괴물의 `CorpseValue`(복제되는 `Price`)이고, 판매가 표 `DT_ItemSellPrice`에는 **행을 넣지 않는다**(행이 있으면 모든 괴물의 잔해가 같은 값이 된다). 팔리면 `ItemSold`와 함께 `CorpseSold` 부임무 이벤트도 보낸다
  - 아직 모양이 없어 지름 30cm 공이다(`/Game/Items/Meshes/MonsterRemains/SM_Item_MonsterRemains`, 재질 `MI_Field_VoidFlesh`, 구 충돌 하나, 원본 `SourceArt/Items/MonsterRemains/build_remains.py`). 무게 6kg
  - 괴물마다 `RemainsClass`로 다른 잔해 클래스를 줄 수 있다. 기본은 `AMonsterRemainsItem`
- 값(`CorpseValue`): 사슴 450, 산타 350, 거미 300, 빛 겁쟁이 250, 빛 추적자 200, 가면 0. 0이면 잔해 없이 사라지기만 한다
- 없앤 것: 시체 끌기(`HandleDragRequest`, `Drag*` 수치, 플레이어 `DraggingCorpse`·끄는 속도), 쉘터 입구 옆 시체 리프트 `ACorpseLiftActor`(클래스와 `Lv_Shelter_L01`의 `CorpseLift` 액터), 테스트 명령 `TestDragCorpse`·`TestCorpseLift`. 괴물은 더 이상 `IInteractable`이 아니다
- 테스트: `Dimhallow.Monster.Remains`
