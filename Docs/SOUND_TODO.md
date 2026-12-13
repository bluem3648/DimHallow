# 나중에 교체할 임시 소리

지금은 있는 소리를 임시로 넣어 두었다. 한꺼번에 찾아서 바꿀 것.

| 쓰는 곳 | 필요한 소리 | 지금 임시 소리 | 바꾸는 곳 |
|---|---|---|---|
| 문 열기 | 낡은 나무문 열리는 소리 | `Interaction/Door_Open` | `ADoorActor` → `OpenSound` |
| 문 닫기 | 나무문 쾅 닫히는 소리 | `Interaction/Generator_LidClose` | `ADoorActor` → `CloseSound` |
| 괴물이 문 두드리기 | 문을 주먹으로 쾅 치는 소리 | `Items/Battery_Drop` | `ADoorActor` → `KnockSound` |
| 문 부서짐 | 나무문 박살 나는 소리 | `Interaction/Exit_HatchPress` | `ADoorActor` → `BreakSound` |
| 아이템 지직거림(먹통 직전) | 전기가 지지직 흐르는 반복음, 1.5초 이상 | `Environment/Radio_Static` (높은 음) | `AItemBase` → `ShockCrackleSound` |
| 아이템 먹통 되는 순간 | 전기가 팍 튀는 소리 | `Interaction/Generator_BatteryInsert` (높은 음) | `AItemBase` → `ShockPopSound` |
| 먹통인 아이템 누르기 | 딸깍 헛누르는 소리 | `Interaction/Flashlight_On` | `AItemBase` → `ShortedUseSound` |
| 송전탑 방전 | 고압 전기가 파직 튀는 소리 | `Interaction/Generator_BatteryInsert` (높은 음) | `APylonShock` → `SparkSound` |
| 쓰레기 더미 뒤지기 | 쓰레기·봉투를 부스럭거리는 소리(반복) | `Items/Medkit_Bandage` (낮은 음) | `ATrashPileActor` → `RummageSound` |
| 쓰레기 더미 무너짐 | 잡동사니가 와르르 무너지는 소리 | `Interaction/Generator_LidClose` (낮은 음) | `ATrashPileActor` → `CollapseSound` |
| 깡통 쏟아짐 | 빈 깡통이 바닥에 부딪히는 소리 여러 개 | `Footstep/FS_Metal_01~06` (높은 음) | `ATrashPileActor` → `CanSounds` |
| 쥐 떼 | 쥐 여러 마리가 찍찍거리며 달아나는 소리 | `Monster/FaceClinger/FC_Near_01` (높은 음) | `ATrashPileActor` → `RatSound` |
| 제단에 유골함 올리기 | 도자기 항아리를 돌 위에 놓는 소리 | `Items/Battery_Drop` (높은 음) | `AChurchAltarActor` → `PlaceSound` |
| 부활 기다리는 동안 | 낮은 종소리나 심장 소리(점점 빨라짐) | `Player/Player_Heartbeat` | `AChurchAltarActor` → `BeatSound` |
| 부활하는 순간 | 숨을 크게 들이쉬며 깨어나는 소리 | `Monster/WellGhost/WG_ReturnBreath` | `AChurchAltarActor` → `ReturnSound` |
