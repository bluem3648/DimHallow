# Git LFS 사용 가이드

> 이 프로젝트는 언리얼 에셋과 원본 아트 같은 큰 바이너리 파일을 **Git LFS**로 관리한다.
> 평소에는 일반 Git처럼 쓰면 되고, 아래 몇 가지만 지키면 된다.

---

## 1. Git LFS가 뭔가요?

- Git은 파일이 바뀔 때마다 전체 사본을 기록에 쌓는다. 텍스트 코드는 괜찮지만, 수십 MB짜리 `.uasset`이나 `.png`가 쌓이면 저장소가 금방 무거워진다.
- Git LFS는 큰 파일의 **실제 내용은 LFS 서버(GitHub)에 따로 올리고**, Git 기록에는 짧은 "포인터" 텍스트만 남긴다.
- 사용자는 차이를 거의 느끼지 못한다. `add`, `commit`, `push`, `pull`을 똑같이 쓰면 LFS가 알아서 처리한다.

---

## 2. 처음 한 번만 하는 설정

1. Git LFS 설치 여부를 확인한다. 최신 Git for Windows에는 기본으로 들어 있다.
   ```
   git lfs version
   ```
   버전이 나오지 않으면 https://git-lfs.com 에서 설치한다.
2. 내 PC에서 LFS를 켠다. 컴퓨터마다 한 번만 하면 된다.
   ```
   git lfs install
   ```
3. 그다음 평소처럼 `git clone` 하면 LFS 파일까지 함께 받아진다.

---

## 3. 어떤 파일이 LFS로 관리되나요?

루트의 `.gitattributes`에 적힌 확장자가 자동으로 LFS로 들어간다. 따로 명령할 필요는 없다.

| 분류 | 확장자 |
|---|---|
| 언리얼 에셋 | `.uasset`, `.umap` |
| 원본 아트 | `.blend`, `.fbx`, `.obj`, `.abc` |
| 이미지 | `.png`, `.jpg`, `.jpeg`, `.tga`, `.psd`, `.exr`, `.hdr`, `.tif`, `.tiff` |
| 오디오/영상 | `.wav`, `.mp3`, `.ogg`, `.mp4` |

현재 추적 목록은 다음 명령으로 확인할 수 있다.
```
git lfs track
```

원본 아트 파일(.blend, .fbx, 원본 텍스처)은 `SourceArt/` 폴더에 둔다. 언리얼로 임포트된 결과물은 `Content/` 아래 `.uasset`으로 따로 저장된다.

---

## 4. 평소 작업 흐름

일반 Git과 같다.
```
git pull
(작업)
git add <파일>
git commit -m "feat: ..."
git push
```

커밋 전에 LFS로 제대로 들어가는지 확인하고 싶으면:
```
git lfs status        # 이번 커밋에서 LFS로 올라갈 파일
git lfs ls-files      # 저장소에서 LFS로 관리 중인 파일 목록
```

---

## 5. 새로운 파일 형식을 LFS에 추가하려면

목록에 없는 큰 바이너리 형식(예: `.ztl`)을 새로 쓰게 되면, **그 파일을 커밋하기 전에** 추적을 추가한다.
```
git lfs track "*.ztl"
git add .gitattributes
git commit -m "chore: Git LFS 추적 대상에 .ztl 추가"
```
이미 일반 파일로 커밋한 뒤에 추가하면, 그 이전 기록은 LFS로 바뀌지 않는다. 그 경우에는 혼자 고치지 말고 팀에 먼저 공유한다.

---

## 6. 주의할 점

- **언리얼 에셋은 병합(merge)이 안 된다.** 두 사람이 같은 `.uasset`이나 `.umap`을 동시에 고치면 한쪽 작업을 버려야 한다. 같은 레벨이나 에셋을 고칠 때는 미리 팀 채팅에 알린다. 필요하면 잠금 기능을 쓴다.
  ```
  git lfs lock Content/MapGen/Level/Lv_Modules.umap     # 잠금 (다른 사람은 push 불가)
  git lfs locks                                         # 잠금 목록
  git lfs unlock Content/MapGen/Level/Lv_Modules.umap   # 작업 끝나면 해제
  ```
- **GitHub LFS 용량에는 한도가 있다.** 저장 용량과 다운로드 대역폭이 요금제별로 제한된다. 저장소 소유자의 GitHub Settings → Billing에서 사용량을 확인한다. 필요 없는 대용량 파일(테스트용 고해상도 텍스처, 영상 등)은 올리지 않는다.
- **자동 생성 파일은 올리지 않는다.** `Saved/`, `Intermediate/`, `DerivedDataCache/`, Blender 백업(`*.blend1`)은 `.gitignore`로 제외되어 있다.

---

## 7. 자주 생기는 문제

| 증상 | 원인과 해결 |
|---|---|
| 에셋을 열면 깨져 있고, 파일 크기가 1KB 정도이며 내용이 `version https://git-lfs...`로 시작한다 | LFS 실제 파일을 받지 못하고 포인터만 받은 상태다. `git lfs install` 후 `git lfs pull`을 실행한다. |
| push할 때 LFS 업로드 오류나 인증 오류가 난다 | GitHub 로그인이 풀린 경우가 많다. 다시 로그인하고 push한다. 용량 한도 초과 메시지가 나오면 저장소 소유자에게 알린다. |
| `git lfs` 명령을 찾을 수 없다고 나온다 | Git LFS가 설치되지 않았다. 2장을 참고해 설치한다. |
| 큰 파일이 LFS가 아니라 일반 파일로 커밋됐다 | 확장자가 `.gitattributes`에 없었던 경우다. push하기 전이면 `git reset HEAD~1`로 커밋을 되돌리고, 5장대로 추적을 추가한 뒤 다시 커밋한다. 이미 push했다면 팀에 공유한다. |
