# Tank Survivors

네트워크게임프로그래밍 2026-2 텀프로젝트 — 컴퓨터그래픽스 기말 프로젝트(C++ / OpenGL 탱크 게임)에 소켓 기반 2~3인 협동 플레이를 추가한다.

팀: 권정혁(팀장) · 이재민 · 신승민

## 빌드 방법

1. Visual Studio 2022 설치 시 **"C++를 사용한 데스크톱 개발"** 워크로드를 선택한다. (MSVC v143, Windows 10/11 SDK 포함)
2. `TankSurvivors.sln`을 연다.
3. 상단 구성을 **Debug | x64** 로 선택한다. (x86/Win32 구성은 없음)
4. `Ctrl+Shift+B`로 빌드, `F5`로 실행한다.

추가 설치나 경로 설정은 필요 없다. OpenGL 관련 헤더·라이브러리·DLL이 모두 `External/` 안에 있고, 프로젝트가 저장소 기준 상대 경로로 연결되어 있어 어느 PC에 clone해도 그대로 빌드된다.

## 폴더 구조

```
TankSurvivors/
├─ TankSurvivors.sln
├─ Client/                    클라이언트 프로젝트 (현재는 기존 게임 코드 그대로)
│  ├─ Client.vcxproj
│  ├─ Source/                 *.cpp, *.h
│  └─ Assets/
│     ├─ Models/              *.obj  ← 3D 모델 파일 (컴파일 산출물 아님!)
│     ├─ Shaders/             *.glsl
│     └─ Textures/            *.bmp
├─ External/                  외부 라이브러리 (직접 수정하지 않음)
│  ├─ include/gl/             GLEW, freeglut, GLM(1.0.0) 헤더
│  ├─ lib/x64/                glew32.lib, freeglut.lib
│  └─ bin/x64/                glew32.dll, freeglut.dll
├─ Docs/
│  ├─ Git_협업_가이드.md
│  └─ DevLog.md               개발 일지
├─ Bin/                       (빌드 시 생성, Git 제외) 실행 파일 + 복사된 리소스
└─ Intermediate/              (빌드 시 생성, Git 제외) 중간 파일
```

## 프로젝트 설정 요약 (Client.vcxproj)

| 항목 | 값 |
|---|---|
| 포함 디렉터리 | `Client/Source`, `External/include` → 코드의 `#include <gl/glew.h>`, `<gl/glm/glm.hpp>` 그대로 동작 |
| 라이브러리 디렉터리 | `External/lib/x64` |
| 추가 종속성 | `glew32.lib; freeglut.lib; opengl32.lib; glu32.lib` |
| 출력 폴더 | `Bin/x64/Debug` 또는 `Bin/x64/Release` (`TankSurvivorsClient.exe`) |
| 빌드 후 작업 | `Client/Assets/**` 와 `External/bin/x64/*.dll` 을 출력 폴더로 복사 |
| 디버깅 작업 디렉터리 | 출력 폴더 (코드가 `"vertex.glsl"`처럼 파일 이름만으로 리소스를 읽기 때문) |

새 모델·셰이더·텍스처는 `Client/Assets/` 아래 알맞은 폴더에 넣기만 하면 빌드 때 자동으로 실행 폴더에 복사된다.

## 현재 상태

- 기존 코드(cg_final_project)를 **변경 없이** 가져온 상태다. 네트워크 기능은 아직 없다.
- 기존 코드의 형 변환 경고(C4244, C4267 등)는 그대로 남아 있다.
- 기존 소스 파일은 CP949(EUC-KR) 인코딩이라 GitHub 웹에서 한글 주석이 깨져 보일 수 있다. Visual Studio에서는 정상으로 보인다.
- 솔루션 분리(Client / Server / Shared)는 개발 달력 11/2 작업으로 진행한다.

## 협업

Git 사용 규칙은 [Docs/Git_협업_가이드.md](Docs/Git_협업_가이드.md)를 따른다.
