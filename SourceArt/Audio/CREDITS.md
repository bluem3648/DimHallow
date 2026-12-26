# 음원 출처

프로젝트에 들어간 음원의 원본과 출처입니다. 드래그해서 임포트할 때 에셋 이름이
그대로 붙으므로, 파일 이름은 원본 이름이 아니라 에셋 이름으로 둡니다.

| 파일 | 원본 | 출처 | 라이선스 |
| --- | --- | --- | --- |
| `S_Kidnapper_Laugh_01.mp3` | `536245__cloud-10__ho-ho-ho-merry-christmas.mp3` | [freesound.org #536245](https://freesound.org/s/536245/) (cloud-10) | 저작권 없는 음원으로 받음 — 배포 전 라이선스(CC0/CC-BY) 확인 필요 |

납치범이 추적을 시작할 때 재생합니다. 원본은 앞에 약 0.8초의 정적이 있고 뒤에는
징글이 붙어 있어, 에셋을 자르지 않고 재생할 때 양쪽을 잘라냅니다.
앞은 `ChaseSoundStartTime`(기본 0.8초)에서 시작하고, 뒤는
`ChaseSoundLength`(기본 2.3초, 클립 시작 기준)에서 페이드로 끊습니다.

| 파일 | 원본 | 출처 | 라이선스 |
| --- | --- | --- | --- |
| `S_Kidnapper_Bells_01.wav` | `517638__samuelgremaud__bell-rattle-2.wav` | [freesound.org #517638](https://freesound.org/s/517638/) (samuelgremaud) | 저작권 없는 음원으로 받음 — 배포 전 라이선스 확인 필요 |

방울 소리는 납치범이 움직이는 동안 반복 재생합니다(`MonsterBase::MoveSound`).
원본은 1.1~1.2초 간격으로 방울을 흔드는 소리가 이어지는 15.46초 클립입니다. 3초에서
그냥 자르면 흔드는 소리 사이의 정적에서 잘려 한 박자가 길어지므로, 흔드는 소리
직전의 정적에서 세 번째 다음까지(0.461초~4.077초, 3.616초) 잘랐습니다. 양 끝이 정적이라
크로스페이드 없이 이어지고, 루프를 넘어가는 간격(1.27초)도 클립 안의 간격(1.12/1.22초)과
비슷합니다. 양 끝 5ms는 페이드, 24bit 48kHz → 16bit 48kHz.

자르는 데 쓴 스크립트는 `make_bell_loop.py`입니다. 원본 경로는 받은 사람의 다운로드
폴더를 가리키고 있으니, 다시 자를 때는 `SRC`와 `SHAKES`(루프에 담을 방울 횟수)만
고치면 됩니다.

## 공포 이상행동: 소리 지르기

공포가 높을 때 캐릭터가 지르는 남자 비명입니다. 지를 때마다 서버가 넷 중 하나를 골라 모두 같은 소리를 듣습니다(`UFearSymptomComponent::ScreamSounds`).
freesound.org 미리듣기(128kbps mp3)를 받아 앞 정적을 자르고 크기를 맞춘 뒤 16bit wav로 저장했습니다. 가공한 파일은 `C:\SoundLibrary\prepared\Player`에 있습니다.

| 파일 | 원본 | 출처 | 라이선스 | 가공 |
| --- | --- | --- | --- | --- |
| `Player_Scream_01` | man's scream.wav | [freesound.org #219814](https://freesound.org/s/219814/) (saraonsins) | CC0 | 앞 1초, 끝 0.18초 페이드 |
| `Player_Scream_02` | A single scream of a young male | [freesound.org #759458](https://freesound.org/s/759458/) (akridiy) | CC0 | 앞 1초, 끝 0.18초 페이드 |
| `Player_Scream_03` | Man frightened yelling.wav | [freesound.org #220818](https://freesound.org/s/220818/) (EricSueiro) | CC0 | 전체(0.84초) |
| `Player_Scream_04` | Wounded man scream | [freesound.org #221544](https://freesound.org/s/221544/) (joseppujol) | CC0 | 소리 나는 구간(1.22초) |
| `Player_PunchHit` | hits_and_punches hit21 | [OpenGameArt "37 hitspunches"](https://opengameart.org/content/37-hitspunches) (independent.nu ljudbank) | CC0 | 원본 그대로(1.2초) |
| `Player_PunchSwing` | swishes swish-1 | [OpenGameArt "Swishes Sound Pack"](https://opengameart.org/content/swishes-sound-pack) (artisticdude) | CC0 | 원본 그대로(0.13초) |

## 축음기 (2026-12-25)

`Phonograph_Loop`, `Phonograph_Needle`: 외부 음원 없이 `SourceArt/Items/Phonograph/make_phonograph_sounds.py`로 합성했습니다. 곡도 새로 쓴 것입니다.

## 의뢰·카트·아이템 물리 (2026-12-24)

모두 Joseph SARDIN - BigSoundBank.com의 CC0 음원입니다. 필요한 부분만 자르고 크기를 맞춰 16bit 48kHz wav로 만들었습니다.

| 파일 | 출처 | 라이선스 |
| --- | --- | --- |
| `Ritual_ChantLoop` | [BigSoundBank #3255](https://bigsoundbank.com/whisper-1-s3255.html) | CC0 |
| `Cart_RollLoop` | [BigSoundBank #0343](https://bigsoundbank.com/old-squeaky-stroller-3-s0343.html) | CC0 |
| `Item_LandHeavy` | [BigSoundBank #3296](https://bigsoundbank.com/dumbbell-placed-2-s3296.html) | CC0 |
| `Heavy_DragLoop` | [BigSoundBank #0756](https://bigsoundbank.com/bin-that-slides-s0756.html) | CC0 |
| `Ritual_PlaceOffering` | [BigSoundBank #2453](https://bigsoundbank.com/body-fall-2-s2453.html) | CC0 |
| `Waste_SackDrop` | [BigSoundBank #0576](https://bigsoundbank.com/canvas-bag-on-floor-s0576.html) | CC0 |
| `Cart_Bump` | [BigSoundBank #1266](https://bigsoundbank.com/metal-trash-can-s1266.html) | CC0 |
| `Commission_Bell` | [BigSoundBank #2844](https://bigsoundbank.com/typewriter-bell-s2844.html) | CC0 |
| `Ritual_CandleIgnite` | [BigSoundBank #1340](https://bigsoundbank.com/gasoline-fire-1-s1340.html) | CC0 |
| `Keycard_Print` | [BigSoundBank #3264](https://bigsoundbank.com/old-calculator-ticket-1-s3264.html) | CC0 |
| `Revive_Switch` | [BigSoundBank #3061](https://bigsoundbank.com/industrial-switch-1-s3061.html) | CC0 |
| `Lift_Place` | [BigSoundBank #3297](https://bigsoundbank.com/dumbbell-placed-3-s3297.html) | CC0 |
| `Lift_Reject` | [BigSoundBank #1585](https://bigsoundbank.com/buzzer-3-s1585.html) | CC0 |
| `Lift_Delivery` | [BigSoundBank #1269](https://bigsoundbank.com/industrial-doorbell-s1269.html) | CC0 |

`Item_LandLight`, `Ritual_FinishBell`, `Landfill_Bury`, `Offering_Drop`은 전에 받아 둔 후보(대부분 Sonniss GDC Game Audio 묶음)에서 잘랐습니다.
