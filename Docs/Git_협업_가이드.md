# Tank Survivors — Git 협업 가이드

팀원: 권정혁(팀장) · 이재민 · 신승민
개발 환경: Windows + Visual Studio 2022 + GitHub

이 문서는 세 명이 같은 저장소에서 서로의 코드를 망가뜨리지 않고 작업하기 위한 규칙이다.
처음이라면 **0장 → 1장(팀장만) → 2장(각자 1회)** 순서로 한 번 따라 하고, 이후에는 **4장 하루 작업 흐름**만 반복하면 된다.

---

## 0. 한눈에 보는 핵심 규칙 10개

1. `main`은 **항상 빌드되고 실행되는 상태**로 유지한다.
2. `main`에 직접 commit·push 하지 않는다. **Pull Request(PR)로만** 합친다.
3. 작업은 항상 **기능 브랜치** `feature/이름-기능` 에서 한다. (예: `feature/jh-tcp-connect`)
4. 작업 시작 전에 **반드시 `main`을 pull** 해서 최신 상태에서 브랜치를 만든다.
5. 커밋 전에 **Debug|x64 빌드 성공**을 확인한다. 빌드가 깨진 상태로 커밋하지 않는다.
6. 커밋 메시지는 `[#이슈번호] 타입: 한 줄 요약` 형식으로 쓴다.
7. 하루 작업이 끝나면 **자기 브랜치를 push** 한다. (PC 고장·분실 대비)
8. PR은 **지정된 검토자 1명이 승인**해야 합친다.
9. `Bin/`, `Intermediate/`, `.vs/`, `*.user` 같은 빌드 산출물은 올리지 않는다. (`.gitignore`가 처리)
10. 그날 한 일과 검증 결과를 `Docs/DevLog.md`에 기록한다.

---

## 1. 저장소 만들기 (팀장 1회)

### 1-1. GitHub 저장소 생성
1. GitHub → **New repository**
2. Repository name: `TankSurvivors`, 공개 범위: **Private**
3. README·.gitignore·license 추가 옵션은 **모두 체크 해제** (이미 로컬 폴더에 있음)
4. **Create repository**

### 1-2. 로컬 폴더를 저장소로 올리기
`TankSurvivors` 폴더에서 Git Bash(또는 터미널)를 열고:

```bash
git init
git branch -M main
git add .
git status            # Bin/, Intermediate/, .vs/ 가 목록에 없는지 확인!
git commit -m "chore: 기존 cg_final_project 코드로 저장소 초기 구성"
git remote add origin https://github.com/<계정>/TankSurvivors.git
git push -u origin main
```

> `git status`에서 `Client/Assets/Models/*.obj` 는 **보여야 정상**이다. 이 프로젝트의 `.obj`는 3D 모델 파일이다.

### 1-3. 팀원 초대
저장소 → **Settings → Collaborators → Add people** → 이재민, 신승민의 GitHub 계정 추가.
팀원은 메일로 온 초대를 **수락**해야 push 할 수 있다.

### 1-4. main 브랜치 보호 (실수로 main에 push 하는 것 방지)
저장소 → **Settings → Branches → Add branch protection rule** (또는 Rules → Rulesets)
- Branch name pattern: `main`
- ✅ **Require a pull request before merging**
  - ✅ Require approvals: **1**
- ✅ Do not allow bypassing the above settings (팀장도 예외 없음)

> Private 저장소에서 이 기능이 잠겨 있으면 GitHub Student Developer Pack(GitHub Pro 무료)을 신청하거나, 규칙을 "약속"으로 지키고 리뷰에서 확인한다.

### 1-5. 라벨·이슈 준비
**Issues → Labels**에 다음 라벨을 만든다: `network`, `server`, `client`, `protocol`, `bug`, `docs`
추진계획서 **8장 개발 달력의 한 칸 = 이슈 1개**로 등록한다. (담당자 지정, 마감일은 제목이나 본문에)
예: `#3 TCP 연결·부분 송수신·종료 (11/3, 권정혁)`

---

## 2. 팀원 개발 환경 준비 (각자 1회)

