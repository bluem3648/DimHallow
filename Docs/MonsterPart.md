# 몬스터 파트 정리

몬스터 파트에서 지금까지 구현한 내용과, 다른 파트(특히 아이템)에서 몬스터와 연결할 때 알아야 할 것을 정리한 문서입니다. 코드는 `Source/gogameso/Monster/`, 테스트 레벨은 `/Game/Levels/Monster_test`입니다.

## 1. 구현된 괴물

모든 괴물은 `AMonsterBase`를 상속하고, 서버에서 `PerceptionInterval`(0.15초)마다 `UpdateState()`를 돌려 상태를 정합니다. 상태는 Wander / Chase / Attack / Flee / Linger / Calm이고 클라이언트로 리플리케이트됩니다.

| 괴물 | 클래스 | 반응 | 약점·대처 |
| --- | --- | --- | --- |
| 빛을 따라오는 괴물 | `ALightSeekerMonster` | 먼저 인식한 광원으로 가서 그 위치를 공격. 빛을 직접 맞으면 더 빨라짐 | 불을 끄면 마지막 위치를 공격한 뒤 서성이다 배회로 복귀 |
| 빛을 피하는 괴물 | `ALightFearMonster` | 시야에 먼저 들어온 플레이어를 추격·공격 | 빛을 비추면 공격 중이어도 취소하고 도주 |
| 소리에 반응하는 괴물 | `ASoundSeekerMonster` | 들은 소리 위치로 가서 공격. 시야는 쓰지 않음 | 오르골(진정 소리) 범위 안에서는 공격성을 잃고 배회. 걸으면 들리지 않음 |
| 총을 무서워하는 괴물 | `AShotFearMonster` | 시야에 먼저 들어온 플레이어를 추격·공격. 이동 소리 없음 | 피격되면 쏜 사람 반대쪽으로 멀리 도주 |

공통 규칙:

- 공격은 전부 같은 방식입니다. 목표 방향으로 돌아선 뒤 선딜(`AttackWindup`) → 전방 부채꼴 범위 피해 → 쿨다운. 방향은 공격 시작 시 고정됩니다.
- 괴물은 체력이 없어 죽지 않습니다. 괴물끼리는 서로 피해를 주지 않고, 서로가 낸 소리도 듣지 않습니다.
- 추격 대상은 "먼저 인식한 쪽"을 끝까지 유지합니다. 더 가까운 플레이어가 나타나도 바꾸지 않습니다.
- 밸런스 수치는 전부 디테일 패널의 `Monster|...` 카테고리에 노출되어 있습니다.

주요 수치 (기본값):

| 항목 | 값 | 위치 |
| --- | --- | --- |
| 배회 / 추격 속도 | 150 / 400 cm/s | `MonsterBase` |
| 시야 거리 / 반각 | 2000 cm / 60° | `MonsterBase` |
| 공격 피해 / 범위 / 반각 | 25 / 250 cm / 60° | `MonsterBase` |
| 공격 선딜 / 쿨다운 | 0.4 s / 1.5 s | `MonsterBase` |
| 총 피격 시 도주 거리 | 6000 cm (테스트 레벨 개체만 2000) | `ShotFearMonster` |
| 총 피격 시 도주 속도 / 최대 시간 | 650 cm/s / 10 s | `ShotFearMonster` |
| 발소리가 나는 최소 속도 | 400 cm/s (걷기 250, 달리기 600) | `FootstepNoiseComponent` |
| 발소리 반경 / 간격 | 1500 cm / 0.4 s | `FootstepNoiseComponent` |
| 걷는 발소리 (괴물은 못 들음) | 50 cm/s 이상, 플레이어에게 800 cm까지, 0.6 s 간격 | `FootstepNoiseComponent` |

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
- `bIgnoreAfterAttack`은 기본값(true)이라, 괴물이 조명탄 위치를 한 번 공격한 뒤 일정 시간 무시하고 다른 곳으로 갑니다.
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

### 괴물이 내는 소리 (추후)

- 괴물의 공격음·울음소리를 넣을 때는 낸 주체로 그 괴물 자신을 넘깁니다. 플레이어에게는 들리고 다른 괴물은 무시합니다.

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
- **미구현:** 괴물 스폰·디스폰(플레이어 근처 생성, 멀어지면 제거), 스턴, 실제 메시·애니메이션(지금은 임시 실린더), 괴물 자체 소리.

## 6. 확인하지 못한 것

- 멀티플레이: 소리 괴물, 총 피격 괴물, G·T 키는 1인 PIE에서만 확인했습니다. 서버 RPC로 만들어 두었지만 클라이언트 2인 이상으로 돌려 보지는 않았습니다.
- `MusicBox_Test`는 리플리케이트되지 않는 일반 큐브라, 클라이언트 화면에서는 G를 눌러도 음악이 켜지거나 꺼지지 않습니다. 괴물 반응은 서버 기준으로 정상입니다.
- 발소리(달리기 `SW_Footstep`, 걷기 `SW_FootstepWalk`)와 오르골은 직접 합성한 임시 사운드입니다. 발소리는 숲 바닥을 조용히 밟는 느낌으로 맞췄고 에셋 `Volume`은 0.25입니다. 원본 wav는 `SourceAssets/Audio/Monster/`에 있습니다.