### 2-1. 설치
- **Git for Windows** (https://git-scm.com) — 설치 옵션은 기본값 그대로
- **Visual Studio 2022** — "C++를 사용한 데스크톱 개발" 워크로드

### 2-2. 내 정보 등록 (커밋 작성자 이름)
```bash
git config --global user.name  "권정혁"
git config --global user.email "GitHub에 등록한 이메일"
git config --global core.autocrlf true      # Windows 줄바꿈 자동 처리
git config --global pull.rebase false       # pull은 merge 방식 (초보자에게 안전)
git config --global init.defaultBranch main
```

### 2-3. 저장소 받기 (clone)
```bash
cd "원하는 작업 폴더"
git clone https://github.com/<계정>/TankSurvivors.git
```
`TankSurvivors.sln`을 열고 **Debug | x64**로 빌드(F5)해서 게임이 뜨면 준비 완료.

> **OneDrive 폴더 안에 clone 하지 않는 것을 권장한다.** OneDrive 동기화가 `.git` 폴더 파일을 잠그거나 충돌 사본을 만들어 저장소가 깨질 수 있다. `C:\Dev\TankSurvivors` 같은 일반 폴더를 쓰자.

---

## 3. 브랜치 규칙

### 3-1. 브랜치 종류

| 브랜치 | 용도 | 누가 만드나 | 수명 |
|---|---|---|---|
| `main` | 항상 빌드·실행되는 통합본. 제출본도 여기서 만든다 | 저장소 생성 시 1회 | 프로젝트 끝까지 |
| `feature/이름-기능` | 새 기능 개발 | 각자 | 기능 1개 (보통 1~2일) |
| `fix/이름-내용` | 버그 수정 | 각자 | 수정 1건 |
| `docs/이름-내용` | 문서만 수정 (보고서, DevLog 정리 등) | 각자 | 수정 1건 |

### 3-2. 이름 짓는 법
- 형식: `종류/이니셜-기능` — **영어 소문자 + 하이픈(-)**, 한글·공백 금지
- 이니셜: 권정혁 `jh`, 이재민 `jm`, 신승민 `sm`

| 담당 작업 (개발 달력) | 브랜치 이름 예시 |
|---|---|
| 11/3 권정혁 TCP 연결·부분 송수신·종료 | `feature/jh-tcp-connect` |
| 11/4 신승민 TCP 코덱·큐·제어 통지 | `feature/sm-tcp-codec` |
| 11/5 이재민 세션·로비·3스레드 | `feature/jm-session-lobby` |
| 몬스터가 벽을 통과하는 버그 | `fix/jm-monster-wall-collision` |

### 3-3. 브랜치 원칙
- **브랜치 하나 = 기능 하나 = PR 하나.** 여러 기능을 한 브랜치에 섞지 않는다.
- 브랜치는 짧게 유지한다. 3일 넘게 main에 안 합쳐지면 충돌이 커진다. 기능이 크면 쪼개서 여러 번 PR 한다.
- 다른 사람 브랜치에는 push 하지 않는다. 도와줄 땐 PR에 코멘트로 제안한다.
- PR이 합쳐진 브랜치는 **삭제**한다. (GitHub의 "Delete branch" 버튼)

### 3-4. 솔루션·프로젝트 파일 주의
- `TankSurvivors.sln`, `*.vcxproj`, `*.vcxproj.filters`는 **파일을 추가/삭제할 때마다 바뀌고, 충돌이 가장 자주 나는 파일**이다.
- 솔루션 구조 변경(Client/Server/Shared 분리, 11/2)은 **이재민 한 명이 단독으로** 하고, 합쳐질 때까지 다른 사람은 프로젝트 구조를 건드리지 않는다.
- 새 파일을 추가했다면 그 브랜치는 되도록 빨리 PR 해서 합친다.

---

## 4. 하루 작업 흐름 (매일 반복)

```
[main 최신화] → [브랜치 생성] → [코드 작성] → [빌드 확인] → [commit] → [push] → [PR] → [리뷰·승인] → [merge] → [브랜치 삭제]
```

### ① 작업 시작: main 최신화 후 브랜치 만들기
```bash
git switch main
git pull                                  # 다른 사람이 합친 내용 받기
git switch -c feature/jh-tcp-connect      # 새 브랜치 만들고 이동
```

### ② 작업 중: 자주, 작게 커밋
```bash
git status                     # 무엇이 바뀌었는지 확인
git add Client/Source/TCPNetwork.cpp Client/Source/TCPNetwork.h
git commit -m "[#3] feat: TCP 접속 및 부분 송신 처리"
```
- `git add .` 를 쓸 때는 반드시 먼저 `git status`로 **엉뚱한 파일이 없는지** 본다.

### ③ 작업 중간에 main이 바뀌었을 때 (다른 팀원 PR이 합쳐짐)
```bash
git switch main
git pull
git switch feature/jh-tcp-connect
git merge main                 # main의 최신 내용을 내 브랜치로 가져오기
# 충돌이 나면 7장 참고 → 해결 후 빌드 확인 → commit
```

### ④ 하루 끝: push
```bash
git push -u origin feature/jh-tcp-connect   # 처음 한 번은 -u
git push                                    # 이후에는 이것만
```

### ⑤ 기능 완성: Pull Request
GitHub → **Compare & pull request** → base: `main` ← compare: 내 브랜치 → 6장 양식대로 작성 → 검토자 지정 → **Create pull request**

### ⑥ 합친 뒤 정리
```bash
git switch main
git pull
git branch -d feature/jh-tcp-connect        # 로컬 브랜치 삭제
```

---

## 5. Commit · Push · Pull 규칙

### 5-1. 커밋하기 전 체크리스트 (추진계획서 협업 규칙)
- [ ] **Debug | x64 빌드 성공** (경고는 괜찮지만 에러는 0개)
- [ ] 담당 모듈 단위 시험 통과
- [ ] 통신 관련 수정이면 **클라이언트 2개 실행 확인**
- [ ] `git status`에 `Bin/`, `Intermediate/`, `.vs/`, `*.user`, `*.exe` 가 없음
- [ ] 디버그용 임시 코드(무한 printf, 하드코딩한 IP 등) 제거

### 5-2. 커밋 메시지 형식

```
[#이슈번호] 타입: 무엇을 했는지 한 줄 요약 (50자 이내)

(필요하면 한 줄 띄우고 이유·상세 설명)
```

| 타입 | 언제 | 예시 |
|---|---|---|
| `feat` | 새 기능 | `[#3] feat: TCP 접속 및 부분 송신 처리` |
| `fix` | 버그 수정 | `[#14] fix: 경험치구 동시 획득 시 중복 지급 수정` |
| `refactor` | 동작은 같고 구조만 개선 | `[#2] refactor: MyCallback을 ClientApp으로 분리` |
| `test` | 시험 코드·시험 도구 | `[#10] test: BoundedQueue 용량 초과 시험 추가` |
| `docs` | 문서 | `docs: DevLog 11/5 기록` |
| `chore` | 빌드 설정·폴더 정리 등 | `chore: Server 프로젝트 추가 및 공용 props 분리` |

좋은 커밋 vs 나쁜 커밋

| ❌ 나쁜 예 | ✅ 좋은 예 |
|---|---|
| `수정` | `[#7] fix: UDP 수신 시 세션 토큰 검증 누락 수정` |
| `asdf` | `[#11] feat: 경험치구 획득 반경 판정 추가` |
| 하루치 작업을 커밋 1개로 | 의미 단위(함수 하나, 기능 하나)로 여러 개 |

### 5-3. Pull 규칙
- **작업 시작 전**에 항상 `main`을 pull 한다.
- 남의 PR이 합쳐졌다는 알림을 받으면 4장 ③처럼 내 브랜치에 `main`을 merge 한다.
- pull 하기 전에 내 변경 사항은 **먼저 commit** 해 둔다. (커밋 안 된 변경이 있으면 pull이 거부되거나 꼬인다)

### 5-4. Push 규칙
- **자기 기능 브랜치에만** push 한다. `main`에 직접 push 금지.
- 최소 **하루 1번** (작업 끝날 때) push 한다.
- `git push --force` 는 사용하지 않는다. (다른 사람이 받은 기록이 사라짐)
- 이미 push 한 커밋은 `rebase`, `reset`, `commit --amend`로 고치지 않는다. 고칠 게 있으면 **새 커밋**을 추가한다.

---

## 6. Pull Request(PR)와 코드 리뷰

### 6-1. 검토자 지정 (추진계획서 7장 역할 분담 기준)

| PR 작성자 | 검토자 | 검토자가 중점적으로 볼 것 |
|---|---|---|
| 권정혁 | **신승민** | 소켓 처리, 접속·종료 |
| 이재민 | **권정혁** | 서버 응답, 클라이언트 상태 적용 |
| 신승민 | **이재민** | 큐·보관함, 성장 검증 |

- **메시지 형식(Protocol.h)이나 Channels 인터페이스를 바꾸는 PR**은 세 명 모두 검토자로 지정한다.
- 리뷰 요청을 받으면 **24시간 안에** 승인하거나 코멘트를 남긴다. (달력이 하루 단위라 늦으면 다음 사람이 막힌다)

### 6-2. PR 작성 양식 (복사해서 사용)

```markdown
## 관련 이슈
Closes #3

## 무엇을 했나
- TCP 접속(connect) 및 넌블로킹 송신
- 부분 송신 시 송신 오프셋 유지

## 확인한 것
- [x] Debug|x64 빌드 성공
- [x] 클라이언트 2개 접속·종료 확인
- [ ] (해당 없으면 지우기) 단위 시험

## 검토자에게
- TCPNetwork::Run()의 종료 처리 부분을 특히 봐 주세요.
```

`Closes #3` 이라고 쓰면 PR이 합쳐질 때 이슈 #3이 자동으로 닫힌다.

### 6-3. 검토자 체크리스트 (추진계획서 협업 규칙)
- [ ] 통신 스레드(TCP/UDP)가 **게임 객체를 직접 접근**하지 않는가?
- [ ] 큐·보관함의 **잠금 범위가 짧은가?** 잠금 안에서 다른 큐·게임·소켓 함수를 호출하지 않는가?
- [ ] 프로그램/세션 **종료 전에 스레드 종료를 기다리는가?** (WaitForSingleObject)
- [ ] 브랜치를 받아 직접 **빌드·실행**해 봤는가?

### 6-4. 합치기 (Merge)
- 승인 1개 이상 + 충돌 없음 → **PR 작성자가 직접** "Squash and merge" 클릭
  - Squash: 브랜치의 여러 커밋을 1개로 묶어 main 기록을 깔끔하게 유지
  - 합칠 때 커밋 제목은 `[#3] feat: TCP 연결·부분 송수신·종료 (#PR번호)` 처럼 정리
- 합친 뒤 **Delete branch** 클릭
- 합친 사람은 팀 단톡방에 "main 갱신됨" 한 줄 공유 → 다른 팀원은 4장 ③ 진행

---

## 7. 충돌(Conflict) 해결

두 사람이 같은 파일의 같은 부분을 고치면 merge 시 충돌이 난다. 당황하지 말고:

1. `git status` → **both modified** 로 표시된 파일 확인
2. Visual Studio에서 해당 파일을 열면 **병합 편집기**가 뜬다 (또는 Git 변경 내용 창 → 충돌 파일 더블클릭)
   - 왼쪽: 들어오는 쪽(main), 오른쪽: 내 쪽(현재 브랜치), 아래: 결과
   - 둘 다 필요하면 둘 다 체크, 하나만 필요하면 하나만 체크
3. 텍스트로 직접 고칠 경우 아래 표시를 찾아 정리하고 **표시 줄(<<<, ===, >>>)을 모두 지운다**
   ```
   <<<<<<< HEAD
   내 코드
   =======
   main에서 온 코드
   >>>>>>> main
   ```
4. **빌드해서 확인** → `git add 파일` → `git commit` (메시지는 자동으로 채워짐)

`.vcxproj` / `.filters` 충돌 요령: 대부분 두 사람이 각자 파일을 추가해서 생긴다. `<ClCompile Include=...>` 줄을 **양쪽 다 남기면** 된다.
누구 코드를 남겨야 할지 모르겠으면 **혼자 결정하지 말고 그 코드 담당자에게 물어본다.**

---

## 8. Visual Studio 2022에서 Git 쓰기 (명령어 대신)

| 하고 싶은 것 | Visual Studio 메뉴 |
|---|---|
| 저장소 받기 | 시작 화면 → **리포지토리 복제** |
| 브랜치 만들기/이동 | 오른쪽 아래 상태 표시줄의 **브랜치 이름 클릭** → 새 분기 |
| 변경 내용 보기·커밋 | **보기 → Git 변경 내용** (`Ctrl+0, Ctrl+G`) → 메시지 입력 → **모두 커밋** |
| pull / push | Git 변경 내용 창 위쪽의 **↓(끌어오기) / ↑(푸시)** 버튼 |
| main을 내 브랜치로 merge | **Git → 분기 관리** → `main` 우클릭 → "현재 분기에 병합" |
| 기록 보기 | **Git → 분기 관리** 또는 파일 우클릭 → Git → 기록 보기 |

> VS의 "모두 커밋"은 `git add .` 와 같다. 커밋 전에 목록을 꼭 훑어보자.

---

## 9. 자주 겪는 문제 해결

| 상황 | 해결 |
|---|---|
| main에서 작업하다가 브랜치를 안 만든 걸 깨달음 (아직 커밋 전) | `git switch -c feature/이니셜-기능` → 변경 내용이 그대로 새 브랜치로 따라온다 |
| main에 커밋해 버림 (push 전) | `git branch feature/이니셜-기능` → `git reset --hard origin/main` → `git switch feature/이니셜-기능` |
| 마지막 커밋 메시지를 잘못 씀 (push 전) | `git commit --amend -m "새 메시지"` |
| 마지막 커밋을 취소하고 싶음 (push 전, 코드는 유지) | `git reset --soft HEAD~1` |
| 이미 push 한 커밋을 되돌리고 싶음 | `git revert <커밋ID>` (기록을 지우지 않고 반대 커밋을 추가) |
| `Bin/`이나 `.vs/`를 실수로 커밋함 | `git rm -r --cached Bin` → 커밋 (파일은 PC에 남고 Git에서만 빠짐) |
| pull 했더니 "Please commit your changes or stash them" | 내 변경을 먼저 커밋하거나, 잠깐 치워 두기: `git stash` → `git pull` → `git stash pop` |
| clone 받았는데 빌드 시 `glew32.lib` 를 못 찾음 | 구성이 **x64**인지 확인 (Win32 구성은 없음) |
| 실행 시 `glew32.dll` 없음 / 셰이더·모델 로드 실패 | 빌드를 한 번 더(**다시 빌드**) → `Bin/x64/Debug/`에 리소스가 복사되었는지 확인 |
| 무엇을 해야 할지 모르겠음 | 아무 명령도 치지 말고 `git status` 결과를 팀 단톡방에 공유 |

---

## 10. 자주 쓰는 명령어 모음

```bash
git status                         # 현재 상태 (가장 자주 쓸 것)
git switch main                    # 브랜치 이동
git switch -c feature/jh-기능      # 브랜치 만들고 이동
git branch -a                      # 브랜치 목록 (원격 포함)
git pull                           # 원격 최신 내용 받기
git add 파일                       # 커밋할 파일 담기
git commit -m "[#1] feat: 내용"    # 커밋
git push                           # 올리기
git merge main                     # main 내용을 현재 브랜치로 합치기
git log --oneline --graph -15      # 최근 기록을 그래프로 보기
git diff                           # 아직 add 안 한 변경 내용 보기
git stash / git stash pop          # 변경 내용 잠깐 치워 두기 / 되돌리기
```

---

## 11. 하지 말아야 할 것

- ❌ `main`에 직접 커밋·push
- ❌ `git push --force`, push 한 커밋의 `rebase` / `reset --hard`
- ❌ 빌드가 깨진 상태로 커밋
- ❌ `Bin/`, `Intermediate/`, `.vs/`, `*.user`, `*.exe`, `*.pdb` 커밋
- ❌ `.gitignore`에 `*.obj` 추가 (모델 파일이 빠짐)
- ❌ `External/` 안의 라이브러리 파일 임의 수정·교체 (바꿔야 하면 팀 합의 후 별도 PR)
- ❌ OneDrive / Google Drive 동기화 폴더 안에서 Git 작업
- ❌ 다른 사람 브랜치에 push, 다른 사람 담당 코드 무단 대량 수정

---

## 부록. 인코딩 참고

기존 소스(`Client/Source`)는 **CP949(EUC-KR)** 로 저장되어 있다. Visual Studio(한국어 Windows)에서는 정상으로 보이지만 GitHub 웹 화면에서는 한글 주석이 깨져 보인다. 코드 동작에는 영향이 없다.
나중에 팀이 합의하면 전체 소스를 **UTF-8(BOM 포함)** 으로 한 번에 변환하는 별도 PR을 만든다. 변환 PR은 모든 파일을 건드리므로 **다른 작업 브랜치가 모두 합쳐진 직후**에 진행해야 충돌이 없다.
