# DevLog — Tank Survivors 개발 일지

> 추진계획서 협업 규칙: 그날 한 일과 검증 결과를 이 파일에 기록한다.
> 최신 날짜가 위로 오게 작성한다. 같은 날 여러 명이 쓰면 각자 이름 블록을 추가한다.

## 작성 양식 (복사해서 사용)

```
## YYYY-MM-DD (요일)
### 이름
- 작업: 무엇을 했는지 (관련 이슈 #번호)
- 브랜치 / PR: feature/이름-기능, PR #번호
- 검증: Debug 빌드 O/X, 모듈 단위 시험 결과, 2클라이언트 실행 확인 O/X
- 문제·메모: 막힌 점, 다음에 할 일
```

---

## 2026-10-29 (목)
### 권정혁
- 작업: TankSurvivors 저장소 초기 구성. 컴퓨터그래픽스 기말 프로젝트(cg_final_project) 코드를 그대로 가져옴
- 구성: Client 프로젝트, External(GLEW·freeglut·GLM) 상대 경로 연결, 빌드 후 리소스 자동 복사
- 검증: (Visual Studio 2022에서 Debug|x64 빌드·실행 확인 후 기록)
- 메모: 게임 로직은 변경하지 않음. 솔루션 분리(Client/Server/Shared)는 11/2 이재민 담당

## 2026-10-31 (토)
### 권정혁
- 작업: 통신 인터페이스·소켓 골격 (#이슈번호)
  - 솔루션 분리: Shared(정적 라이브러리) / Server(콘솔) / Client 참조 연결
  - Shared/Net: NetCommon(winsock2 include 순서), WinsockContext(WSAStartup·WSACleanup RAII),
    NetError(오류 코드 해석·한 줄 로그, 교재 err_quit/err_display 호환)
  - 교재 TCPServer 기반 서버 → TCP 스레드로 분리, 메인 30Hz 루프
  - TCP 스레드를 교재 Select 모델로 변경 (넌블로킹, 다중 클라이언트, select 10ms 제한)
  - StopSignal(CRITICAL_SECTION 래퍼)과 서버 종료 순서 (종료 신호 → WaitForSingleObject → 핸들 정리)
  - 통신 인터페이스: NetEvent·NetSendRequest·NetQueue(용량 제한 큐), TCP 스레드 ↔ 메인 큐 연결
  - 메인은 clientId 로만 클라이언트를 구분, 수신은 메인에 전달만 하고 송신은 메인 요청으로 처리
- 브랜치 / PR: feature/jh-network-skeleton, PR #3 (main merge 완료)
- 검증: Debug 빌드 O, telnet 2개 접속·에코 O, [b] 전체 공지·[k] 강퇴·[q] 종료 O
- 메모: 메시지 경계(부분 수신)·클라 통신은 11/3 작업으로 넘김

## 2026-11-02 (월)
### 이재민
- 작업: 서버 메인 루프 분리 및 ServerWorld 클래스 골격 추가
  - main()에서 처리하던 TCP 스레드 시작, 콘솔 입력, 네트워크 이벤트 처리를 GameServer::Run()으로 이동
  - GameServer가 ServerWorld를 멤버로 소유하도록 구성하고, 게임 시작(StartGame)·플레이어 제거(RemovePlayer)·틱 갱신(Tick)·초기화(Reset) 메서드 골격 추가
  - 서버 로그 태그를 Main에서 GameServer로 변경
- 브랜치 / PR: feature/jm-server-loop, PR #4
- 검증: Debug | x64 빌드 O, q 입력 후 TCP 스레드 종료 O
- 메모: ServerWorld의 메서드별 게임 로직은 후속 작업에서 구현 예정

## 2026-11-03 (화)
### 권정혁
- 작업: TCP 연결·부분 송수신·종료 (#이슈번호)
  - 클라 TCP 스레드(connect, select 10ms, TCP_NODELAY), ClientNet(Start/Stop/ProcessNetwork)
  - TCP 프레임 [u16 size][u16 type] + RecvBuffer 로 부분 수신·메시지 경계 처리 (서버·클라 공통)
  - 클라 부분 송신(sendbuf/sendbytes), 정상 종료(LEAVE·SHUTDOWN, shutdown SD_SEND, 제한 시간)
- 브랜치 / PR: feature/jh-tcp-connect, PR #번호
- 검증: Debug 빌드 O, 2클라이언트 O, 쪼갠 프레임·붙은 프레임 O, 클라/서버 정상·강제 종료 O
- 메모: 랜선 끊김 같은 무응답 끊김은 PING/PONG(세션 단계)에서 처리 예정

## 2026-11-03 (화)
### 이재민
- 작업: Session·SessionManager 추가 및 클라이언트 세션 접속·종료 처리
  - GameServer가 TCP 접속 이벤트를 받으면 clientId로 세션을 등록하고 Connected 상태로 관리
  - 서버 콘솔에 [s] 명령을 추가해 등록된 세션 수와 클라이언트별 상태를 조회
  - TCP 연결 종료 시 세션을 Closing으로 전환하고, 필요한 채널의 정리가 끝나면 세션 목록에서 삭제
- 브랜치 / PR: feature/jm-session-architecture (접속·종료 처리 커밋 ea4c564)
- 검증: 클라이언트 접속 후 [s] 명령으로 해당 clientId의 세션이 Connected 상태로 등록된 것 확인
- 메모: HELLO의 버전·이름·참가 인원 검증과 승인 후 Lobby 전환은 후속 작업

## 2026-11-04 (수)
### 이재민
- 작업: `msg_Hello` 수신 및 클라이언트 세션의 로비 입장 처리
  - Shared의 메시지 타입 이름을 `msg_EnterLobby`에서 `msg_Hello`로 변경하고 클라이언트 송신과 서버 수신에 반영
  - TCP 스레드가 기존 4바이트 프레임 헤더에서 메시지 타입을 읽고 원본 본문을 `recvQueue`로 전달. `GameServer`는 `msg_Hello` 본문이 16바이트인지 확인한 뒤 닉네임을 추출
  - `SessionManager::HandleHello()`에서 `clientId`로 세션을 조회하고, `Connected` 상태이며 닉네임이 비어 있지 않으면 이름을 저장한 뒤 `Lobby`로 전환
  - 클라이언트 게임 창에서 `t`를 누르면 테스트 닉네임 `Player1`을 전송하도록 추가
  - `TestLib`의 `Release | x64` 구성에 C++17 표준과 Shared 헤더 포함 경로 설정
- 브랜치 / PR: `feature/jm-session-architecture` (PR #8)
- 검증: 솔루션 `Release | x64` 빌드 성공. Release 실행 파일로 클라이언트 접속 후 서버 콘솔의 `s`로 `Connected` 상태를 확인하고, 클라이언트 게임 창에서 `t`를 누른 뒤 같은 `clientId`가 `Lobby`로 전환되는 것 확인
- 메모: 현재 Shared의 `TcpCodec`은 `msg_Hello`를 지원하지 않아 `GameServer`가 닉네임을 직접 읽는다. 후속 작업에서 송수신 헤더 형식을 맞추고 닉네임 파싱을 공용 디코더로 옮길 예정. 버전·참가 인원 검증과 플레이어 ID·토큰 발급 및 승인 응답도 후속 작업으로 남김

## 2026-11-05 (목)
### 이재민
- 작업 — HELLO 코덱 연결·검증 확장 및 플레이어 ID·토큰 발급
  - 클라이언트가 메시지 객체를 TcpCodecEncode()로 인코딩하고, BuildTcpFrame()으로 헤더를 붙여 전송하도록 변경
  - 인코더가 호출자의 출력 버퍼를 사용하도록 수정하고, 클라이언트 닉네임 길이 제한·널 종료 처리 추가
  - 서버에서 HELLO를 TcpCodecTryDecode()로 복원하고, 디코딩 결과를 unique_ptr로 관리하며 실패 처리 추가
  - HELLO 본문을 닉네임 16바이트 + 버전 1바이트로 확장하고 서버에서 본문 길이 검사
  - HandleHello()에서 기존 세션 상태·빈 닉네임 검사에 버전·참가 인원 검증 추가. Lobby·InGame 참가자가 이미 3명이면 거절
  - 승인 시 플레이어 ID를 순차 발급하고 BCryptGenRandom()으로 64비트 토큰을 생성한 뒤, 세션에 저장하고 Lobby로 전환
  - 거절 시 해당 세션을 Closing으로 전환하고, 임시로 MSG_SHUTDOWN 전송 후 해당 연결만 종료하도록 요청
  - 서버 [s] 로그에 clientId·playerName·playerId·token·상태 출력
- 브랜치 / PR — `feature/jm-session-lobby`, PR 보류
- 검증 — 인코더 연결 후 서버에 Player1 전달 확인. 디코더 연결 및 이후 변경의 빌드·실행 결과는 추가 기록 필요
- 문제·메모
  - 디코더의 고정 512바이트 읽기·내부 객체 누수 수정 필요
  - 임시 SHUTDOWN 응답을 ERROR로 교체하고, WELCOME으로 ID·토큰 전달 예정
  - READY·로비 상태 메시지 구현 및 퇴장·종료 메시지 규약 통일은 후속 작업

  ## 2026-11-06 (금)
### 권정혁
- 작업: UDP 연결(UDP_BIND·토큰)·서버/클라 3스레드 시작·종료·입력 송신
  - UDP 패킷 형식 `[u16 type][u16 payloadLen][u32 seq][u64 token][payload]` 추가 (`Shared/Net/UdpPacket`)
    - 헤더 16바이트 고정, payloadLen 은 받은 크기와 비교하는 검증용 (UDP 는 데이터그램이라 자르기 불필요)
    - 64비트 token 은 htonl 2회(상위 32비트 먼저)로 변환하는 PutU64/GetU64 사용
  - `UdpEvent`·`UdpSendRequest`·`UdpChannel` 추가 (TCP 와 같은 큐 구조, clientId 대신 송신자 주소 전달)
  - 서버 UDP 스레드 (`Server/UdpThread`): 교재 UDPServer 기반 bind(9000) + 넌블로킹 select 10ms, recvfrom 최대 64개씩, sendto 즉시 송신
  - 클라 UDP 스레드 (`Client/ClientUdpThread`): 교재 UDPClient 기반, bind(포트 0), 서버가 아닌 송신자 패킷 버림
  - 공통: SIO_UDP_CONNRESET 끄기 (상대 포트가 닫혔을 때 recvfrom 이 WSAECONNRESET 으로 실패하는 윈도우 동작 방지)
  - 3스레드 시작·종료 정리 (서버 `StartNetThreads`/`BeginShutdown`/`StopNetThreads`, 클라 `StartNetwork`/`StopNetwork`)
    - 시작: UDP → TCP 순서 (토큰을 받자마자 BIND 할 수 있도록), 중간 실패 시 먼저 켠 스레드 정리
    - 종료: 두 채널에 신호를 먼저 준 뒤 각각 WaitForSingleObject → CloseHandle
    - 서버 메인 루프가 두 채널을 모두 확인, 통신 스레드 하나가 멈추면 SHUTDOWN 안내 후 전체 종료
  - WELCOME / UDP_BIND / UDP_BIND_ACK 추가 (`Protocol.h` enum 끝 22~24, 본문은 `Shared/Net/NetControl`)
    - 서버: HELLO 승인 직후 WELCOME(playerId·token, 12바이트)을 TCP 로 송신
    - 클라: WELCOME 수신 후 UDP_BIND(헤더 token + 본문 playerId)를 ACK 올 때까지 200ms 마다 재전송 (최대 25회)
    - 서버: `SessionManager::OnUdpBound` 구현 (token·playerId 일치, Lobby/InGame 만) → recvfrom 주소를 세션에 저장 → TCP 로 ACK
    - BIND 이후 UDP 패킷은 `TryGetClientByUdp`(token + IP·포트 일치)를 통과한 것만 처리
  - INPUT 송신: 클라가 키 상태 1바이트(W·S·A·D·점프 비트)를 약 30Hz 로 UDP 송신 (바뀌지 않아도 반복 송신)
    - 서버: `OnInput` 에서 seq 가 이전보다 클 때만 최신 입력으로 저장 (늦게 온·중복 패킷 버림), `TryGetInput` 으로 조회
    - 키 콜백에서 `SetNetInput` 호출, 점프 키를 뗄 때(KeyboardUp ' ')도 상태 반영하도록 추가
  - `NET_DISCONNECTED` 에서 UDP 정리 완료도 통지 (BIND 한 세션이 Closing 에 남아 삭제되지 않던 문제)
- 브랜치 / PR: feature/jh-udp-connect, PR #번호 (커밋 a755853 ~ 4c7659d)
- 검증:
  - Debug 빌드 O
  - 서버 실행 시 UDP → TCP 순서로 스레드 시작 로그 확인
  - BIND 전 UDP 패킷은 "등록되지 않은 송신자"로 버려짐 확인
  - t(HELLO) → WELCOME → UDP_BIND 확인 → UDP_BIND_ACK 수신 확인
  - INPUT: 2번째 클라(clientId=2) seq 가 1씩 증가, 키 상태 변화가 서버에 그대로 반영 ([W----] → [W-A--] → [W---J] 등)
- 메모:
  - Protocol.h 에 msg_Welcome·msg_UdpBind·msg_UdpBindAck 를 enum 끝에 추가함 (신승민 확인 필요)
  - WELCOME·UDP_BIND·INPUT 본문은 임시로 NetControl 에 둠 → TcpCodec/UdpCodec 으로 옮길지 상의 필요
  - INPUT 실제 형식은 UDP 헤더 seq + 키 비트 1바이트 (MsgUserInput 의 bool 5개와 다름)
  - 이재민 파일 수정: OnUdpBound 시그니처 변경·구현, TryGetClientByUdp·OnInput·TryGetInput 추가, HELLO 승인 시 WELCOME 송신
  - 11/10 서버 이동은 TryGetInput 으로 입력을 읽고, 점프는 비트가 0→1 로 바뀔 때만 처리
  - MSG_TEST_TEXT·MSG_LEAVE·MSG_SHUTDOWN(1~3) 임시 상수와 Protocol.h 번호 통일은 남아 있음
  - 서버 → 클라 UDP(POSE) 송신은 11/9 작업

## 2026-11-09 (월)
### 이재민
- 작업: READY 처리 및 BASELINE을 통한 게임 초기 상태 전달
  - 클라이언트(Client)
    - `r` 키를 누르면 `ready = 1`인 `msg_Ready`를 TCP로 보내는 테스트 코드 추가
    - `InitMap(seed)`의 난수 호출 순서와 높이 계산을 서버의 `Terrain::Generate(seed)`와 맞춤
    - `ProcessNetwork()`에서 `msg_Baseline`의 본문 길이와 인원수를 검사하고, 디코딩한 맵 시드로 지형을 생성하도록 연결
    - 클라이언트 시작 시 로컬 시드로 맵을 생성하던 호출 제거
  - 서버(Server)
    - `msg_Ready`를 받아 세션의 준비·취소 상태를 갱신. 준비 요청은 UDP 바인딩을 완료한 로비 참가자에게만 허용
    - `AllReady()`에서 로비 참가자가 2~3명이고 전원이 준비·UDP 바인딩을 완료했는지 확인. `BeginBaseline()`에서 이번 판 참가자와 `baselineId`를 확정하고 참가자별 ACK 상태를 초기화
    - HELLO·READY 처리와 초기 상태 전송 준비를 별도 함수로 분리하고, 서버 콘솔 `s` 로그에 준비 상태 추가
    - `ServerWorld::PrepareRound()`에서 시드로 지형을 생성하고, 참가자별 시작 위치·방향·체력을 설정
    - `TryBeginBaseline()`에서 초기 상태를 한 번 인코딩하고, 같은 TCP 프레임을 참가자 전원의 송신 요청으로 등록
    - `Session.cpp`를 Server의 Source 폴더로 옮기고 프로젝트 참조 경로 수정
  - 공용(Shared)
    - `msg_Ready`와 `MsgReady` 추가. 본문은 1바이트이며, `0`은 준비 취소, `1`은 준비 완료로 정의하고 인코딩·디코딩에서 값 검증
    - `msg_Baseline`과 `MsgBaseline` 추가. `baselineId`·맵 시드·인원수와 참가자별 ID·좌표·방향·체력을 담는 인코더·디코더 구현
    - BASELINE 본문은 공통 정보 9바이트와 플레이어별 24바이트로 구성. 좌표는 `pos[3]`에 보관하고, 다중 바이트 필드는 네트워크 바이트 순서로 변환
- 브랜치 / PR: `feature/jm-session-ready-sync`, PR #13
  - 클라이언트 관련 커밋: `65a5ed1`, `aca0c55`, `9615093`, `afb9949`
- 검증: 서버와 클라이언트의 지형 생성 로직이 일치하는지 소스에서 확인. READY 테스트는 클라이언트 `r`과 서버 `s` 로그로 확인 가능.
- 문제·메모:
  - 클라이언트에서 BASELINE의 플레이어 초기 위치·회전·HP를 적용하는 작업이 남아 있음
  - 클라이언트가 초기 상태 적용 후 `BASELINE_ACK`를 보내고, 서버가 참가자 전원의 ACK를 확인한 뒤 `InGame`으로 전환하도록 연결할 예정
  - 공용 디코더는 실제 본문 길이를 받지 않으므로, 호출부에서 READY는 1바이트, BASELINE은 `9 + 24 × 참가자 수`인지 확인
  - SHUTDOWN 삭제와 대체 메시지 구현 필요
  - Terrain 을 Shared 에서 공유하지 않고 클라, 서버 둘 다 갖는 구조로 계획서 변경 필요
  - switch-case 분기 시작 시 new 로 메모리 누수 가능성있는지 확인 필요

## 2026-11-10 (화)
### 권정혁
- 작업: 3인 연결·입력 전달·POSE 송수신 경로
  - 공용(Shared)
    - POSE 본문 형식 추가 (`NetControl`): `[u32 serverTick][u8 count]` + 플레이어별 `[u32 playerId][f32 x·y·z][f32 yaw][u32 lastInputSeq]` 24바이트
    - float 는 비트를 u32 로 옮긴 뒤 htonl 로 변환 (PutF32/GetF32), 디코딩 시 `5 + 24 × count` 길이 검증
    - `NetCommon.h` 에 `#pragma comment(lib, "ws2_32.lib")` 추가 (TestLib 의 htonl/ntohl 링크 오류 수정)
  - 서버(Server)
    - `SessionManager::GetRoundUdpTargets()`: 이번 판 참가자 중 UDP_BIND 완료·Closing 아닌 세션의 주소·token·최신 입력 목록
    - `ServerWorld::PlayerState` 에 `inputBits`·`lastInputSeq` 추가, `SetInput()` 추가
    - `UpdateGame(dt)`: 매 틱 ① 참가자 목록 ② 세션 입력 → 월드 전달 ③ `m_world.Tick(dt)` 자리 ④ `BroadcastPose()`
    - `BroadcastPose()`: POSE 본문을 한 번 인코딩하고 받는 사람마다 UDP 헤더(token)만 바꿔 송신 (msg_PlayerState), 1초에 한 번 로그
  - 클라이언트(Client)
    - `ClientWorld` 뼈대 추가: `SetLocalPlayerId`·`OnBaseline`·`OnPoseSnapshot`·`Update`(빈 함수)·`Clear`·`LogPlayers`
      - 플레이어별 `prev`/`latest` POSE 보관 (11/12 보간용), BASELINE 전에 온 POSE·과거 serverTick 무시
      - 인스턴스는 게임 쪽(`MyExtern` 의 `gClientWorld`)이 소유, ClientNet 은 `BindClientWorld` 로 포인터만 받음
    - `ClientNet`: POSE 수신 시 token·seq 검사 → `DecodePose` → 프레임당 가장 새 것 1개만 `OnPoseSnapshot` 으로 전달 (보관함 자리)
    - WELCOME·BASELINE·연결 끊김을 ClientWorld 에 전달, 11/6 UDP 임시 수신 로그 제거
    - `p` 키: ClientWorld 상태 출력 (시험용)
- 브랜치 / PR: `feature/jh-pose-path`, PR #번호 (커밋 c554317 ~ 6ffcd72)
- 검증:
  - Debug 빌드 O (Server·Client·Shared·TestLib)
  - 클라 3개 동시 접속: playerId 1·2·3 WELCOME, UDP_BIND_ACK 확인
  - (직접 확인한 항목 추가: READY 후 BASELINE·POSE 로그, p 키로 3명 위치·inputSeq 증가 등)
- 문제·메모:
  - POSE 위치는 서버 `Tick` 이 비어 있어 시작 위치 그대로 (11/10 이재민 이동 판정 후 변화)
  - 판 종료 처리(`ReturnToLobby`) 없음 → 서버당 한 판만 시작 가능 (모두 나가도 `m_roundClientIds` 유지)
  - 도중 퇴장한 플레이어가 월드에 남음 (`ServerWorld::RemovePlayer` 미구현) → 다른 화면에서 멈춘 채 보임
  - InGame 전환(BASELINE_ACK) 후에는 POSE 대상 조건을 `GetRoundUdpTargets()` 한 곳에서 InGame 으로 변경
  - 최신값 보관함(11/7 신승민)은 ClientNet 디코딩과 `ClientWorld::OnPoseSnapshot` 사이에 들어가면 됨 (넘길 형태 `PoseSnapshot`)
  - `Protocol.h` 의 `MsgPlayerDisp`(1명 단위)와 지금 POSE 형식(`PoseEntry` 묶음)이 다름 → 코덱 정리 때 통합, 포탑 회전(`m_TurretRot`)은 11/13 에 추가
  - 송신 주기가 계획서(입력 20Hz·위치 10Hz)와 다름 (현재 30Hz·30Hz) → LAN 시험 후 결정
  - ClientApp·InputController 분리는 11/12 시작 시 "옮기기만 하는 PR" 로 진행 예정

## 2026-11-10 (화)
### 권정혁
- 작업: 구조 리팩토링 (계획서 구조로 맞추기, **동작 변화 없음**)
  - 한 줄 요약: 흩어져 있던 클라 코드를 `ClientApp` 중심으로 묶고, 통신 스레드·직렬화 코드를 클래스로 정리. 게임 규칙·프로토콜 번호·코덱 내부는 건드리지 않음
  - 바뀐 구조 한눈에 보기

    | 구분 | 전 | 후 |
    |---|---|---|
    | 클라 전체 흐름 | `main.cpp` + `MyCallback.cpp` 전역 함수 | `ClientApp` 클래스 (`Init` → `Run`, 씬별 함수) |
    | 키 → 서버 입력 | `ClientNet` 의 `SetNetInput()` | `InputController` (`OnKeyDown`/`OnKeyUp` → `BuildInput()`) |
    | 클라 통신 | `ClientNet.cpp` 전역 함수·`g_*` 전역 변수 | `ClientNet` 클래스 (`Start`/`Stop`/`Process`/`SendFrame`/`SendUdp`) |
    | ClientWorld 소유 | `MyExtern` 의 전역 `gClientWorld` | `ClientApp` 멤버 |
    | 통신 스레드 본문 | 스레드 함수 안에 전역 변수 + 긴 루프 | `TcpNetwork`·`UdpNetwork`·`ClientTcpNetwork`·`ClientUdpNetwork` 클래스의 `Run()` |
    | 바이트 읽고 쓰기 | 파일마다 `PutU32`·`GetU64` 같은 함수를 따로 둠 | 공용 `ByteWriter`/`ByteReader` 하나로 통일 |
    | POSE 구조체 | `PoseEntry`(Shared)·`PoseSnapshot`(ClientWorld) 따로 | `Game/GameTypes.h` 의 `PlayerPose`·`PoseSnapshot` 하나 |

  - 공용(Shared)
    - `Net/ByteStream.h/.cpp` 추가: `ByteWriter`(`WriteU8/U16/U32/U64/F32/Bytes`), `ByteReader`(`ReadXxx`, `Remaining`)
      - 네트워크 바이트 순서 변환을 안에서 처리. 버퍼를 넘치거나 모자라면 `Ok()` 가 false 가 되고 이후 읽기·쓰기는 무시됨 → 호출부는 마지막에 `Ok()` 한 번만 확인
      - `NetControl`(POSE·INPUT·BIND), `UdpPacket`(UDP 헤더), `TcpFrame`(TCP 헤더)이 이걸 사용. **바이트 형식은 그대로**
    - `Game/GameTypes.h` 추가: `InputBit`(NetControl 에서 옮김), `PlayerPose`, `PoseSnapshot`, `GAME_MAX_PLAYERS = 3`
    - `EncodePose(const PoseSnapshot&, ...)` / `DecodePose(..., PoseSnapshot&)` 로 시그니처 변경. 디코딩 실패 시 출력값을 건드리지 않음
    - `NetInterface.h` 에 `NetChannels`(tcp + udp 채널 묶음, 계획서의 ServerChannels/ClientChannels 역할) 추가
  - 서버(Server)
    - `TcpThread`·`UdpThread` 를 `TcpNetwork`·`UdpNetwork` 클래스로 정리 (계획서 5장: 스레드 함수 안에서 지역 객체를 만들고 `Run()`)
      - 교재 루프 본문(select·accept·recv·send)은 그대로, 전역 변수만 멤버로 옮김. 외부 이름(`TcpThreadProc`, `UdpThreadProc`)은 그대로
    - `GameServer`: 채널을 `NetChannels m_channels` 로 묶음, `StartNetThreads`/`StopNetThreads` → `StartThreads`/`StopThreads`
    - `BroadcastPose()` 는 `PoseSnapshot` 을 채워 `EncodePose` 에 넘기도록 바뀜 (보내는 내용 동일)
  - 클라이언트(Client)
    - `ClientApp.h/.cpp` 추가, `MyCallback.h/.cpp` 삭제
      - 기존 `main` 의 창·GLEW·셰이더·게임 초기화 → `ClientApp::Init()`
      - 그리기: `DrawTitle`/`DrawFailure`/`DrawClear`/`DrawPlay`
      - 키: `KeyTitle`/`KeyResult`(실패·클리어 공통)/`KeyPlayDown`/`KeyPlayUp`, 시험 키 t·r·p 는 `HandleTestKeys` 로 분리
      - 매 프레임: `Timer()` → `m_net.Process(m_input.BuildInput())` → 플레이 중이면 `UpdatePlay()`(기존 Timer 본문)
      - GLUT 콜백은 일반 함수만 받으므로 static 함수(`OnDisplay` 등)가 객체의 멤버 함수를 대신 호출
    - `InputController.h/.cpp` 추가: w·s·a·d·space → `INPUT_*` 비트. 게임 객체(`myTank`)는 건드리지 않음
    - `ClientNet` 클래스화: `Process()` 안을 `ProcessTcpEvents` → `ProcessUdpPackets` → `UpdateUdpBind` → `SendInput` 4단계로 나눔
    - `ClientWorld` 함수 이름을 계획서와 맞춤: `OnBaseline` → `ApplyInitialState`, `OnPoseSnapshot` → `ApplyPose`, `Update` → `Interpolate`
    - `main.cpp` 는 `int main` 으로 바꾸고 Winsock 초기화 → `ClientApp` `Init` → `Run` 만 남김
  - 저장소 정리
    - `.gitignore` 에 `/x64/`, `/TestLib/x64/`, `/_local/` 추가. Claude 산출물·분석 메모는 `_local/` 에 두고 올리지 않음
    - TestLib Release|x64 에 IntDir·OutDir 지정 → 빌드 산출물(`TestLib/x64/Release/main.obj`)이 더 이상 변경 파일로 잡히지 않음
- 브랜치 / PR: `refactor/jh-structure`, PR #번호 (커밋 단계 0~4)
- 검증:
  - Debug 빌드 O (Server·Client·Shared·TestLib)
  - 리팩토링 전후 동작 비교: 클라 3개 접속 → t(HELLO) → r(READY) → BASELINE·POSE 로그, p 키 출력 동일
  - 타이틀 → 플레이 → 실패/클리어 화면 전환, q 종료 동일
  - (직접 확인한 항목 추가)
- 팀원이 알아 둘 것 (내 작업에 영향 있는 부분):
  - **클라 키·화면 코드를 고칠 때**: `MyCallback.cpp` 대신 `ClientApp.cpp` 의 씬별 함수에 추가. 서버로 보낼 새 입력 키는 `InputController::KeyToBit` 에 한 줄 추가
  - **클라에서 서버로 메시지를 보낼 때**: `SendFrameToServer(...)` 대신 `ClientApp` 안에서 `m_net.SendFrame(type, &msg)`
  - **ClientWorld 를 쓸 때**: 전역 `gClientWorld` 가 없어짐 → `ClientApp` 의 `m_world` 사용
  - **바이트를 직접 읽고 쓸 때**: 새 메시지의 인코딩·디코딩은 `ByteWriter`/`ByteReader` 사용 권장 (htonl·memcpy 를 직접 쓰지 않아도 됨)
  - 바뀌지 않은 것: `Protocol.h` 번호, `TcpCodec` 내부, `ServerWorld`·`SessionManager`·게임 로직, `MyExtern` 의 게임 전역(`myTank` 등)
- 문제·메모:
  - 11/10 위 기록의 "ClientApp·InputController 분리는 11/12 예정" 항목은 이번 리팩토링으로 완료
  - `ServerWorld::SetInput` 은 이재민 담당 코드라 이름을 그대로 둠 → 계획서 이름으로 맞출지 상의 필요
  - `MyExtern` 의 게임 전역(`myTank`·`myMonsters` 등)은 아직 전역. 서버 판정이 들어온 뒤 ClientWorld 로 옮길지 결정
  - `currentScene`·`gameStartTime` 전역은 `MyUtils` 가 사용해서 그대로 두고 정의 위치만 `ClientApp.cpp` 로 옮김
  - `ClientWorld::Interpolate` 는 아직 호출하지 않음 → 11/12 보간 작업 때 `ClientApp::UpdatePlay` 에서 호출

## 2026-11-12 (목)
### 이재민
- 작업: BASELINE_ACK 기반 게임 시작 및 서버 탱크 이동·점프 처리
  - 클라이언트(Client)
    - BASELINE을 받으면 서버 시드로 맵을 생성하고, 참가자 초기 상태를 `ClientWorld`에 저장한 뒤 `baselineId`를 담은 `msg_BaselineAck`를 TCP로 전송
    - 전역 `currentScene`을 `ClientApp::m_currentScene`으로 옮기고, 화면 상태를 `SceneState`로 관리
    - `msg_Gamestatechange`의 본문 길이를 검사하고 디코딩한 뒤, `state_gamestart`를 받으면 `ClientApp`에 등록된 게임 시작 콜백 호출
    - 서버 시작 신호와 타이틀의 스페이스 입력이 공통 `StartPlay()`를 사용하도록 정리. 게임 상태와 시작 시간을 초기화하고 `Play`로 전환
  - 서버(Server)
    - `BASELINE_ACK`의 본문 길이와 `baselineId`를 검사하고, 이번 라운드 참가자 전원의 ACK를 받으면 `Lobby`에서 `InGame`으로 전환한 뒤 `msg_Gamestatechange` 전송
    - UDP 입력 수신 시 세션의 토큰·주소와 `InGame` 상태를 확인하고, `playerId`로 해당 `Tank`에 전달. 최신 입력과 순번은 `Tank`에 저장하고 중복되거나 늦게 도착한 입력은 거절
    - `ServerWorld::Tick()`에서 `MovementSystem`을 호출해 W/S 가속·감속과 A/D 회전을 계산하고, 갱신한 위치·회전을 POSE에 반영
    - 탱크 네 모서리의 지형 높이와 맵 경계를 검사해 X·Z 이동을 제한하고, 이동한 위치의 지면 높이를 기준으로 중력·낙하·착지 처리
    - UDP `INPUT_JUMP`가 새로 눌렸을 때 접지 상태를 확인해 상승 속도를 부여. 키를 계속 누르고 있어도 착지 직후 다시 점프하지 않도록 처리
    - 틱마다 탱크별 좌표를 출력하는 테스트 로그를 추가해 확인한 뒤 제거
  - 공용(Shared)
    - `Protocol.h`에 클라이언트 → 서버 메시지인 `msg_BaselineAck`와 `MsgBaselineAck` 추가
    - 적용을 완료한 초기 상태의 ID를 `std::uint32_t m_baselineId`로 정의하고, 본문을 4바이트로 구성
    - `TcpCodecEncode()`에서 `htonl()`로 ID를 기록하고, `TcpCodecTryDecode()`에서 `ntohl()`로 복원
- 브랜치 / PR: `feature/jm-session-gamestart` (공용 ACK `185e2d9`, 서버 입력·이동 `1796c75`, `085b067`, `4f4034e`)
- 검증:
  - 클라이언트: 기존 기록에서 Debug·Release x64 빌드 성공 확인. 서버 시작 신호에 따른 2클라이언트 씬 전환 확인. 'p'를 눌러 로그를 통해 위치가 변하는지 확인.
  - 서버: BASELINE_ACK 송수신과 `Lobby → InGame` 전환 기록 확인. 2클라이언트 테스트에서 UDP 입력, 참가자별 좌표, POSE 송신 로그 확인.
  - 공용: 메시지 타입·구조체와 인코딩·디코딩 분기를 소스에서 확인
- 문제·메모:
  - BASELINE의 초기 위치·회전·HP를 화면에 그리는 `Tank` 객체에 연결하는 작업이 남아 있음

  
## 2026-11-12 (목)
### 권정혁
- 작업: 위치 보간·수신 적용·3인 이동 동기화
  - 한 줄 요약: 서버가 계산한 위치(POSE)를 받아 보간하고, 내 탱크와 다른 플레이어 탱크가 모두 서버 위치를 따라가게 함 → 각 클라 화면에서 3대가 같은 위치로 부드럽게 움직임
    - ⚠️ **시험용 적 비활성 상태로 올림** (이동 동기화를 확인하기 쉽게 몬스터·보스가 나오지 않음)
    - 다시 켜는 법: 전체 검색(`Ctrl+Shift+F`)으로 `[테스트 11/12]` 를 찾아 아래 3곳의 주석을 풀면 됨
      | 파일 | 함수 | 주석 처리한 코드 |
      |---|---|---|
      | `Client/Source/ClientApp.cpp` | `ClientApp::Init()` | 시작 몬스터 `CreateMonster` 반복문 (8줄 × 10회) |
      | `Client/Source/ClientApp.cpp` | `ClientApp::UpdatePlay()` | `ManageMonsterSpawning();` (주기 스폰) |
      | `Client/Source/MyUtils.cpp` | `ResetGame()` | `CreateMonster(GetRandomSpawnPos(), false);` (게임 시작 1마리) |
    - 보스는 몬스터가 원점에 모여야 생기므로 위 3곳만 풀면 보스도 다시 나옴
    - 전투를 서버로 옮기는 작업(11/13~)에서 서버 스폰으로 바꿀 때 이 3곳을 정리
  - 클라이언트(Client)
    - `ClientWorld`
      - `PoseSample` 에 받은 시각 `recvMs`(GetTickCount64) 추가, `ApplyPose(snap, recvMs)` 로 변경
      - `Interpolate(nowMs)` 구현: 진행률 `t = (지금 - latest 도착) / (latest 도착 - prev 도착)` (0~1 로 자름)
        - 위치는 선형 보간, yaw 는 차이를 -180~180 으로 바꿔 짧은 쪽으로 보간 (359°→1° 가 2° 회전)
        - t 는 1 에서 멈춤 → 다음 POSE 가 늦어도 앞질러 예측하지 않음 (화면은 서버보다 한 간격 ≈33ms 늦음)
      - 결과는 `WorldPlayer::renderPos`·`renderYaw` 에 저장, `FindLocalPlayer()`·`GetPlayers()` 추가
      - `WorldPlayer::tank` 제거: 화면 객체는 ClientApp 이 소유 (ClientWorld 는 서버 값만 다룸, Clear 시 수명 문제 방지)
    - `Tank`
      - `SetNetTarget(pos, yawDeg)` 추가: 한 번 호출하면 로컬 이동 계산 대신 서버 목표를 따라감 (네트워크 모드)
      - `SetNetTransMat()`: "현재 → 목표" 차이로 이동·회전 행렬을 만들어 기존 누적 구조(모델 행렬·center·frontVec)를 그대로 사용
      - 생성자에 `ownsCamera` 인자 추가 (기본 true). 다른 플레이어 탱크는 메인 카메라를 만들거나 덮어쓰지 않음
      - 네트워크 모드에서는 로컬 낙하 리스폰(y < -30) 생략
    - `ClientApp`
      - 내 탱크: `UpdatePlay()` 에서 `Interpolate` → `myTank->SetNetTarget` → `Update`
      - 다른 플레이어 탱크: `StartPlay()` 의 `ResetGame()` 뒤에 playerId 별 `Tank` 생성 (`CreateRemoteTanks`), 매 프레임 보간 위치 적용, `DrawPlay()` 에서 그림
      - Alt + 왼쪽 클릭으로 마우스 고정 켜기/끄기 (`SetMouseLocked`). 고정이 풀리면 커서 표시·카메라 회전 중지·클릭 공격 안 함 → 클라 여러 개를 띄워 창 전환 가능
    - `MyUtils`: `CreateTankObject(ownsCamera)` 로 탱크 생성 분리, `CreateTank()` 는 이를 호출
- 브랜치 / PR: `feature/jh-interp`, PR #번호
- 검증:
  - Debug 빌드 O
  - 서버 1 + 클라 3: t → r 후 자동 시작, 각 창에 탱크 3대가 서버 시작 위치(x = -4, 0, 4)에 표시
  - 한 클라에서 이동·회전·점프 → 다른 두 창에서 같은 경로로 부드럽게 따라옴, 359°↔0° 회전 시 튐 없음
  - Alt+클릭으로 창 전환 확인
- 문제·메모:
  -   - 이동만 서버 판정. 몬스터·보스·발사·피격·HP·포탑 조준·게임 시간은 아직 클라마다 따로 계산 (적을 다시 켜면 각자 자기 적과 싸움)
  - 네트워크 모드에서는 넉백·얼음 정지가 탱크 위치에 적용되지 않음, 서버 이동에 스테이지 충돌 없음 → 전투를 서버로 옮길 때 함께 처리 필요
  - 판 재시작 불가: 판 시작 후 `m_roundClientIds` 를 비우는 곳이 없어(`ReturnToLobby` 미구현) 전원이 나간 뒤 다시 접속하면 READY 거절 → 일정대로 11/26 로비 복귀 때 구현 (시험은 판마다 서버 재시작)
  - UDP 는 아직 큐(`NetQueue`) 사용, 최신값 보관함 머지 시 `ProcessUdpPackets()` 의 "가장 새 POSE 고르기"만 `Take` 로 교체하면 됨 (`ApplyPose` 이후는 변경 없음)
  - 점프는 UDP INPUT 비트라 한 틱(33ms) 안에 눌렀다 떼면 빠질 수 있음 → 계획서대로 점프·발사를 TCP 요청으로 옮길지 결정 필요
  - 탱크 3대의 색이 같아 구분이 어려움 (플레이어별 색 구분은 추후)

## 2026-11-13 (금)
### 이재민
- 작업: 서버 몬스터 스폰·추적과 클라이언트 상태 동기화·렌더링 구현
  - 클라이언트(Client)
    - 기존 로컬 몬스터를 `LocalMonster`로 이름 변경하고, 관련 참조와 프로젝트 필터 수정
    - 서버 상태를 표시하는 `Monster` 클래스 추가. 모델과 OpenGL 자원을 소유하고, 소멸 시 해제하도록 구현
    - `ProcessUdpPackets()`에서 `msg_MonsterState` 본문이 26바이트인지 검사한 뒤 디코딩하고, `MonsterPose`로 변환해 수신 시각과 함께 `ClientWorld`에 전달
    - `ClientWorld`에서 `std::unordered_map<std::uint32_t, Monster>`로 몬스터를 직접 소유. 새 ID는 `monster.obj`를 로드해 생성하고, 기존 ID는 서버 틱이 더 최신일 때만 갱신
    - `DrawPlay()`에서 서버 몬스터를 렌더링하고, `Interpolate()`에서 이전·최신 수신 좌표 사이의 위치와 회전을 보간. 회전은 두 방향 사이의 짧은 경로를 사용
    - 새 BASELINE 적용, 월드 초기화, 창 종료 시 몬스터 목록과 자원을 정리
    - `m` 키로 몬스터 ID·종류·틱·좌표·방향을 확인하는 로그 추가. 플레이어 상태 수신 분기는 `msg_PlayerPose`로 변경
  - 서버(Server)
    - `Monster`에 ID·종류·위치·체력·추적 대상·행동 상태를 저장하고, 이동 속도·공격력·사거리·충돌 크기는 `MonsterConfig`로 분리
    - `ServerWorld`가 몬스터를 ID별로 관리하고, `Tick()`에서 `MonsterSystem`을 호출하도록 연결
    - `SpawnByTime()`에서 경과 시간에 따라 해금된 종류를 선택하고, 살아 있는 탱크 주변에서 맵 경계와 지형 충돌을 확인한 뒤 생성
    - `SelectTarget()`에서 X·Z 평면 거리가 가장 가까운 살아 있는 탱크를 선택. `UpdateAI()`에서 대상을 향해 회전하고 사거리 밖이면 접근
    - X·Z축별로 지형 충돌을 검사하고, 접지 중 이동이 막히면 점프하도록 처리. 수직 속도와 접지 상태를 저장해 낙하·착지를 갱신하고, 대상 유무와 사거리에 따라 `Idle`, `Chase`, `Attack`으로 전환
    - `BroadcastMonsters()`에서 몬스터 한 마리당 서버 틱·ID·위치·방향·개체 분류·세부 종류를 담아 참가자에게 UDP 송신
    - 서버 콘솔 `m` 키로 월드의 몬스터 목록을 출력하는 로그 추가. 플레이어 상태 송신 메시지는 `msg_PlayerPose`로 변경
  - 공용(Shared)
    - `GameTypes.h`에 `MonsterPose`를 추가하고, 서버에 있던 `MonsterType`을 옮겨 양쪽에서 사용
    - `Protocol.h`에 `EntityType`을 추가해 플레이어·몬스터·보스·발사체·아이템을 구분. `MsgEntityDisp::m_Type`은 개체 분류를, `MsgMonsterDisp::m_MonsterType`은 근접형·원거리형·돌진형을 담도록 정리
    - `UdpCodecEncode()`와 `UdpCodecTryDecode()`에 `msg_MonsterState` 처리 추가. 두 타입 필드를 각각 기록해 본문을 26바이트로 확장하고, 디코딩 시 개체 분류와 세부 종류의 유효성을 검사
- 브랜치 / PR: `feature/jm-enemy-class`
  - 관련 커밋: `8f93dec`, `55f51cf`, `ec913e6`, `5904730`, `08ffdb8`, `0234fab`, `2b0411f`, `1a31d0c`, `6522e9e`, `136b931`, `ab93a3d`, `939a3ec`
- 검증:
  - 공유한 로그에서 솔루션 빌드 성공 확인
  - 서버 `m` 키로 스폰 목록을 확인하고, 클라이언트 `m` 키 로그에서 서버가 보낸 ID·종류·좌표가 반영되는 것을 확인. 화면에서 몬스터 이동도 확인
  - 수신 → 상태 적용 → 보간 → 렌더링 연결을 소스에서 확인.
- 문제·메모:
  - 현재 스폰 규칙에는 근접형만 등록되어 있음. `Attack`은 사거리 진입을 표시하며, 실제 명중·피해 판정과 HP 동기화는 후속 작업
  - `MsgEntityDisp`의 기존 21바이트 주석은 공통 직렬화 필드 크기인 25바이트와 달라 정리 필요. 몬스터 본문에는 세부 종류 1바이트가 추가됨

## 2026-11-15 (일)
### 권정혁
- 작업: 11/15 일정 "전투 이벤트·생성·삭제 표시" + 11/15까지 밀린 일정 일괄 처리 (팀 합의: 남은 항목을 이날 권정혁이 마무리)
  - 한 줄 요약: **서버 판정 전투**(자동 조준·클릭 발사·명중·피해·몬스터 공격)와 **전투 사건 TCP 전송·클라 연출**을 끝까지 연결하고, **최신값 보관함·동기화 검증·로비 UI**를 추가
  - 처리한 일정

    | 원래 일정 | 담당 | 항목 | 이번 작업 |
    |---|---|---|---|
    | 11/7 | 신승민 | 최신값 보관함 | `LatestMailbox` 새로 구현, UDP 상태 패킷 경로 교체 |
    | 11/7 | 신승민 | 로비 UI | 닉네임 입력·로비 화면·준비 전환 + `msg_LobbyState` |
    | 11/11 | 신승민 | 토큰·순번·큐 동기화 검증 | TestLib 자동 시험 30개 + 잘못된 UDP 거절 시험 |
    | 11/13 | 이재민 | 자동 조준·클릭 발사 판정·피해 | 서버 `CombatSystem`, 몬스터 근접 공격 피해 |
    | 11/14 | 신승민 | 클릭 발사 TCP 요청·반동·파티클 | `msg_ActionRequest` 발사 요청, 포신 반동, 파티클 |
    | 11/15 | 권정혁 | 전투 이벤트·생성·삭제 표시 | `msg_CombatEvent`, `ClientWorld::ApplyCombatEvent`, 연출 |

  - 전체 흐름 (클릭 한 번이 화면에 보이기까지)
    1. 클라 클릭 → `ClientNet::RequestFire()` → TCP `msg_ActionRequest(shoot)`
    2. 서버 `GameServer` → `ServerWorld::TryFire()` → `CombatSystem::TryFire()`: 생존·발사 간격(0.3초)·사거리(80) 안 가장 가까운 몬스터 확인 → 서버 포탄 생성 → **Fire 사건**
    3. 서버 틱마다 `CombatSystem::Update()`: 유도 포탄 이동 → 닿으면 피해 10 → **MonsterHit**, HP 0 이면 **MonsterKill** / 몬스터 `Attack` 상태면 1초마다 피해 5 → **PlayerHit**, HP 0 이면 **PlayerDead**
    4. 틱 끝에 `BroadcastEvents()`: 사건을 14개씩 묶어 TCP `msg_CombatEvent` 로 참가자 전원에게
    5. 클라 `ClientWorld::ApplyCombatEvent()`: 몬스터 생성·HP·삭제, 플레이어 HP 반영 → `ClientApp::ProcessCombatEffects()`: 포탄·반동·파티클
  - 공용(Shared)
    - `GameTypes.h`: `CombatEvent`(계획서 GameEvent) + 종류 7가지(MonsterSpawn·Fire·MonsterHit·MonsterKill·PlayerHit·PlayerDead·Despawn). 플레이어·몬스터 ID 가 겹치므로 `targetType`(EntityType) 포함
    - `EventCodec.h/.cpp` (새 파일): `msg_CombatEvent` = `[u8 count] + count × 34바이트` (TCP 본문 최대 508 → 한 프레임 최대 14개), `msg_LobbyState` = `[u8 count] + count × [u32 playerId][u8 ready][char16 nickname]`. 길이가 정확히 맞지 않거나 모르는 종류면 거절
    - `Protocol.h`: `msg_CombatEvent`, `msg_LobbyState` 를 enum **맨 끝**에 추가 (기존 번호 유지)
    - `LatestMailbox.h` (새 파일): 키별 칸 1개, 같은 키는 덮어쓰기(`Replace`), 메인은 `TakeAll`. seq 가 작은 늦은 값은 무시. `UdpChannel::stateBox` 로 연결
    - `TcpCodec.cpp`: `msg_ActionRequest` 디코딩에서 두 바이트(종류·허가)가 뒤바뀌어 있던 버그 수정
  - 서버(Server)
    - `CombatSystem.h/.cpp`, `Projectile.h` (새 파일): 위 흐름 2~3. 수치는 기존 클라 게임 값(탱크 공격력 10, 포탄 속도 60, 몬스터 HP 20·공격력 5)
    - `ServerWorld`: 틱 순서 이동 → 몬스터 → 전투 → 죽은 몬스터 정리, 사건 목록(`m_events`, `TakeEvents`), `PrepareRound` 가 이전 판 몬스터·포탄을 비우도록 수정
    - `MonsterSystem`: 스폰 시 MonsterSpawn 사건, 선언만 있던 `Reset()` 구현 / `MovementSystem`: 쓰러진 탱크는 이동 안 함
    - `GameServer`: 발사 요청 처리(거절은 요청자에게만 응답), `BroadcastEvents`, `BroadcastLobbyState`(입장·준비 변경·퇴장 때), 콘솔 `x` = 몬스터 전체 처치(시험용)
    - UDP 스레드: INPUT 은 송신자 주소별 보관함으로, UDP_BIND 는 큐로
    - `SessionManager`: 로비 목록 조회 함수, 빠져 있던 `#include <algorithm>` 추가
  - 클라이언트(Client)
    - `ClientWorld`: `ApplyCombatEvent` / 삭제된 몬스터 ID 기록 → **삭제(TCP) 뒤 늦게 온 UDP 상태로 되살아나지 않음** / 플레이어 `hp`·`alive` / 로비 목록
    - `CombatEffects.h/.cpp` (새 파일, 계획서 EffectSystem): 포탄 비행(표적 몬스터 화면 위치 추적, 명중·소멸 사건에서 제거), 파티클(명중 주황·처치 노랑·생성 보라·피격 빨강·사망 회색)
    - `Tank`: `SetAimPoint`(포탑이 서버 몬스터 조준), `PlayRecoil`(포신 반동, 누적 행렬이라 차이만큼만 이동)
    - `Monster`(서버 몬스터 표시): 피격 시 빨간 깜빡임, `GetRenderPosition()`
    - `ClientApp`
      - 클릭: 판 진행 중이면 서버에 발사 요청, 혼자 시작이면 기존 로컬 발사
      - HP 바는 서버 HP, 실패는 **전원 사망** 기준 (계획서)
      - 포탑 3대 모두 가장 가까운 서버 몬스터 조준
      - 로컬 몬스터(`LocalMonster`)는 **혼자 시작할 때만** 생성·갱신·그리기. 11/12 `[테스트 11/12]` 적 끄기 주석은 모두 정리 (판 진행 중엔 서버 몬스터만 나옴)
      - **로비 UI**: 타이틀에서 닉네임 입력(영문·숫자·`_-`, 15자) → Enter 로비 입장, Space 혼자 하기, **Esc 종료**(q 는 닉네임 글자라 종료 키 변경) / 로비 화면에서 참가자 3칸·준비 상태, R·Enter 준비 전환, 전원 준비 시 자동 시작 / `t`·`r` 시험 키 삭제
    - 클라 UDP 스레드: POSE 는 칸 1개, 몬스터 상태는 몬스터 ID 별 칸으로 보관함에 덮어쓰기
  - TestLib
    - `SyncTests.cpp` (새 파일): 자동 시험 30개 (보관함·큐·UDP 헤더·제어 메시지·전투 사건·로비 상태)
    - `TankSurvivorsTestLib.exe spoof [ip] [port]`: 실행 중인 서버에 가짜 token BIND·미등록 INPUT·짧은 패킷·길이 불일치 패킷 전송
    - 기존 코덱 시험은 `codec` 인자로 실행
- 브랜치 / PR: `feature/jh-combat`, PR #번호
  - 관련 커밋: `dcdbaa9`, `8b724c4`, `c01100f`, `fffd8ac`, `e93b97e`, `55ba71c`
- 검증 (결과 칸은 직접 확인 후 기록):

  | 항목 | 방법 | 결과 |
  |---|---|---|
  | 빌드 | Debug 솔루션 전체 (Server·Client·Shared·TestLib)
  | 자동 시험 | `TankSurvivorsTestLib.exe` → `통과 30 / 실패 0`
  | 잘못된 UDP 거절 | `TestLib.exe spoof` → 서버 로그 `UDP_BIND 거절` / `UDP 버림: 등록되지 않은 송신자` / `잘못된 패킷 버림` ×2, 접속 중 클라 영향 없음
  | 로비 | 클라 3개 닉네임 입장 → 세 창 같은 목록, R 준비가 모두에게 반영, 전원 준비 시 자동 시작, 퇴장 시 목록에서 빠짐, 4번째는 거절
  | 발사·명중·처치 | 클릭 → 쏜 탱크 반동·포탄이 모든 창에 보임, 2발에 처치되어 모든 창에서 사라짐, 연타해도 0.3초 간격
  | 삭제 후 부활 없음 | 서버 `x` → 모든 창에서 몬스터 삭제, `m` 키로 지운 ID 재등장 없음
  | 피격·사망 | 몬스터 접촉 시 HP 바 감소, 1명 사망으로는 계속 진행, 전원 사망 시 실패 화면
  | 보관함 | 클라 창을 2~3초 끌었다 놓아도 탱크·몬스터가 바로 현재 위치
  | 혼자 하기 | 서버 없이 Space → 기존 로컬 게임 동작
- 문제·메모
  - 판 재시작 불가는 그대로 (`ReturnToLobby` 미구현) → 11/26 로비 복귀 일정. 시험은 판마다 서버 재시작
  - 몬스터 상태는 몬스터 1마리 = UDP 패킷 1개(30Hz) → 몬스터가 많아지면 패킷 수가 크게 늘어남. 11/27 LAN 시험 전에 묶음 전송 검토 필요
  - 점프는 아직 UDP INPUT 비트 (한 틱 안에 눌렀다 떼면 빠질 수 있음). 계획서대로 TCP 요청(`action_jump`)으로 옮길지 결정 필요
  - 넉백·얼음 정지·스테이지 충돌은 서버 이동에 아직 없음 (보스 이식 11/23 때 함께)
  - 다른 플레이어 탱크가 쓰러져도 모양은 그대로 (사망 표시는 11/24 부활 효과 일정 때)
  - 팀원 코드에서 발견했지만 이번에 고치지 않은 것 (담당자 확인 필요)
    - `RecentDataStorer.cpp/.h`(신승민): 빌드에 등록되지 않음, `MiniStor` 소멸자의 `for` 문이 반복자를 진행시키지 않고 `delete &clip` 을 반복 → 무한 루프·잘못된 해제. 최신값 보관함은 `LatestMailbox` 로 대체했으므로 삭제 또는 용도 재정의 필요
    - `TcpCodec.cpp`(신승민): `msg_Particle` 인코딩에서 속도(`m_Vel`) 대신 위치를 두 번 기록, `msg_Delobj` 는 디코딩만 있고 인코딩 없음 (이번 작업은 `msg_CombatEvent` 의 Despawn 으로 대체)
    - `TcpCodecTryDecode`: 시작에서 `new MsgGeneral` 을 만든 뒤 다른 객체로 바꿔 끼워 매번 메모리 누수


## 2026-11-16 (월) ~ 2026-11-17 (화)
### 이재민
- 작업 — 몬스터 4종 스폰 및 원거리·돌진 공격 구현
  - 클라이언트(Client)
    - `Monster::SetColor()`로 근접형은 노란색, 원거리형은 하늘색, 중장갑 근접형은 보라색, 돌진형은 밝은 회색으로 구분
    - TCP `EnemyFire`로 `ClientWorld`에 원거리 탄을 등록하고 `Despawn`으로 제거. UDP 좌표는 탄 ID별로 최신 패킷을 보관하고, 등록된 탄에만 반영
    - `RangedBulletRenderer`를 추가해 메인 카메라로 원거리 탄을 그림. 현재 `bullet.obj`에 원거리 몬스터와 같은 하늘색과 배율 `3.0f` 적용
    - 돌진형은 준비·돌진 중 주황색, 추적·회복 중 밝은 회색으로 표시. 준비 신호가 보이도록 주황색을 피격 깜빡임보다 우선
  - 서버(Server)
    - 4종의 체력·이동 속도·공격력·사거리·공격 간격·충돌 크기를 설정하고, 경과 시간 0·15·30·45초에 순서대로 스폰 후보에 추가
    - 원거리형은 발사 순간의 대상 위치로 탄의 방향을 고정. 탄은 초당 25의 속도로 최대 40까지 이동하며, 서버가 매 틱 지형·탱크 충돌과 소멸을 판정
    - `CombatSystem`이 원거리 탄 목록을 소유하고 라운드 초기화 시 플레이어 포탄과 함께 정리. 탄의 생성·소멸은 TCP `EnemyFire`·`Despawn`, 현재 위치는 UDP `msg_ProjectileState`로 전송
    - 공통 피격 이벤트 블록을 제거해 원거리 탄이 도착하기 전에 피격 파티클이 뜨고 근접 공격의 피격 이벤트가 중복되던 문제를 수정
    - 돌진형은 거리 8 이내에서 방향을 고정하고 0.4초 준비한 뒤, 초당 60의 속도로 최대 12만큼 돌진. 지형·맵 경계·탱크에 닿거나 최대 거리에 도달하면 종료하고 0.4초 회복
    - 이번 틱에 이동한 돌진 경로에서 처음 만난 탱크에 피해를 한 번 적용. 근접·원거리·돌진 공격에서 `PlayerHit`·`PlayerDead` 생성 로직 공용화
    - 돌진형만 즉시 스폰하는 설정으로 시험한 뒤 기존 4종 시간별 해금 규칙으로 복귀
  - 공용(Shared)
    - `msg_ProjectileState`의 UDP 인코딩·디코딩과 TCP `EnemyFire` 이벤트 처리 추가
    - `DashPhase`를 정의하고 `msg_MonsterState`에 돌진 단계 1바이트를 추가. 코덱과 클라이언트 길이 검사를 26바이트에서 27바이트로 변경
- 브랜치 / PR — `feature/jm-monster-types-spawn` (커밋 `a835263` ~ `3dd7816`)
- 검증
  - 원거리 탄 렌더링 중 발사 직후 피격 파티클이 뜨는 현상 재현. 수정 후 실제 탄 충돌 시 피격 이벤트를 등록하는 경로를 소스에서 확인
  - 돌진 단계 송수신과 클라이언트 렌더링 확인을 커밋 `792e4dc`에 기록
- 문제·메모
  - `RangedBullet`의 이동이 화면에서 끊겨 보이는 현상 존재
  - **[중요]** 추후 렌더러를 구현할 때 현재의 `RangedBulletRenderer`를 그 구조에 통합
  - 서버의 이동·충돌 등 벡터 연산에 GLM을 사용할지 팀 내 논의 필요

## 2026-11-17 (화)
### 이재민

- 작업 — 클라이언트의 몬스터 원거리 탄 이동 보간
  - `RangedBullet`을 클래스로 분리하고 이전·최신 서버 좌표와 수신 시각을 저장. 오래된 서버 틱의 좌표는 무시
  - `ClientWorld::Interpolate()`에서 매 프레임 탄의 위치를 보간하고, `DrawPlay()`에서 보간된 좌표로 렌더링
- 브랜치 / PR — `feature/jm-RangedBullet-interpolate` (커밋 `5e69718`, 관련 PR #21)

### 권정혁
- 작업 — 경험치구·동시 획득·경험치 지급
  - 한 줄 요약: 몬스터를 처치하면 서버가 그 자리에 경험치구를 만들고, 다가간 사람 1명만 경험치를 받는다. 모든 클라에서 구슬이 같이 사라지고, 내 화면 아래에 경험치 바·레벨이 보인다
  - 흐름 (사건은 모두 기존 `msg_CombatEvent` 로 전송 → 메시지 형식·길이 변화 없음)
    1. 처치(`MonsterKill`) → 서버 `PickupSystem::SpawnDrop()` → `DropSpawn` 사건 (구슬 ID·위치·경험치량)
    2. 매 틱 `PickupSystem::Resolve()` → 반경 2.5 안 후보 중 1명 확정 → `DropPickup` 사건 → 전 클라 구슬 삭제
    3. `ProgressionSystem::GrantXp()` → 누적 경험치·레벨 계산 → `PlayerXp` 사건 → 전 클라가 그 플레이어 값 갱신
  - 획득 규칙 (계획서 3장 그대로)
    - 한 틱에 여러 명이 같은 구슬 → **가까운 사람**, 거리가 같으면 **playerId 가 작은 사람** 1명만
    - 사망한 플레이어·최대 레벨(10) 플레이어는 후보 제외 → 구슬은 다른 사람을 위해 남음
    - 경험치구는 정적 드롭: 위치를 생성 사건에 한 번만 보냄 (UDP 위치 전송 없음)
  - 새 사건 3종 (`GameTypes.h` `CombatEventKind` 끝에 추가, `EventCodec` 종류 검사 범위도 `PlayerXp` 까지로 변경)

    | 종류 | targetType | targetId | sourceId | value | pos |
    |---|---|---|---|---|---|
    | `DropSpawn` | Drop | 구슬 ID | 처치된 몬스터 ID (시험용 0) | 경험치량 | 구슬 위치 |
    | `DropPickup` | Drop | 구슬 ID | 주운 playerId | 경험치량 | 구슬 위치 |
    | `PlayerXp` | Player | playerId | **레벨** (1~10) | **누적** 경험치 | 탱크 위치 |

    - `PlayerXp` 는 변화량이 아니라 "지금 값" → 클라는 덮어쓰기만 하면 됨
  - 밸런스 (`Shared/Source/Game/Progression.h` 한 곳에서 서버·클라가 같이 씀)
    - 경험치량: 근접 1 / 원거리 2 / 돌진 3 / 중장갑 4
    - 누적 경험치 표: Lv2 12 · Lv3 30 · Lv4 54 · Lv5 84 · Lv6 122 · **Lv7 166** · **Lv8 220** · Lv9 274 · **Lv10 328**
    - 기준: 보스 전(300초) 몬스터 전부의 경험치 ≈ 660~720 (실제 서버 지형 코드로 20판 모의 → 평균 691, 최소 666)
      - 3명이 똑같이 나누면 각 220 → **전원 8레벨**
      - 한 명이 몰아 먹으면 328 + 166 + 166 = 660 → **10 / 7 / 7** (그래서 7→8·8→9·9→10 구간을 모두 54 로 맞춤)
      - 7레벨까지는 총량의 약 75% → 보스 직전 남은 몬스터·못 주운 구슬이 있어도 전원 7레벨 가능
    - 스폰 간격·해금 시간·몬스터 종류를 바꾸면 이 표를 다시 맞춰야 함 → 서버 콘솔 `p` 로 판의 생성 총량 확인
  - 공용(Shared)
    - `Game/Progression.h` (새 파일): `GAME_MAX_LEVEL`, `GAME_LEVEL_XP_TOTAL`, `XpForMonster()`, `LevelForXp()`
    - `GameTypes.h` 사건 3종, `EventCodec.cpp` 종류 범위
  - 서버(Server)
    - `XpDrop.h`, `PickupSystem.h/.cpp`, `ProgressionSystem.h/.cpp` (새 파일, 계획서 6장 모듈 이름 그대로)
    - `Tank`: `PlayerState` 에 `xp`·`level`, `GetXp()`·`GetLevel()`
    - `ServerWorld`: 틱 순서 이동 → 몬스터 → 전투 → **처치 자리에 구슬 생성 → 획득 판정** → 정리. 시험 처치(`x`)도 구슬을 남김. `PrepareRound` 에서 구슬 초기화
    - `GameServer`: 콘솔 `o` = 두 탱크 한가운데 구슬 생성(동시 획득 시험), `p` = 플레이어별 레벨·경험치·생성/획득 총량. 획득·경험치 로그
    - `ServerWorld.cpp` 를 UTF-8(BOM) 으로 다시 저장 → BOM 없는 UTF-8 이라 콘솔 한글 로그가 깨지던 문제 수정 (11/15 `[테스트] 몬스터 전체 처치` 포함)
  - 클라이언트(Client)
    - `ClientWorld`: 구슬 목록(`GetXpOrbs`)·주워진 구슬 ID, `WorldPlayer` 에 `xp`·`level`. 판 시작·`Clear()` 때 구슬과 **원거리 탄 목록도 비움** (판이 바뀌어도 탄이 남던 문제)
    - `ClientApp::DrawXpOrbs()`: 구슬을 바닥 위 0.8 에서 ±0.3, 1.6초 주기로 위아래로 둥둥 + 초당 90도 회전 (연출만, 판정은 서버). 경험치가 많을수록 조금 크게
    - 획득 시 하늘색 조각(내가 주우면 크게), **레벨이 오른 순간**에만 탱크 위 금색 효과
    - `UserInterface::DrawXpBar()`: HP 바 바로 아래 경험치 바, 오른쪽에 `Lv 3   XP 34 / 54` (10레벨은 `MAX`)
    - `RangedBulletRenderer::DrawMesh()`: 색·크기·회전을 받는 그리기 함수 추가 (기존 `Draw()` 는 이것을 원래 값으로 호출 → 원거리 탄 모습은 그대로). 구슬도 같은 `bullet.obj` 사용
    - `RangedBullet.h`: `#pragma once` 추가
- 브랜치 / PR — `feature/jh-exp-orb` (커밋 `542b413`, `2801828`, `8a94d59`), PR #번호
- 검증 
  | 항목 | 방법 | 결과 |
  |---|---|---|
  | 빌드 | Debug 솔루션 전체 |✅|
  | 구슬 생성 | 서버 `x` → 처치 자리마다 구슬, 모든 창에서 같은 위치에 둥둥 |✅|
  | 획득·삭제 | 한 명이 다가감 → 모든 창에서 구슬 삭제, 주운 사람 경험치 바만 증가 |✅|
  | 동시 획득 | 서버 `o` → 두 탱크 동시 진입, 획득 로그 1줄·한 명만 증가 / 같은 거리면 playerId 작은 쪽 |✅|
  | 레벨업 | 경험치 12·30 에서 Lv2·Lv3, 서버 `레벨업:` 로그, 탱크 위 금색 효과, 바가 다음 구간 기준으로 다시 시작 |✅|
  | 사망·최대 레벨 제외 | 쓰러진 탱크가 구슬 위에 있어도 안 주워짐 (구슬 남음) |✅|
  | 현황 | 서버 `p` → 플레이어별 Lv·xp, 생성·획득 총량 |✅|
- 팀원이 알아 둘 것
  - **신승민 (11/18 레벨업·증강)**: `ProgressionSystem::GrantXp()` 의 `if (state.level != oldLevel)` 블록이 레벨업 시작 지점. 한 번에 여러 레벨이 오를 수 있음. 클라 레벨은 `WorldPlayer::level` (`PlayerXp` 사건)
  - 레벨 표·경험치량을 바꿀 때는 `Progression.h` 만 고치면 서버 판정과 클라 바가 같이 바뀜
  - 구슬 색·크기·높이는 `ClientApp::DrawXpOrbs()` 상수, 바 색은 `DrawXpBar()`
- 문제·메모
  - 밸런스는 "보스 전 300초" 기준. 현재 서버에는 300초 집결·보스 생성이 아직 없어 몬스터가 계속 나옴 → 보스 이식(11/23) 때 300초 이후 스폰을 멈추지 않으면 레벨이 표보다 높아짐
  - 구슬은 시간이 지나도 사라지지 않음 (계획서에 소멸 규칙 없음). 몬스터가 많아지면 남은 구슬이 계속 쌓일 수 있어 필요하면 수명 추가
  - 경험치 사건은 TCP 로 판 참가자 전원에게 보냄. 중간 입장이 없어서 지금은 문제없지만, 재접속을 넣으면 현재 구슬 목록·레벨을 다시 보내야 함

### 권정혁 — 움직임 끊김 수정 (11/12 위치 보간 보완)
- 증상: 서버 판에서 탱크·몬스터 움직임이 프레임이 끊기듯 보임
- 원인 (측정 로그로 확인, 모두 "일정한 간격" 이 깨지는 문제)
  1. 서버 틱: `처리 + Sleep(33)` → 한 바퀴가 33ms 보다 길고, Windows 기본 타이머 정밀도(약 15.6ms) 때문에 31~47ms 로 흔들림
  2. 클라 받은 시각: `GetTickCount64()`(10~16ms 단위)로, 메인이 보관함에서 꺼낸 순간에 찍음 → 보간 속도가 들쭉날쭉, 다음 POSE 가 늦으면 멈췄다 튐
  3. 클라 화면: `glutTimerFunc(16)` → 한 프레임 = 갱신·그리기 시간 + 16ms. 측정 결과 평균 27ms(약 37fps), 25ms 넘은 프레임 87/186 → **실제 끊김의 가장 큰 원인**
  4. UDP 스레드가 `select(10ms)` 대기 중이면 송신 요청을 최대 10ms 늦게 보냄
- 수정
  - 공용
    - `GameTypes.h`: `GAME_TICK_HZ`(30)·`GAME_TICK_MS` — 서버 틱, 클라 입력 송신, 클라 보간이 모두 이 값을 씀 (Hz 를 바꿀 때 한 줄만 수정)
    - `Net/NetClock.h` (새 파일): `NetNowMs()`(steady_clock, 소수 ms), `TimerPrecisionScope`(타이머 정밀도 1ms), `PreciseSleeper`(고정밀 대기 타이머, 지원 안 하면 `sleep_until`)
    - `NetInterface.h`: `UdpEvent::recvMs` (UDP 스레드가 받은 순간)
  - 서버
    - `main.cpp`: `TimerPrecisionScope`
    - `GameServer::Run()`: **고정 틱** — 다음 틱 예정 시각을 1틱씩 더해 가며 `PreciseSleeper` 로 그때까지만 잠. 처리 시간과 관계없이 평균 30Hz. 5틱 넘게 밀리면 새로 시작. dt 도 `1/GAME_TICK_HZ`
    - `[틱]` 로그 (판 진행 중 5초마다): 실제 틱 간격 평균·최소·최대, 처리 최대 시간
    - `UdpThread`: `select` 대기 10ms → 1ms
  - 클라
    - `main.cpp`: `TimerPrecisionScope`
    - `SnapshotBuffer.h` (새 파일): **서버 틱 기준 보간**
      - `ServerClock`: POSE 의 서버 틱과 받은 시각으로 "틱 T 가 내 시계로 언제인가" 를 추정 (일찍 온 패킷 기준, 틱 간격도 천천히 보정, 늦게 온 패킷은 무시)
      - 화면은 `RENDER_DELAY_MS`(70ms, 약 2틱) 전 서버 시점을 그림
      - `SnapshotBuffer`: 엔티티별 최근 8개 위치 중 그 시점을 감싸는 두 개를 보간 → 패킷이 늦거나 몰려 와도, 하나 빠져도 부드럽게 이어짐
    - `ClientWorld`·`Monster`·`RangedBullet`: prev·latest 2개 + 받은 시각 방식 → `SnapshotBuffer` 로 교체. 서버 시계는 **POSE 로만** 맞춤 (몬스터 상태는 몬스터별 보관함이라 이전 틱 값이 섞여 들어옴)
    - `ClientNet`·`ClientUdpThread`: POSE 받은 시각을 `uev.recvMs` 로, 입력 송신 간격을 `NetNowMs` 기준 `GAME_TICK_MS` 로, `select` 1ms
    - `ClientApp::ScheduleNextFrame()`: **고정 60fps** — 다음 프레임 예정 시각을 16.7ms 씩 더해 가며 남은 시간만 기다림
    - `Monster`: **몬스터 메시 공유** — 예전에는 몬스터가 생길 때마다 `monster.obj` 를 파일에서 다시 읽고 VAO·VBO 를 새로 만들고, 사라질 때 지웠음(1초마다 스폰·처치). 처음 한 번만 읽어 모든 몬스터가 같은 VAO 를 씀. `ClientWorld::CreateMonster` 에서 이미 있는 ID 면 `Model` 이 새던 문제도 함께 없어짐
    - **지형 메시 합치기** (`MyUtils.cpp` `BuildTerrainMesh()`): 지형 덩어리(약 3만 개)를 매 프레임 하나씩 그리던 것(그리기 명령 3만 번, 지형만 최대 46ms)을 맵 생성 때 정점 버퍼 하나로 합쳐 **그리기 명령 1번**으로. 모양·텍스처는 같음, 보이지 않는 아랫면은 뺌 → 지형 0.2ms
    - `ClientApp::SetupFramePacing()`: 수직 동기화가 되면 모니터 주사율에 맞춰 그리고(타이머로 따로 쉬지 않음), 드라이버 설정으로 안 걸리면 60fps 타이머로 자동 전환. 지형이 느릴 때 켰다가 더 나빠져 껐었으나(그리기 41.9ms), 지형을 고친 뒤에는 타이머 방식에서 모니터 박자와 어긋나는 프레임이 남아(25ms 넘은 프레임 47/301) 다시 켬
    - 마우스: 버튼을 누른 채 움직이면 GLUT 가 `glutMotionFunc` 을 부르는데 등록이 없어 중앙 고정이 풀리고 커서가 창 밖으로 나가던 문제 → 같은 처리 함수 등록
    - `[그리기]` 로그: 구간별(지형·탱크·몬스터·탄·구슬·포탄·파티클·보스·스테이지·하늘·UI) 최대 시간과 개수
    - 로그 (판 진행 중 5초마다)
      - `[보간]`: POSE 도착 간격, 최대 틱 간격(2 이상 = POSE 누락), **버퍼 부족 프레임**(내 탱크가 다음 값이 없어 멈춘 프레임)
      - `[프레임]`: 프레임 간격 평균·최대, 25ms 넘은 프레임 수, 갱신·그리기·화면 교체 최대 시간
- 측정 경과 (같은 PC)

  | 단계 | 프레임 간격 평균 / 최대 | 25ms 넘은 프레임 | 버퍼 부족 |
  |---|---|---|---|
  | `glutTimerFunc(16)` | 27.2 / 52.5 ms | 87 / 186 | 0 |
  | 고정 60fps 타이머 | 16.7 / 61.3 ms | 44 / 301 | 0 |
  | + 수직 동기화 켬 (지형 느릴 때, 되돌림) | 20.8 / 46.9 ms | 129 / 242 | 0 |
  | + 수직 동기화 끔 | 17.0 / 53.4 ms | 41 / 296 | 0 |
  | + 몬스터 메시 공유 | 23.5 / 48.3 ms | 118 / 214 | 0 |
  | + 지형 메시 합치기 (지형 46 → 0.2ms) | 16.7 / 33.6 ms | 47 / 301 | 0 |
  | + 수직 동기화로 박자 (현재) | 16.7 / 49.9 ms | **7 / 301** | 0 |

  - 현재 상태 최종 측정: 서버 `[틱]` 간격 평균 33.3 / 최소 32.6 / 최대 34.3ms (처리 최대 0.4ms), 클라 POSE 도착 간격 평균 33.4 / 최대 46.3ms (최대 틱 간격 1), 그리기 구간 모두 1ms 이하 (그리기 최대 11.9ms 중 11.4ms 는 수직 동기화 대기)

  - 버퍼 부족은 계속 0 → 네트워크·보간 쪽은 해결
  - 수직 동기화 끔 측정: 갱신 최대 1.0ms, 그리기 최대 22.2ms 중 화면 교체 2.8ms → GPU 가 아니라 **그리기 명령을 내는 쪽(CPU)** 이 느림 → `[그리기]` 구간 측정으로 **지형이 44~46ms** 인 것을 찾음
- 모의 시험 (같은 패킷열에 옛·새 보간 적용, 화면 속도 표준편차 / 멈춘 프레임)

  | 상황 | 옛 보간 | 새 보간 |
  |---|---|---|
  | 서버 틱 정확 | 2.89 / 21 | 0.21 / 0 |
  | 서버 틱 31·47ms 흔들림 | 5.05 / 97 | 2.09 / 3 |
  | 도착 지연 4~24ms (LAN 가정) | 7.03 / 139 | 0.71 / 0 |

- 브랜치 / PR — `feature/jh-smooth-tick`, PR #번호
- 팀원이 알아 둘 것
  - 모든 엔티티가 약 70ms 늦게 보임 (끊김 대신 고른 지연). LAN 에서 버퍼 부족이 자주 나오면 `SnapshotBuffer.h` 의 `RENDER_DELAY_MS` 를 100 으로
  - 화면 위치는 기존 그대로 `WorldPlayer::renderPos`·`Monster::GetRenderPosition()`·`RangedBullet::GetRenderPosition()`
  - 보간 시간은 `NetNowMs()`, 깜빡임·구슬 등 화면 효과는 기존 `GetTickCount64()` 그대로
  - 틱 속도는 `GAME_TICK_HZ` 하나로. 올리기 전에 몬스터 상태 묶음 전송 필요 (지금은 몬스터 1마리 = UDP 1패킷)
- 문제·메모
  - 내 탱크도 서버 위치를 따르므로 입력 → 화면 반응이 "왕복 지연 + 70ms". LAN 에서 무거우면 클라 예측 검토
  - POSE 보관함은 칸 1개라 프레임이 느리면 앞의 POSE 가 덮어써짐 (최대 틱 간격 2) → 보간이 메우므로 화면 영향 작음

### 2026-11-19 (목)
### 신승민 - 증강 선택 UI
 작업 — 증강 선택 UI 
  - 한 줄 요약: 레벨업 시 증강 선택지가 나오고, 선택한 증강만 잠시 동안 남아서 강조되다 UI가 사라진다. 너무 오래 기다리면 무작위로 선택되며, 선택 이후 밀린 증강 선택지가 나온다.
  - 흐름
    1. `ProgressionSystem::GrantXp()`이 호출되었을 때 레벨업 시 `ProgressionSystem::SetUpgradeSelection()`이 호출되어, 증강 선택지를 무작위적으로 만들고 해당 탱크의 `m_state.UList`에 저장하면서 `msg_CombatEvent`(`PlayerSelection` 사건)을 통해 클라이언트에게 전송하고, `state.WaitSelection`을 참으로 바꿔 선택 대기중임을 표시,`state.SelectionTime`에 현재 틱을 저장한다.
    2. 선택지를 전송받은 클라이언트는 이를 해석하여 `ClientApp.h`에 정의된 `m_uActive`~`m_uTimestamp`에 관련 정보를 전달한다. `m_uActive`가 참이라면(UI가 아직 사라지지 않았다면) 대신 `m_uStashed`를 참으로 바꾸고 `m_uNextSelList`과 `m_uNextvisualLvl`에 정보를 전달한다.
    3. `m_uActive`이 true인 동안 `ClientApp::DrawPlay()`에서 `DrawSelection()`이 호출되어 선택지 UI를 그리며, `ClientApp::KeyPlayDown()`에서  '1'/'2'/'3'번 키로 증강을 선택 시 `m_uInput`을 false로 바꿔 추가 입력을 막고 `ClientNet::SendUpgradeSelect()`으로 서버에게 `msg_UpgradeSelect`을 통해 어떤 항목을 선택했는지를 전달한다.
    4. 
      - 4-a. 서버가 `GameServer::HandleUpgradeSelectMessage()`로 선택한 항목을 전달받는다면 해당되는 탱크를 대상으로 `ServerWorld::AttemptUpgrade()`을 호출해 해당 증강의 레벨을 증가시키고 클라이언트에게 `msg_CombatEvent`(`PlayerUpgrade` 사건)을 되돌려주는 것을 시도, 성공한다면 `ServerWorld::TryAnotherUpgrade()`을 호출해 필요하다면 추가로 선택지를 전달한다.
      - 4-b. 서버에서 `ProgressionSystem::Update()`를 통해 일정 시간 동안 `msg_UpgradeSelect` 메세지가 오지 않았다면, `ProgressionSystem::RandUpgrade()`로 무작위 선택지를 대상으로 `ServerWorld::AttemptUpgrade()`를 호출하고 메세지를 보낸다.
    5. 4-a에서 자신이 보낸 선택을 돌려받았거나 4-b에서 무작위 선택을 받은 클라이언트는 선택한 증강만을 노란 계열의 색으로 그리는 "선택 완료 UI"를 표시하고 `m_uTimestamp`으로 현재 시점을 기록한다. 
    6. `LvlUpUIUpdate()`가 주기적으로 호출되어 `m_uTimestamp`를 확인, 충분한 틱이 지났다면 선택 완료 UI를 없애거나, `m_uStashed`가 참이라면 `m_uNextSelList`과 `m_uNextvisualLvl`에 저장되어 있는 밀린 선택지 정보를 불러온다.
  -이외 변경점
    - `EventCodec` 종류 검사 범위 추가 변경
    - `Protocol.h`,`TcpCodec.cpp` 에서 `MsgUpgrade` , `MsgUpgradeSelect` 클래스 관련한 변경
    - `LvlUpUI_Init()`: 관련 변수 초기화
- 팀원이 알아 둘 것
  - 부여받은 증강은 각각 `Tank` 클래스의 `m_state.upgrades`(서버), `Tank` 클래스의 `upgrades`(클라이언트)에 저장된다.
  - `ProgressionSystem::SetUpgradeSelection()` 이라는 별개의 함수로 증강 선택지 생성을 분리하였다.
  - 증강 선택지 생성/적용 시도 관련 함수는 내부에 조건이 포함되어 있기에, 강제 업그레이드를 하려면 `ProgressionSystem::GrantXp()`으로 플레이어에게 경험치를 지급하는 방식으로.
- 문제·메모
  - 서버는 증강 선택을 받는 순간 이를 반영한 뒤 클라이언트에 증강이 적용되었음을 알리며, 클라이언트는 이를 반영하여 `myTank->ApplyUpgrade()`으로 이를 따로 반영한다.
  선택지가 올바르게 생성된다면 문제될 것은 없어 보이며, 역으로 관련 문제가 나타난다면 선택지 생성 과정 또한 손봐야 할 것이다.
  - 계속하여 호출되는 함수들을 최적화시킬 수 있을 듯하다.

## 2026-11-19 (목)
### 이재민
- 작업: 다중공격·회전 방패·대시 구현 및 증강 선택 결과와 실제 능력 연결 (11/18~11/20 통합)
  - 클라이언트(Client)
    - 방패 상태를 UDP로 수신하고, 소유 플레이어 ID와 방패 번호를 기준으로 생성·갱신·제거
    - `Shield`의 위치·회전 보간과 `ShieldRenderer`를 연결하고, 전용 `shield.obj` 모델 추가 및 크기 조정
    - 서버의 방패 충돌박스를 선으로 표시하는 테스트 코드를 추가한 뒤, 확인 후 관련 메시지·코덱·수신·렌더링 코드 제거
    - 증강 선택지 저장·수신·송신·적용을 `UpgradeType` 기준으로 변경하고, 서버와 최대 단계 및 UI 이름·아이콘 매핑 통일
    - 8~10레벨 보상 선택지의 레벨 복원 오류 수정. 교체 과정에서 보존했던 기존 코드 주석 정리
    - 왼쪽 Shift를 누르면 `ClientNet::RequestDash()`로 TCP 대시 요청 전송. 길게 눌러도 한 번만 요청하고, 키를 떼면 다시 입력 가능
    - Shift와 WASD를 함께 사용할 때 대문자로 들어오는 입력도 정상 처리하도록 변경
  - 서버(Server)
    - 다중공격 1·2·3단계에서 클릭 한 번에 2·3·4발을 발사하도록 구현
    - `PendingBurst`로 후속 포탄을 2틱 간격으로 생성하고, 발사 쿨타임은 요청당 한 번 적용. 발사자나 표적이 유효하지 않으면 남은 연사 취소
    - 회전 방패 1·2·3단계에서 2·3·4개를 탱크 주변에 등간격으로 배치하고, 공전하면서 앞면이 바깥쪽을 향하도록 회전
    - `ShieldState`에 표시용 위치·회전과 판정용 OBB를 보관하고 함께 갱신. 표시용 상태는 `BroadcastShieldState()`로 UDP 전송
    - 방패와 몬스터 충돌 시 피해를 적용하고, 같은 플레이어가 같은 몬스터를 연속 타격할 때 약 0.5초 간격 적용
    - 적 원거리 탄의 이동 경로와 방패 OBB를 검사해 탱크보다 방패에 먼저 닿으면 탄을 제거하고, 기존 `Despawn` 이벤트로 통지
    - `MovementSystem`에 대시 시작 조건 검증과 이동·종료 처리 구현. 시작 시 방향을 고정하고, 지형·맵 경계에 막히거나 거리를 소진하면 종료
    - TCP 대시 요청을 `GameServer → ServerWorld → MovementSystem::TryStartDash()`로 연결. 게임 중인 참가자만 요청할 수 있으며, 사망·증강 0단계·대시 진행 중이면 거절
    - 대시 입력 테스트를 위해 쿨타임을 0초로 설정하고, 종료 즉시 충전을 회복하도록 처리
    - `GrantUpgrade()`에서 선택한 단계를 다중공격·방패·대시 및 공격력·속도·체력 setter에 연결
    - 공격력·최대 이동 속도·최대 체력을 단계별 수치표에서 적용하고, 체력 강화 시 최대 체력 증가분만큼 현재 HP 회복
    - 포탄 피해량과 일반 이동 속도가 탱크별 스탯을 사용하도록 변경. 증강을 강제로 지정하던 테스트 코드 제거
    - 플레이어 기본 이동 속도와 몬스터 종류별 이동 속도 조정
  - 공용(Shared)
    - 방패 상태용 `ShieldPose`·`ShieldSnapshot`, `msg_ShieldState`와 UDP 인코딩·디코딩 추가
    - `CollisionTypes.h`에 중심·회전축·반크기를 보관하는 `OrientedBox` 추가
    - `UpgradeType`을 `GameTypes.h`에서 공용으로 사용하도록 정리
    - `RulesConfig.h`에 공격력·속도·체력의 0~4단계 최종 수치표와 최대 단계 정의
    - 기존 행동 enum 끝에 `action_dash`를 추가하고, 기존 2바이트 `msg_ActionRequest` 코덱으로 대시 요청·거절 처리

- 브랜치 / PR: `feature/jm-augment-effects`, PR 미정
  - 관련 커밋: `3d158d3` ~ `842c409`, 이후 대시 입력 연결 및 주석 정리 작업 포함

- 검증:
  - 방패의 적 투사체 차단 테스트 후 고정 배치와 충돌박스 표시용 테스트 코드 제거
  - 증강 선택 → 단계 증가 → 실제 능력 적용 및 왼쪽 Shift → 서버 대시 요청 경로를 소스에서 확인

- 문제·메모:
  - **[계획서 변경 필요] RulesConfig 구성 변경** — 외부 설정 파일을 읽는 방식에서 `RulesConfig.h`에 단계별 수치와 규칙을 직접 작성하는 방식으로 변경
  - **[계획서 변경 필요] Dash 처리 위치 변경** — `CombatSystem`에서 담당하도록 한 대시 시작 검증·이동·종료 처리를 `MovementSystem`에서 담당하도록 변경
  - 체력 업그레이드 기능 추가에 따라 체력 UI 변경 필요. 현재 최대 체력을 100으로 고정해 표시하며, 강화로 회복된 현재 HP와 최대 체력의 클라이언트 반영도 연결 필요
  - 시간 계산 불일치: 20초 선택 대기 설정에 `60 × 시간`을 사용하므로, 현재 30Hz에서는 실제 대기 시간이 약 40초가 됨. `GAME_TICK_HZ` 기준으로 수정 필요
  - (임시): 대시 쿨타임 0초는 테스트 설정. 단계별 쿨타임 감소·충전 회복과 사용 중 무적 판정은 후속 작업

## 2026-11-20 (금)
### 권정혁
- 작업 — 계획서와 다른 부분 맞추기 (UDP 보관함·증강 제한 시간·클라 모듈 정리) + 11/20 일정 (대시 충전·스탯 표시, 최대 HP)
  - 한 줄 요약: UDP 상태 패킷을 송신까지 최신값 보관함으로 바꾸고, 증강 선택 제한 시간 버그를 고치고, ClientApp 에 흩어져 있던 그리기·연출을 계획서 이름(SceneRenderer·EffectSystem·DrawScene)으로 나눴다. 서버가 최대 HP·대시 충전을 알려 주고, 화면에 대시 충전 칸과 증강 단계·능력치 패널을 그린다
  - 1) UDP 송수신 모두 최신값 보관함 (`[#1]`, 계획서 5장과 같아짐)
    - 전에는 받는 쪽만 보관함(`stateBox`), 보내는 쪽은 큐(`sendQueue`)였음
    - `UdpChannel::sendBox` 추가: 상태 패킷(INPUT·POSE·몬스터·투사체·방패)은 키별 최신 1개만, 제어 패킷(UDP_BIND 등)은 계속 큐
    - 송신 키 = `UdpStateKey(종류, UdpTargetDiscriminator(받는 사람 clientId, 개체 ID))` → 같은 몬스터라도 받는 사람마다 칸이 따로 있음
    - UDP 스레드(서버·클라 모두): 제어 큐 → 상태 보관함 순서로 꺼내 `SendOne()`. 보관함 잠금은 꺼내는 동안만, `sendto` 는 잠금 밖
  - 2) 증강 선택 제한 시간 (`[#2]`)
    - `60 × 20초` 로 계산 → 30Hz 서버에서 실제 약 40초. `GAME_TICK_HZ × 10초` 로 수정 (계획서 10초)
  - 3) 클라 모듈 정리 (`[#3]`~`[#5]`, 동작은 그대로 두고 위치만 옮김)

    | 계획서 이름 | 지금 코드 | 맡는 일 |
    |---|---|---|
    | `ClientApp::DrawScene()` | `Display()` 에서 이름 변경 | 화면 상태(타이틀·로비·플레이·결과)별로 무엇을 그릴지 고름 |
    | `SceneRenderer::Draw()` | 새 파일 `SceneRenderer.h/.cpp` | 3D 월드: 조명·하늘색 → 지형 → 탱크·방패 → 몬스터 → 원거리 탄·경험치구 → 포탄·파티클 → 보스·스테이지·얼음 → 하늘. 원거리 탄·방패 모델 소유, `[그리기]` 구간 측정 |
    | TankView 역할 | `SceneRenderer` | 다른 플레이어 탱크 생성·위치 따라가기·포탑 조준 (`ClientApp` 에서 옮김) |
    | `EffectSystem` | `CombatEffects` 에서 이름 변경 | `ApplyEvents()`: 사건별 파티클·포신 반동·레벨업 효과 (`ProcessCombatEffects` 에서 옮김, 색·개수 값 그대로) |
    | `UIRenderer` | `UserInterface.cpp` 전역 함수 (그대로) | HP·경험치·대시·스탯·증강 선택지 |

    - `DrawPlay()` 는 그리기만: 프레임 시간(`gDeltaTime`)·판 경과 시간·보스 집결 시작·전원 사망 실패 판정(`CheckRoundFailed()`)은 `UpdatePlay()` 로
    - 증강 사건(PlayerSelection·PlayerUpgrade)은 UI 라 `ClientApp::HandleUpgradeEvent()` 에 남김
  - 4) 작은 버그 (`[#3]`)
    - `Init()` 의 `return true;` 뒤에 있어 실행되지 않던 `LvlUpUI_Init()`
    - `m_rangedBulletRenderer.Init()` 조건에 `!` 가 빠져 모델을 잘 읽어도 실패 로그
    - `m_uInput` 초기값 없음
  - 5) 최대 HP·대시 충전 알림 (`[#6]`)
    - 새 사건 2종 (`CombatEventKind` 끝에 추가, 메시지 형식·길이 변화 없음)

      | 종류 | targetType | targetId | sourceId | value | 보내는 때 |
      |---|---|---|---|---|---|
      | `PlayerHp` | Player | playerId | 최대 HP | 현재 HP | 최대 HP 가 바뀔 때 (체력 강화) |
      | `PlayerDash` | Player | playerId | 최대 충전 수 | 남은 충전 수 | 충전·최대 충전이 바뀔 때 (사용·회복·대시 증강) |

    - `ServerWorld::CollectPlayerStatusEvents()`: 틱 끝에 지난번 보낸 값과 비교해 바뀐 것만 (TCP 요청 처리 중 바뀐 것도 다음 틱에 잡힘). 판 첫 틱에 기준값 한 번
    - `COMBAT_EVENT_KIND_LAST` 상수: `EventCodec` 의 "모르는 종류" 검사가 이 값을 씀 → **사건 종류를 추가하면 이 상수도 같이 바꿀 것**
  - 6) 대시 충전·스탯 표시, 최대 HP (`[#7]`, 11/20 일정)
    - `ClientWorld`: `WorldPlayer` 에 `maxHp`·`dashCharges`·`dashMaxCharges`
    - HP 바: 최대 HP 를 100 고정 → 서버 값 (체력 강화 후 `HP: 125 / 125`)
    - `DrawDashCharges()`: HP 글자 위 `DASH [Shift]` + 충전 칸 (남은 것 하늘색, 쓴 것 어둡게, 대시 증강 전에는 안 보임)
    - `DrawStatPanel()`: 오른쪽 아래 6줄 — 멀티샷(발 수)·방패(개수)·대시(충전 수)·공격력·체력(최대 HP)·속도 + `Lv 현재/최대`. 0단계 회색, 최대 단계 금색. 공격력·속도 숫자는 `RulesConfig.h` (서버와 같은 표)
- 브랜치 / PR — `feature/jh-plan-align` (커밋 `a9c73e1` ~ `a1c641b`, `[#1]`~`[#7]`), PR #번호
- 검증

  | 항목 | 방법 | 결과 |
  |---|---|---|
  | 빌드 | Debug 솔루션 전체 (커밋마다) |✅|
  | UDP 보관함 | 2~3인 접속, 이동·몬스터·적 탄·방패 표시, `[보간]` 버퍼 부족 |✅|
  | 증강 제한 시간 | 선택지가 뜬 뒤 입력 없이 약 10초 → 무작위 선택, 밀린 선택지가 이어서 뜸 |✅|
  | 연출 (EffectSystem) | 포구 섬광·반동·포탄·명중/처치/피격/사망·구슬 획득·레벨업 효과가 전과 같음 |✅|
  | 그리기 (SceneRenderer) | 혼자 하기·서버 판 모두 하늘색 변화·지형·탱크·몬스터·탄·구슬 같음, `[SceneRenderer] [그리기]` 로그 |✅|
  | 다른 플레이어 탱크 | 생성·따라 움직임·포탑 조준·반동, 전원 사망 → 실패 화면 |✅|
  | HP·대시 알림 | 서버 로그 `HP: ... / 최대 125`, `대시 충전: 1 / 2` → `2 / 2` |✅|
  | 대시·스탯 UI | 대시 증강 후 충전 칸, Shift 로 1칸 어두워졌다 회복, 스탯 패널 숫자 |✅|
  | 경험치 바 | 서버 `p` 값과 화면 `Lv·XP` 같음 |✅|
- 팀원이 알아 둘 것
  - **이재민 (대시 J02)**: `TankDashState::cooldownRemainingSeconds` 를 `EndDash()` 에서 정하기만 하고 **줄이는 곳이 없음**. 지금은 쿨타임 0초라 바로 충전이 차서 문제가 안 보이지만, 쿨타임을 0보다 크게 하면 `TryStartDash()` 가 계속 거절됨 → 매 틱 줄이고 0 이 되면 충전을 채우는 처리 필요. 충전이 바뀌면 `PlayerDash` 사건은 자동으로 나감
  - **신승민 (코덱)**: 사건 종류를 추가할 때 `GameTypes.h` 의 `COMBAT_EVENT_KIND_LAST` 도 같이 바꿀 것
  - 클라 그리기 코드 위치가 바뀜: 3D 는 `SceneRenderer.cpp`, 연출은 `EffectSystem.cpp`, 2D UI 는 `UserInterface.cpp`. `ClientApp::DrawPlay()` 에는 그리기 순서만 남음
- 문제·메모
  - **[계획서 변경 필요] UIRenderer** — 계획서 6장의 `UIRenderer` 클래스 대신 `UserInterface.cpp` 전역 함수를 그대로 씀 (역할은 같음)
  - **[계획서 변경 필요] 입력·위치 주기** — 계획서 UDP 입력 20Hz·위치 10Hz → 실제 입력 약 30Hz·위치 30Hz (11/17 끊김 수정 때 변경)
  - 실패 판정은 아직 클라가 함 (`CheckRoundFailed`). 서버 승패 판정·GAME_RESULT 는 11/26 일정
  - 대시 쿨타임 진행 표시는 서버 쿨타임 처리 뒤에 추가 예정
  - 서버 `Tank.h` 가 BOM 없는 UTF-8 → MSVC 가 cp949 로 읽어 한글 주석이 깨져 보임 (코드에는 영향 없음, 다음에 BOM 으로 다시 저장 권장)


## 2026-11-24 (화)
### 이재민

- 작업: 서버 보스 시스템·공격 패턴 구현 및 클라이언트 상태 동기화
  - 클라이언트(Client)
    - 기존 보스를 `LocalBoss`로 변경하고, 서버 상태를 표시하는 `Boss`와 `BossRenderer` 추가
    - TCP 생성 사건으로 보스를 생성하고, UDP로 받은 위치·회전을 보간하며 서버 크기를 적용해 렌더링
    - 플레이어 포탄 연출이 대상 종류와 ID를 사용해 보스도 추적하도록 변경
    - `CageRenderer`에서 기존 `stage.obj`를 서버가 전달한 중심·크기에 맞춰 붉은 반투명으로 표시. 생성·삭제와 GL 자원 해제를 `SceneRenderer`에 연결
    - `BossHp` 수신 시 최대 HP부터 적용한 뒤 현재 HP를 갱신하고, 보스 체력 UI가 `ClientWorld`의 보스 값을 사용하도록 변경

  - 서버(Server)
    - `Boss`·`BossSystem`을 추가하고, `ServerWorld`에 보스 소유와 틱 갱신·라운드 초기화 연결
    - 몬스터 집결·흡수에 따른 보스 생성과 크기·현재/최대 HP 증가 구현
    - 보스의 대상 선택·추적·지형 이동과 기본 접촉 공격을 연결하고, 플레이어 포탄·방패가 보스에게 피해를 주도록 처리
    - 준비·실행·회복 단계와 패턴별 쿨타임을 관리하고, 월드에서 공격 요청을 실행 담당 시스템에 전달
    - 투척 패턴으로 몬스터를 생성하도록 연결하고, 투척 대상 종류를 4종으로 확장
    - 빙결 패턴은 지정한 플레이어를 추적하는 얼음탄으로 구현. 명중 시 이동·점프·대시·발사를 제한하고, 공중에서도 수직 이동을 정지하도록 처리
    - 케이지는 동시에 하나만 생성하며, 지정된 플레이어의 일반 이동·대시가 XZ 경계를 넘지 못하도록 처리. 생성·만료를 TCP 사건으로 전달
    - 흡수된 몬스터의 `Despawn` 사건을 등록해 클라이언트에 잔상이 남던 문제 수정
    - 틱 마지막에 보스의 현재·최대 HP를 비교해 변경된 경우만 전송. 흡수·피해·HP 0을 반영하고 생성 당시 값의 중복 전송 방지

  - 공용(Shared)
    - 보스 UDP 상태 메시지에 위치·회전·크기 인코딩·디코딩 연결
    - `BossSpawn`에 크기·현재/최대 HP를 담고, `CageSpawn`에 대상 플레이어·영역 크기를 담도록 전투 이벤트 확장
    - `BossHp`에 현재·최대 HP를 전달하는 코덱 추가. 사건 크기는 각각 `BossSpawn` 46바이트, `CageSpawn` 50바이트, `BossHp` 38바이트
    - 사건별 직렬화 크기를 기준으로 TCP 본문 제한 안에서 묶어 보내도록 처리하고, 잘못된 값과 잘린 본문 검사 추가
    - 기존 enum 번호를 유지하고 새 사건 종류를 마지막에 추가

- 브랜치 / PR: `feature/jm-boss-system`, PR 미정
  - 관련 커밋: `be7577e` ~ `15b6175`

- 검증:
  - 소스에서 보스 생성·위치 수신·보간·렌더링과 HP 송수신·UI 연결 확인
  - 흡수 몬스터 삭제 사건과 케이지 생성·만료·이동 경계 처리 경로 확인

- 문제·메모:
  - **[계획서에 내용 추가 필요] 보스 공격 패턴의 역할 분리**
    - `BossSystem`에서 사용할 공격 패턴을 결정하고 실행 요청을 등록
    - `ServerWorld`가 `TakeAttackRequests()`로 요청을 꺼내 담당 시스템에 전달
    - 몬스터 던지기는 `MonsterSystem`에서 구현
    - Freeze·Cage는 `CombatSystem`에서 구현
    - 기존 계획서는 BossSystem 에서 모두 다 처리하는것처럼 제시되어있음
  - **[계획서 변경 예정]** 보스 집결 시작 기준 시간을 180초로 변경할 예정. 현재 코드의 시간 설정도 변경 필요
  - 보스 처치 후 승리 전환과 처치 연출은 후속 연결 필요

## 2026-11-24 (화)
### 권정혁
- 작업 — 새 모델 교체 (에셋 선정팩) + 11/24 일정 (사망·부활 표시, 아이템·치유·부활 연출, 보스 연출, 빙결 표시)
  - 한 줄 요약: 탱크·보스·몬스터·탄·방패를 새 모델로 바꾸고 모델의 재질색을 그대로 쓰게 했다. 이재민 보스 작업(main)을 머지한 뒤 보스 재질색을 다시 연결하고, 사망 탱크 잔해색·부활 버그 수정, 아이템·치유·부활·별·보스 연출을 나누고 키웠다. 서버가 빙결을 알려 주는 `PlayerFreeze` 사건을 추가해 얼음탄·얼은 탱크를 화면에 표시한다
  - 1) 모델 교체 (`[#1]`~`[#5]`, `C:\Dev\텀프로젝트\에셋\TankSurvivors_게임적용_선정팩` 가이드대로. 소리·울타리는 제외)

    | 대상 | 모델 | 비고 |
    |---|---|---|
    | 탱크 4부품·보스·바닥 | `tank_bottom/mid/top/barrel.obj`, `boss.obj`, `grass.bmp` | 같은 이름으로 교체 (`[#1]`) |
    | 네트워크 몬스터 4종 | `monster_melee/ranged/heavy/dash.obj` | `GetSharedMonsterMesh(type)` 종류별 공유 모델, 종류가 바뀌면 다시 고름 (`[#2]`) |
    | 플레이어 포탄·파편 | `player_bullet.obj`, `particle.obj` | 포탄은 날아가는 방향으로 회전 (`[#4]`) |
    | 적 탄·경험치 결정 | `enemy_bullet.obj`, `xp_orb.obj` | 경험치 결정은 모델 색 대신 기존 경험치량별 색 유지 |
    | 회전 방패 | `shield.obj` | `[#5]` |

  - 2) 모델 재질색 (`[#3]`)
    - `<모델>.materials.json` = `{object, firstIndex, indexCount, color}` 목록. `LoadMaterialRanges()` 가 읽어 같은 색 구간을 합치고 범위를 검사, `DrawMaterialRanges()` 가 구간마다 색을 바꿔 그림
    - 탱크·보스·몬스터·포탄·적 탄·방패가 재질색 사용. 피격 깜빡임·대시 경고·빙결·별·잔해 같은 **상태 효과만 한 색으로 덮음** (`TankPart::m_tintOverride`)
    - 포구 위치를 새 포신 길이에 맞춤 (`barrelLen` 1.36, `MUZZLE_HEIGHT` 0.70)
  - 3) main 머지 후 보스 재질색 (`[#6]`)
    - 보스가 `Boss`(서버 데이터)·`BossRenderer`·`LocalBoss`(혼자 하기)로 나뉘어 재질색 연결이 끊김 → `BossRenderer`·`LocalBoss` 가 `boss.materials.json` 으로 그림
    - 머지 충돌: `SceneRenderer.cpp` 는 양쪽 초기화·해제를 합침, `Boss.*` 는 main 기준
  - 4) 사망·부활 표시 (`[#7]`)
    - 버그: `PlayerRevive` 를 받아도 `alive` 가 false 로 남아 부활한 사람이 계속 죽은 것으로 판정 → `alive = (hp > 0)`
    - 죽은 탱크는 잔해색(어두운 회색)으로 표시 (`Tank::SetNetDead`, `TankPart::SetWreckColor`)
  - 5) 아이템·치유·부활·별 연출 (`[#8]`)

    | 사건 | 연출 |
    |---|---|
    | `ItemPickup` | 흰 섬광 + 아이템별 색 (하트 분홍 / 앙크 금색 / 별 무지개) |
    | `PlayerHeal` | 분홍 빛이 위로 솟음, 다른 사람이 발동했으면 발동한 사람에게도 작게 (초록 탱크라 초록 대신 분홍) |
    | `PlayerRevive` | 흰 빛기둥 + 금색 솟는 빛 + 금색 고리 |
    | `PlayerBuff` | 별 시작 무지개 조각, 끝 회색 연기 |

    - `EffectSystem`: 중력 없이 솟는 `SpawnRising()`, 6색 `SpawnRainbow()` 추가. 전체 파편 크기 1.6배(`PARTICLE_SIZE`)
  - 6) 보스 연출 (`[#9]`) — 크기는 보스 크기에 비례 (`max(1, 크기 × 0.5)`)
    - 등장(`BossSpawn`): 보라 폭발 + 솟는 빛 / 명중(`MonsterHit` 대상 보스): 주황·보라 조각을 크게 / 처치(`BossHp` 0): 노란 섬광·주황 불꽃·보라 파편·회색 연기, 보스마다 한 번만
  - 7) 빙결 표시 (`[#10]`, 공용·서버·클라)
    - 새 사건 `PlayerFreeze` (`CombatEventKind` 끝에 추가, 번호 24, 추가 본문 없음 → 코덱 수정 없이 `COMBAT_EVENT_KIND_LAST` 만 변경)

      | 종류 | targetType | targetId | sourceId | value | 보내는 때 |
      |---|---|---|---|---|---|
      | `PlayerFreeze` | Player | playerId | 얼음탄을 쏜 보스 ID | 남은 빙결 시간(초) | 얼음탄이 탱크에 명중해 빙결이 걸릴 때 (`CombatSystem`) |

    - `EnemyFire` 의 value 에 탄 종류를 실음 (0 일반, 1 얼음탄)
    - 클라: `ClientWorld` 가 "받은 시각 + 빙결 시간"을 저장해 스스로 풂 (서버는 끝 사건을 보내지 않음). 부활·새 판이면 지움
    - 탱크 색 우선순위: 사망(잔해) > 빙결(얼음색) > 별(무지개) > 재질색
    - 얼음탄은 5배 크기의 흰빛 하늘색으로 회전하며 그림, 얼면 하늘색 얼음 조각 + 흰 서리
- 브랜치 / PR — `feature/jh-asset-boss-view` (`feature/jh-asset-models` 에서 이름 변경, 커밋 `8e45206` ~ `d19b09e`, `[#1]`~`[#10]`, 머지 `c2b5da5`), PR #번호
- 검증

  | 항목 | 방법 | 결과 |
  |---|---|---|
  | 빌드 | Debug 솔루션 전체 (커밋마다) |✅|
  | 모델·재질색 | 탱크·보스·몬스터 4종·포탄·적 탄·방패가 새 모델과 모델 색으로 보임, 상태 효과 때만 한 색 |✅|
  | 경험치 결정 | 기존 경험치량별 색 유지 |✅|
  | 머지 후 보스 | 서버 보스·혼자 하기 보스 모두 재질색 |✅|
  | 사망·부활 | 죽으면 잔해색, 부활하면 원래 색 + 전원 사망 판정 정상 |✅|
  | 아이템·치유·부활·별 연출 | 아이템별 색 구분, 분홍 치유가 초록 탱크 위에서 잘 보임 |✅|
  | 보스 연출 | 등장·명중·처치 연출, 처치 폭발 한 번 |✅|
  | 빙결 | 얼음탄 크기·색, 얼은 탱크 얼음색·서리, 시간이 지나면 원래 색, 다른 플레이어 화면에서도 보임 |✅|
- 팀원이 알아 둘 것
  - **전원 (프로토콜)**: `PlayerFreeze` 사건이 추가됨 → **서버·클라를 같이 새로 빌드**해야 함 (예전 클라는 모르는 종류로 보고 사건 묶음 전체를 버림)
  - **이재민 (`CombatSystem`)**: 얼음탄 명중의 `SetFreezeDuration` 바로 뒤에 `PlayerFreeze` 를 보내고, `TryCreateBossIceProjectile` 의 `EnemyFire` 에 `value = 1` 을 넣음. 빙결 시간·명중 판정 로직은 그대로
  - 모델 색을 바꾸려면 코드가 아니라 `Client/Assets/Models/<모델>.materials.json` 의 color 를 고치면 됨. 상태 효과 색은 `TankPart.cpp` (`SetFrozenColor`·`SetWreckColor` 등)
- 문제·메모
  - 빙결은 클라가 받은 시각 기준으로 풀어서 지연만큼(약 0.1초) 서버와 어긋날 수 있음
  - 혼자 하기(로컬) 포탄은 아직 예전 `bullet.obj`
  - 보스 공격 예고 표시는 이번 범위에서 제외. 보스 처치 후 승리 화면 전환은 11/26 이재민 일정


## 2026-11-26 (목)
### 이재민

- 작업: 서버 게임 종료 판정·로비 복귀 및 참가자 퇴장 처리
  - 클라이언트(Client)
    - 온라인 플레이의 전원 사망 판정을 서버로 이동하고, 서버가 보낸 `state_gameover`는 Failure, `state_gameclear`는 Clear 화면으로 전환
    - 종료 시 입력·증강 선택 UI·전투 효과를 정리하고 마우스 고정을 해제
    - 결과 화면에서 Space를 누르면 타이틀로 이동하던 동작을 Lobby로 변경
    - `Despawn` 수신 시 `WorldPlayer`와 방패를 제거하고 렌더러의 원격 탱크도 삭제
  - 서버(Server)
    - `UpdateGame()`에서 전원 사망과 보스 처치를 판정하고, `EndRound()`에서 게임 결과를 TCP로 전송
    - 종료된 판에서는 월드 갱신과 입력·행동 요청을 차단
    - 접속 종료 시 해당 Tank를 제거하고 남은 참가자에게 플레이어 `Despawn` 사건 전달
    - [버그 수정] 게임 종료 후 세션이 InGame에 남아 READY가 거절되던 문제 해결. 월드를 초기화하고 참가자를 Lobby로 전환한 뒤 준비·ACK 상태를 해제하고 로비 목록 전송
    - [버그 수정] 게임 중 전원이 나가면 이전 라운드 정보가 남아 새 참가자의 시작을 막던 문제 해결. 마지막 참가자 퇴장 시 월드와 라운드 참가자 정보를 초기화
    - [버그 수정] BASELINE_ACK 대기 중 한 명이 나가면 삭제된 세션의 ACK를 계속 기다리던 문제 해결. 기존 BASELINE을 취소하고, 준비된 참가자가 2명 이상 남으면 새 baselineId로 초기 상태를 다시 전송
    - [버그 수정] 미준비 참가자가 나간 뒤 남은 전원이 READY여도 자동으로 시작되지 않던 문제 해결. 퇴장 처리 후 시작 조건을 다시 확인하도록 변경

- 브랜치 : `feature/jm-game-result`, PR #32
  - 관련 커밋: `5c68f05`, `cc18af7`, `50f84bb`, `f706f2c`, `5a71f69`, `6f7e622`

- 검증:
  - 서버 결과 통지 → 결과 화면 전환 → 로비 복귀와 참가자 퇴장 정리 경로를 소스에서 확인
  - 디버거에서 몬스터 상태의 틱을 새 판 시작 틱보다 작게 변경해, 생성·갱신 전에 거절되는 것을 확인
  - 실제 지연 UDP를 이용한 재현과 전체 재시작·퇴장 시나리오의 실행 결과는 추가 기록 필요

- 문제·메모:
  - [다음 작업자 참고] `SceneState::Failure`와 `SceneState::Clear`의 UI를 게임 통계 표시로 교체하면 됨. 결과 수신에 따른 씬 전환과 Space(임시)로 Lobby에 복귀하는 흐름은 연결되어 있으므로 씬 전환 로직은 변경할 필요 없음 (전환 입력은 변경)
  - [버그 수정] 재시작 직후 이전 판의 늦은 UDP로 몬스터가 다시 생성될 수 있던 문제 보완. BASELINE에 `m_startServerTick`을 추가하고, 시작 틱보다 오래된 플레이어·몬스터·보스·방패·투사체 상태를 거절
  - BASELINE 본문이 4바이트 증가해 인코딩·디코딩과 수신 길이 검사를 수정. `PROTOCOL_VERSION`을 1에서 2로 올렸으므로 서버·클라이언트를 같은 버전으로 빌드해야 함
  - [미해결] 같은 판에서 퇴장한 플레이어의 방패가 늦은 UDP로 다시 나타날 수 있음. 방패 반영 전 소유자가 현재 플레이어 목록에 존재하는지 검사 필요
  - [미해결] TCP 송신 큐가 가득 차면 시작·종료 통지가 버려질 수 있음. 제어 메시지의 큐 등록 실패 확인과 재시도 처리 필요
  - [계획서 변경 필요] 포탑 회전은 현재 클라이언트의 `SceneRenderer`에서 처리함. 계획서 4장 ‘서버 1틱 흐름’ 표의 서버 `CombatSystem` 처리 설명을 실제 구조에 맞게 변경해야 함


## 2026-11-27 (금)
### 권정혁
- 작업 — 결과 통계(서버) + 시안 UI 5개 화면(결과·전투 HUD·메인·로비) + TCP 송신 큐 유실 수정
  - 한 줄 요약: 11/25 결과 통계가 main 에 없어 서버가 사건을 세어 `PlayerResult` 로 보내게 하고, `TankSurvivors_UI_Concept` 시안(PNG 5장 + 프롬프트)대로 메인·로비·전투 HUD·클리어·실패 화면을 런타임 값으로 그렸다. 한글은 GDI(맑은 고딕) 글자 텍스처로 표시한다. 이재민이 남긴 "TCP 송신 큐가 가득 차면 통지가 버려짐" 문제를 고쳤다
  - 1) 결과 통계 (`[#1]`, 공용·서버)
    - 새 사건 `PlayerResult` (`CombatEventKind` 끝, 번호 25). 판이 끝날 때 남은 플레이어마다 1개, **결과 통지(`GAME_STATE_CHANGE`) 바로 앞**에 같은 TCP 로 보냄 → 클라는 통계를 받은 뒤 결과 화면으로 전환
    - 기본 34바이트 + 추가 19바이트 = 53바이트. value = 판 진행 시간(초)

      | 값 | 세는 방법 (`ServerWorld::CollectRoundStats`, 매 틱 이번 틱 사건만 봄) |
      |---|---|
      | kills | `MonsterKill` 의 sourceId |
      | xp · level | 마지막 `PlayerXp` (value · sourceId) |
      | orbs | `DropPickup` 횟수 |
      | items | `ItemPickup` 횟수 |
      | deaths | `PlayerDead` 횟수 |
      | damageTaken | `PlayerHit` 직전 HP − 남은 HP (치유·부활·최대 HP 사건으로 기준 HP 갱신) |

    - 이미 만들어진 사건을 세기만 해서 전투·획득 시스템 코드는 그대로, 클라가 받은 사건과 숫자가 같다. 중간에 나간 사람은 탱크가 없어 빠짐. 서버 콘솔에 `결과 통계 player=…` 로그
  - 2) UI 도구 (`[#2]`, `UiKit.h/.cpp`)
    - 설계 좌표 1920×1080(왼쪽 위 원점)에 그리고 창 크기에 맞춰 늘림 → 시안에서 잰 위치를 그대로 사용
    - 한글: GDI 로 문자열을 그려 텍스처로 캐시(최대 400개, 오래 안 쓴 것부터 지움). 기존 GLUT 비트맵 글꼴은 영문만 됨
    - 버튼: 그릴 때 영역 등록 → 클릭 때 `UiHitTest`. 창 크기를 바꿔도 클릭 위치가 맞음
    - 한글 문자열은 UTF-8 파일(`UiScreens.cpp`)에만 둠 (`ClientApp.cpp` 는 cp949)
  - 3) 화면 (`UiScreens.h/.cpp`). 배경은 시안 PNG 를 1920×1080 BMP 로 바꾸고, 그림에 박힌 예시 값·버튼·패널을 지운 뒤 런타임 값으로 다시 그림

    | 커밋 | 화면 | 내용 |
    |---|---|---|
    | `[#2]` | 클리어·실패 | 같은 위치의 기록 패널(플레이/생존 시간·처치한 적·도달 레벨) + 복귀 버튼. 결과 확정(`EndPlay`) 때 한 번 저장 → 기다려도 값이 그대로, 다음 판 시작에 초기화. 버튼과 Space 같은 동작: 서버 판이고 연결이 살아 있으면 **로비로**, 아니면 **메인으로**. Q 종료 유지 |
    | `[#3]` | 전투 HUD | 왼쪽 아래 HP(초록), 아래 가운데 레벨·현재 구간 XP(청록), 오른쪽 아래 대시(주황, 0이면 "충전 중", 증강 전 "대시 없음"), 위 가운데 보스 HP·%(살아 있을 때만), 왼쪽 위 타이머. 화면 가운데는 비움. 최대값 0 이어도 그림. 증강 능력치 패널은 대시 패널 위로 이동 |
    | `[#4]` | 메인 | 클릭 메뉴(게임 시작·설정·종료) → 작전 준비(닉네임·서버 연결 상태·오류 안내·로비 참가·혼자 플레이·뒤로) / 조작 안내(실제 키 목록, 지원 옵션이 없어 '설정'을 조작 안내로 구성). Enter·Space·Esc 단축키 제거. 시작부터 커서 표시 |
    | `[#5]` | 로비 | 인원수 n/3, 격납고 3칸에 닉네임·준비 상태, 내 칸 '나'(호스트 정보 없음), 빈 칸 '참가 대기'. 큰 버튼과 R/Enter 가 같은 `ToggleReady`. 접속·UDP 연결 전에는 버튼 비활성 |

    - 결과 화면 값의 출처: 시간 = 서버 팀 시간(판 시작 ~ 결과 확정), 처치·레벨 = 서버가 보낸 **내** 통계("처치한 적", 팀 합계 아님)
    - 생략한 행: 혼자 하기는 처치 수·레벨을 세는 곳이 없어 시간만 표시. 멀티에서 통계가 오지 않으면 레벨은 내 플레이어 값, 처치 수는 출처가 없어 생략
    - 같이 고침: `OnReshape` 에 `glViewport` 가 없어 창 크기를 바꾸면 화면 일부만 그려지던 문제
  - 4) TCP 송신 큐 유실 (`[#6]`, `GameServer`)
    - 원인: 송신 큐(256개)가 가득 차면 `SendToClient` 가 요청을 로그만 남기고 버림 → 사건 묶음·결과 통지가 빠질 수 있음
    - 수정: 버리지 않고 메인의 대기열(`m_pendingSends`)에 보관, 매 틱 시작·종료 직전에 순서대로 다시 큐에 넣음. 대기열이 남아 있으면 새 요청도 뒤에 붙여 순서 유지. 2048개(약 1MB) 초과일 때만 버리고 로그
- 브랜치 / PR — `feature/jh-result-screen`, 커밋 `d8530d8`(`[#1]`), `3a84a06`(`[#2]`), `88f681f`(`[#3]`), `7809071`(`[#4]`), `e251f47`(`[#5]`), `c027c0e`(`[#6]`), PR #번호
- 검증

  | 항목 | 방법 | 결과 |
  |---|---|---|
  | 빌드 | Debug 솔루션 전체 (커밋마다) |O|
  | 결과 통계 | 2인 전멸 → 서버 로그 `결과 통계` 와 실패 화면 값 비교 |O|
  | 화면 5개 | 한글 표시, 버튼 강조·클릭, 창 크기 변경 후 클릭 |O|
  | LAN 2~3인 | 다른 PC 접속, 로비 준비·출격, 결과 화면, 로비 복귀 후 두 번째 판 | 다음 예비일 (PR 머지 후 팀 전원) |

- 팀원이 알아 둘 것
  - **전원 (프로토콜)**: `PlayerResult` 사건 추가 → 서버·클라를 같이 새로 빌드
  - **신승민 (결과 통계·코덱)**: 11/25 결과 통계를 이 방식(사건 집계 + `PlayerResult`)으로 만들었으니 검토 부탁. 항목 추가는 `PlayerResultData` + `EventCodec` 추가 본문 + `CollectRoundStats`
  - **이재민 (`GameServer`)**: `EndRound` 가 결과 통지 전에 `PushResultEvents` + `BroadcastEvents` 를 부름. 송신 큐 유실은 `m_pendingSends` 로 해결
  - UI 를 고치려면 위치·문구는 `UiScreens.cpp`, 그리기 도구는 `UiKit.cpp`. 배경 BMP 는 `start_image`·`lobby_image`·`clear_image`·`death_image`
- 문제·메모
  - 시안 PNG 4장이 836×470 이라 1920×1080 으로 키운 배경이 약간 흐림 (실패 화면은 1674×940 원본)
  - 로비 큰 버튼은 누르는 순간 출격이 아니라 준비 표시라서 시안의 '출격' 대신 '출격 준비'로 씀. 로비 Esc 종료는 프롬프트에 없어 유지
  - 닉네임은 기존처럼 영문·숫자·_- 만 입력 (GLUT 키 입력으로는 한글 입력기가 안 됨)
  - [미해결, 이재민 메모] 퇴장한 플레이어의 방패가 늦은 UDP 로 다시 나타날 수 있음

## 2026-11-30 (월)
### 권정혁
- 작업 — 혼자 플레이 서버화 + ESC 메뉴 + 재접속 + PING 단절 감지 + 손실·느린 수신자 시험 + 종료·누수 수정 + 단절 통지 별도 보관
  - 한 줄 요약: 혼자 플레이도 서버 1인 판으로 바꾸고 클라 전용 로컬 게임 코드를 지웠다. 전투 중 ESC 메뉴(게임 재개·로비로 복귀·게임 종료)를 넣고, 판 진행 중 끊긴 플레이어의 탱크·자리를 판이 끝날 때까지 남겨 같은 닉네임으로 다시 들어올 수 있게 했다. 계획서의 단절(PING 시간 초과)·손실·느린 수신자 시험·종료·누수 항목을 진행했다
  - 1) 혼자 플레이 = 서버 1인 판 (`[#1]`)
    - 새 READY 값: `READY_SOLO`(2). 서버 `TryBeginSolo` → `SessionManager::BeginSoloBaseline` 이 그 한 명만 판 명단에 넣고 BASELINE(최소 인원 2 → 1)을 보냄. 이후 흐름(ACK → `state_gamestart`)은 멀티와 같음
    - 메인 '혼자 플레이' → WELCOME·UDP 연결이 끝나면 자동으로 요청 (`m_soloPending`, 안내 "혼자 플레이 준비 중")
    - 삭제: `Bullet`·`LocalMonster`·`LocalBoss`·`Ice`·`Stage`, `MyUtils`/`MyExtern` 의 로컬 스폰·보스·스테이지, 클라 `Tank` 의 로컬 이동·공격·피격·부활. HP·레벨·적은 모두 서버 값
  - 2) ESC 메뉴 (`[#2]`)
    - 전투 중 ESC 로 열고 닫음. Q 바로 종료 삭제 (Q 는 결과 화면에서만 종료)
    - '로비로 복귀' = 끊김과 같게 처리: 서버 `MSG_LEAVE` → `DetachFromRound` (세션은 로비로, 판 명단에는 남음), 탱크 입력 초기화(`ResetInput`) 후 제자리 정지·피해는 받음
    - 설정의 조작 안내를 10줄로 갱신 (ESC 메뉴, Q 는 결과 화면에서 종료). 서버 미연결 안내 문구는 "서버에 연결되지 않았습니다."
  - 3) 재접속 (`[#3]`, 리그 오브 레전드처럼)
    - 판 진행 중 끊기면 `DetachedSeat{playerId, nickname}` 로 자리 보관, 탱크는 `RemovePlayer` 대신 입력만 초기화
    - 같은 닉네임 HELLO → 같은 playerId 로 복귀, 로비 '» 재접속' 버튼(`READY_REJOIN`=3) → 그 사람에게만 BASELINE → ACK 때 `state_gamestart` + 따라잡기 사건 (`ServerWorld::BuildCatchUpEvents`)
    - 따라잡기 사건: 새 사건 `RoundClock`(판 경과 시간)·`PlayerUpgradeLevels`(증강 레벨 3비트씩) + 기존 XP·HP·대시·사망·버프·선택지·구슬·아이템·보스·감옥 생성. `PROTOCOL_VERSION` 4
    - 판이 끝나면 `state_rejoin_closed` 로 버튼을 내리고 자리 정리. 연결 중인 같은 닉네임은 `InvalidName` 으로 거부
  - 4) PING 단절 감지 (`[#4]`)
    - 클라가 1초마다 `msg_Ping`(본문 4바이트 = 보낸 시각) → 서버가 그대로 `msg_Pong`. 클라는 RTT 를 표시
    - 5초(`PING_TIMEOUT_MS`) 동안 TCP 가 안 오면: 서버는 그 연결을 닫음(`CheckPingTimeouts`, 길이 0 닫기 요청은 바로 닫힘), 클라는 연결을 정리하고 메인으로 + "서버 응답이 없어 연결을 끊었습니다…" 안내
  - 5) 손실·느린 수신자 시험 도구 (`[#5]`)

    | 키 | 위치 | 내용 |
    |---|---|---|
    | `l` | 서버 콘솔 | 서버 → 클라 UDP 손실 0 → 10 → 30 → 50% |
    | `F7` | 클라 | 클라 → 서버 UDP(INPUT) 손실 같은 단계 |
    | `F8` | 클라 | TCP 받기 멈춤 (느린 수신자) |

    - `sendto` 직전에 확률로 버림(통신 스레드마다 xorshift 난수), 버린 개수 기록. 스위치는 채널의 `std::atomic`
    - 오른쪽 위 상태 표시 `PING 12ms | TEST UDP LOSS 30% (dropped n) | TEST TCP RECV PAUSED` → 화면 녹화가 곧 시험 기록
  - 6) 종료·누수 수정 (`[#6]`)
    - 창을 닫을 때(`OnClose`, X·메뉴 종료 모두) GL 컨텍스트가 살아 있을 때 해제하도록 정리. 순서: 화면 객체 → 연출 메시 → 다른 탱크·렌더러 → 몬스터 공유 메시 → 내 탱크·카메라·지형·텍스처·셰이더 → 글자 텍스처. 통신 스레드 정리는 그 뒤 `Run()` 의 `m_net.Stop()`
    - 새로 해제하는 것: 다른 플레이어 탱크(`SceneRenderer::Release` 가 `DestroyRemoteTanks`), `EffectSystem::Release`(포탄·파편), `ReleaseMonsterMeshes`(종류별 공유 메시), `ReleaseGameResources`(내 탱크·카메라, 지형·큐브·하늘 버퍼, 텍스처 8개, 셰이더 3개)
    - 셰이더 소스 버퍼(`filetobuf` 의 malloc)를 컴파일 뒤 해제. `make_shaderProgram` 링크 실패 로그가 NULL 포인터에 쓰던 버그 수정
    - **TCP 디코드 누수** (`TcpCodecTryDecode`, 공용): 함수 처음에 `new MsgGeneral` 을 만든 뒤 각 case 가 `pOutput = new …` 로 덮어써서 디코드할 때마다 8바이트가 샜다 (클라: BASELINE·상태 변경, 서버: HELLO·READY·ACK·행동·증강 선택마다). Debug 누수 검사에 8바이트 블록 8개로 나와 찾음 (내용이 vtable 주소 하나 = 멤버 없는 `MsgGeneral`)
    - 서버 로그 `UDP 버림: 등록되지 않은 송신자` 를 같은 주소마다 3초에 한 번, 그동안 버린 개수와 함께 (끊긴 클라의 INPUT 이 1초에 30줄씩 찍혔다)
  - 7) 단절 통지 별도 보관 (`[#7]`, 공용·서버·클라. 계획서: "단절 통지는 유실되지 않도록 별도로 보관")
    - 문제: 클라가 끊기면 서버 TCP 스레드가 감지해 소켓을 정리하고 `NET_DISCONNECTED` 를 수신 큐(256개)에 넣는데, 큐가 가득 차면 `Push` 가 실패해 통지가 버려졌다 → 메인이 단절을 모름 → 세션·월드의 플레이어가 정리되지 않음 (월드 객체는 메인만 지우므로 통지가 꼭 필요)
    - 수정: `TcpChannel::closeBox` (`NetCloseBox`, 용량 제한 없는 잠금 보관함). 연결 하나당 한 번만 생기므로 접속 수 이상으로 늘지 않는다
    - 서버: 매 틱 **수신 큐보다 먼저** `ProcessDisconnects` → `HandleDisconnect`(예전 case 본문). 정리한 clientId 는 10초간 기억해 큐에 남은 그 연결의 사건(접속 통지 포함)을 버림. clientId 는 다시 쓰이지 않아 다른 연결과 섞이지 않음. 세션이 아직 없으면(접속 통지가 큐 뒤쪽) 기록만 하고 끝
    - 접속 통지(`NET_CONNECTED`)도 버리지 않게 `PushForce` (그 연결의 메시지보다 앞에 있어야 해서 같은 큐)
    - 클라: 같은 보관함. 서버가 끊기 직전에 보낸 안내(종료·거절 사유)를 먼저 읽도록 **수신 큐가 빈 뒤에** 처리 (보관함을 먼저 꺼내고 큐를 확인하므로 순서가 뒤바뀌지 않음)
    - 남은 것: 일반 수신 프레임은 지금도 큐가 가득 차면 버려짐 (메인이 틱당 64개 처리, 256개 상한)
    - Debug 실행 때 `_CrtSetDbgFlag(... _CRTDBG_LEAK_CHECK_DF)` (클라·서버 `main`) → 종료 시 남은 메모리를 VS 출력 창에 표시
    - F8 동안은 클라가 PING 송신·시간 초과 검사를 쉼 → 서버 쪽 PING 시간 초과를 확인할 수 있게 (아래 시험 결과 참고)
- 브랜치 / PR — `feature/jh-solo-reconnect`, 커밋 `a6d10b2`(`[#1]`), `73a7fce`(`[#2]`), `dafed2e`(`[#3]`), `abffd65`(`[#4]`), `5c565aa`(`[#5]`), `0130866`(`[#6]`), `[#7]`, PR #번호
- 검증

  | 항목 | 방법 | 결과 |
  |---|---|---|
  | UDP 손실 | 한 PC 2인 판, 서버 `l`·클라 `F7` 로 10/30/50% | 위치 끊김이 눈에 띄지 않음 (최신 값을 자주 보내고 보간이 빈칸을 메움, 한 PC 라 RTT ≈ 0). TCP 값(처치·경험치·HP) 어긋남 없음 |
  | 느린 수신자 (F8, `[#5]` 기준) | 전투 중 클라 TCP 받기 멈춤 | 클라 PING 시간 초과(5초)가 먼저 → 클라가 연결을 닫음 → 서버 `클라이언트 종료` → `판 참가자 연결 끊김 (탱크 유지, 재접속 대기)`. 서버 송신 상한(8KB) 초과는 5초 안에 오지 않음 (127.0.0.1 은 OS 소켓 버퍼가 커서) |
  | 느린 수신자 (F8, `[#6]` 뒤) | 같은 방법, 클라는 PING 을 쉼 | 서버 `PING 시간 초과: clientId=1 (5.0초 동안 응답 없음)` → `응답 없음 → 즉시 연결 종료` → `판 참가자 연결 끊김 (탱크 유지, 재접속 대기)`, 이후 POSE 대상 1명. 멈춘 클라의 INPUT 은 `등록되지 않은 송신자` 로 버려짐 (로그 줄임). F8 을 끄면 메인으로, 같은 닉네임으로 재접속 O |
  | 단절 통지 보관 (`[#7]`) | 접속·로비·판·창 닫기, 2인 판 중 한 명 종료, 클라 여러 개 켰다 끄기 후 서버 `s`, 서버 `q` 종료 | O (연결 종료 로그 1번, 탱크 유지·재접속, 남은 세션 수 = 켜진 클라 수, 클라는 종료 안내 후 메인으로) |
  | 누수 | Debug 로 판 1번 → 창 닫기 → VS 출력 창 | 1차: 8바이트 블록 8개 (TCP 디코드 누수) → 수정 후 `Detected memory leaks!` 없음 O |
  | LAN 2~3인 | 다른 PC 에서 재접속·손실 시험 | 다음 예비일 |

- 팀원이 알아 둘 것
  - **전원 (프로토콜)**: READY 값 2·3, `state_rejoinable`·`state_rejoin_closed`, 사건 `RoundClock`·`PlayerUpgradeLevels`, `PROTOCOL_VERSION` 4 → 서버·클라를 같이 새로 빌드
  - 클라 전용 로컬 게임 파일(`Bullet`·`LocalMonster`·`LocalBoss`·`Ice`·`Stage`)이 없어졌으니 머지 때 이 파일을 쓰는 코드가 있으면 서버 사건으로 바꿔야 함
  - GPU 자원을 새로 만들면 `ClientApp::OnClose` 에서 지우는 함수를 같이 불러 주기
- 문제·메모
  - 혼자 플레이에서 '로비로 복귀'하면 UDP 받을 사람이 없어 월드가 멈춘 것처럼 보임 (재접속하면 이어짐)
  - 재접속 순간 날아가던 적 탄은 따라잡기에 없음, 따라잡기 사건이 생성 연출을 한 번 더 보여 줄 수 있음
  - 서버 송신 상한 초과 경로는 한 PC 에서 재현이 어려움 → LAN 이나 큰 사건 폭주 때 다시 확인


## 2026-12-01 (화)
### 이재민
- 작업: 클라이언트 전역 상태 정리 및 닉네임·종료·UDP 연결 확인 개선
  - 클라이언트(Client)
    - 카메라·창 크기·게임 시간·UI 텍스처를 `ClientApp` 멤버로 이동하고, 전역변수 참조와 `MyExtern.h/.cpp` 제거
    - `SceneRenderer`가 로컬·원격 Tank를 ID별 `unique_ptr`로 소유하도록 통합. 라운드 시작 시 생성하고 참가자 제거·창 종료 시 정리
    - 조명과 공용 셰이더를 `SceneRenderer`로 이동하고, 각 그리기 함수에 카메라·조명·셰이더 정보를 전달하도록 변경
    - 지형 데이터를 `ClientWorld`의 `Terrain`으로, 지형 GPU 자원을 `SceneRenderer`의 `TerrainRenderer`로 분리
    - BASELINE 수신 시 지형 데이터와 GPU 메시를 준비한 뒤 ACK를 보내도록 기존 처리 순서 유지
    - [버그 수정] 중복 닉네임 거절 후 재입장이 불가능하던 문제 해결. ERROR를 받으면 닉네임 입력 화면으로 돌아가 안내하고, 같은 연결에서 HELLO 재전송 허용
    - HELLO 응답 대기 중 중복 요청을 차단하고, 로비의 스페이스바 준비 입력 제거. R·Enter·준비 버튼은 유지
    - 결과 화면에서 소문자 q와 대문자 Q 모두 종료하도록 수정
    - UDP 수신 경로에서 서버 주소·토큰·ACK 본문 길이를 확인한 뒤 UDP 연결 완료로 처리
  - 서버(Server)
    - [버그 수정] 로비에서 같은 닉네임이 승인되던 문제 해결. HELLO 승인 전 로비·게임 중인 모든 참가자의 이름을 비교
    - 중복이면 `DuplicateName`을 반환하고, 연결을 유지한 채 `msg_Error`를 보내 닉네임 수정 후 재시도 허용
    - [버그 수정] 서버·클라이언트에서 스레드 종료 대기 시간이 초과돼도 핸들을 닫고 채널을 파괴할 수 있던 문제 해결
    - 3초 초과 시 지연 로그 후 실제 종료까지 추가 대기하고, 종료 확인 후 핸들 정리. 대기·핸들 정리 실패는 로그 후 비정상 종료 처리
    - `msg_UdpBindAck`를 TCP 대신 BIND가 도착한 주소로 UDP 송신. 중복 BIND에도 ACK를 다시 보내 유실 시 재시도 가능하도록 유지
  - 공용(Shared)
    - `RulesConfig::BOSS_GATHER_START_SECONDS`를 추가해 서버 집결 판정과 클라이언트 노을 전환 기준을 통합하고 기존 `boss_time` 제거. 설정값은 60초 유지
    - `msg_Error`, `MsgError`, 중복 닉네임 오류 코드와 1바이트 본문 인코딩·디코딩 추가
    - `UDP_BIND_ACK`를 빈 본문의 UDP 패킷으로 정의하고 관련 주석 정리
    - ERROR 재시도와 ACK 전송 경로 변경에 맞춰 최종 `PROTOCOL_VERSION`을 6으로 변경

- 브랜치 / PR: `fix/jm-network-stability`
  - 관련 커밋: `1df34cc`, `750156c`, `ebe51c2`, `40a6e0a`, `d1f2c62`

- 검증:
  - 리팩터링 중간 단계에서 Debug | x64 솔루션 빌드 성공 확인. 이후 변경사항은 빌드·실행하지 않음
  - 전역변수 잔여 참조, 함수 선언·정의·호출 인자, 프로젝트 XML과 공백 오류 확인
  - 소스에서 닉네임 거절 → 재입력 → HELLO 재요청, 종료 대기, UDP ACK 송수신 경로 확인
  - 최신 커밋 기준 빌드와 중복 닉네임 재입장·종료·UDP 손실 상황의 실행 결과는 추가 기록 필요

- 문제·메모:
  - 서버·클라이언트를 프로토콜 버전 6으로 함께 빌드해야 함
  - 이번 UDP 변경은 ACK 전송 경로에 해당함. UDP 주소 보관·토큰 검증은 여전히 메인과 SessionManager가 담당
  - [미해결] 임계영역 잠금·해제를 수동 호출하고 있어, 예외·조기 반환에도 해제되는 RAII 잠금 래퍼 적용 필요


## 2026-12-01 (화) ~ 2026-12-02 (수)
### 이재민

- 작업: HELLO 오류 응답 구체화 및 타이틀 IP 입력·서버 재접속 흐름 구현
  - 클라이언트(Client)
    - 타이틀의 작전 준비 화면에 서버 IPv4 입력란 추가. 클릭·Tab으로 IP와 닉네임 입력칸을 선택하고, Ctrl+A 전체 선택과 Backspace·Delete 편집 지원
    - 접속 전 IPv4 형식을 검사하고 오류를 UI로 안내. 접속 확인 중에는 입력 변경과 중복 요청 차단
    - 임시 콘솔 IP 입력 코드를 제거하고 UI 입력으로 교체
    - 실행 직후 자동 접속하던 흐름을 제거하고, 로비 참가·혼자 플레이 버튼에서 연결 시작
    - `ClientNet`을 `unique_ptr`로 소유하고, `ConnectToServer()`에서 객체 생성·월드 연결·콜백 등록·통신 시작 처리
    - TCP 연결 → HELLO → WELCOME → UDP_BIND_ACK 확인 후 로비 진입 또는 혼자 플레이 요청으로 연결
    - 로비의 Esc를 프로그램 종료 대신 `ReturnToTitle()` 호출로 변경
    - 타이틀 복귀 시 스레드 종료를 확인한 뒤 `ClientNet`과 채널을 해제하고, 월드·화면용 탱크·입력·전투 효과·UI 상태 정리
    - 창·공용 렌더링 자원과 입력한 IP·닉네임은 유지하고, 다음 접속에서 새 통신 객체 생성
    - 통신 객체가 없는 타이틀 상태에서도 화면·타이머·입력 처리가 동작하도록 접근부 수정
    - TCP 연결 시도 중 상태와 UDP 바인딩 실패를 구분해 실패 후 재시도 가능하도록 처리
    - [버그 수정] ERROR 직후 연결이 종료돼도 거절 사유가 UI에 전달되도록 보존
    - 중복 닉네임은 기존 연결에서 재입력·HELLO 재전송을 허용하고, 다른 거절은 사유를 표시한 뒤 연결 정리
    - 월드 초기화 시 버프와 로컬 playerId 정리 보완

  - 서버(Server)
    - HELLO 검증 실패 시 임시 SHUTDOWN 대신 사유를 담은 `msg_Error` 전송
    - 중복 닉네임은 연결 유지, 버전 불일치·인원 초과·잘못된 이름·내부 오류·잘못된 세션은 ERROR 전송 후 연결 종료
    - 실제 서버 종료 시 사용하는 SHUTDOWN은 유지

  - 공용(Shared)
    - `MsgErrorCode`에 버전 불일치·로비 정원 초과·잘못된 이름·내부 오류·잘못된 세션 사유 추가
    - ERROR의 1바이트 본문 형식은 유지하고 인코더·디코더의 유효 오류 코드 범위 확장
    - ERROR 처리 규칙 변경에 맞춰 `PROTOCOL_VERSION`을 6에서 7로 변경

- 브랜치 / PR: `fix/jm-network-stability`, PR #37
  - 관련 커밋: `0117d2d`, `96a9049`, `dd6e811`

- 검증:
  - 소스에서 통신 객체 생성·종료 순서, 객체가 없는 타이틀 상태의 접근 처리, 오류별 연결 유지·종료 경로 확인
  - 콘솔 IP 입력 코드 제거와 UI 입력·검증·접속 경로 연결 확인
  - 응답 없는 IP에 접속하면 시간이 지난 뒤 연결 실패하는 현상 확인

- 문제·메모:
  - 서버·클라이언트를 프로토콜 버전 7로 함께 빌드해야 함. 타이틀 UI와 객체 수명 변경 자체는 프로토콜 변경 없음
  - [계획서 변경 필요] 통신 관리: 기존 계획서에서는 ClientApp이 채널·스레드 핸들을 직접 관리 → 현재는 ClientApp이 ClientNet을 소유하고, ClientNet이 채널·스레드·송수신을 관리
  - [계획서 변경 필요] 객체 수명: 기존 계획서에는 접속별 통신 객체 생성·해제 구분이 없음 → 현재는 프로그램과 접속의 수명을 분리하고, 접속마다 ClientNet과 채널을 생성·해제
  - [계획서 변경 필요] HELLO 거절: 기존 계획서에서는 검증 실패 시 ERROR 전송 후 연결 종료 → 현재는 중복 닉네임에 한해 연결을 유지하고 이름 수정 후 HELLO 재요청 허용
  - [계획서 변경 필요] 타이틀 복귀: 기존 계획서에는 로비에서 연결을 종료하고 타이틀로 복귀하는 세부 흐름이 없음 → 현재는 로비 Esc 입력 시 통신과 라운드 상태를 정리하고, 공용 렌더링 자원을 유지한 채 타이틀로 복귀
  - [계획서 변경 필요 및 미해결] 접속 대기: 기존 계획서에서는 넌블로킹 I/O와 대기 시간 제한을 적용 → 현재는 TCP 접속 단계가 blocking connect()여서 응답 없는 주소에 대한 접속과 취소가 지연될 수 있음


## 2026-12-03 (목)
### 권정혁
- 작업 — 계획서에 적었지만 구현하지 않았거나 다르게 구현한 부분 보완 + 로비 상태 표시 + 계획서(Progress Report) 변경 표시
  - 한 줄 요약: 최신 main 기준으로 계획서와 코드를 대조해, 코드로 맞출 항목(부활 아이템·잠금 객체·넌블로킹 접속·Terrain 공유)은 구현하고 나머지는 계획서를 현재 설계에 맞게 고쳤다. 로비 칸에 대기 중·준비 완료·게임 중을 표시하고, 타이틀 입력칸 클릭 시 전체 선택되던 문제를 고쳤다
  - 1) 로비 상태 표시 (`[#1]`, 공용·서버·클라)
    - 문제: 로비 항목이 준비 여부(1바이트)만 보내서, 게임 중인 사람은 '준비 완료', 재접속을 마친 사람은 '대기 중'으로 보였다 (재접속 때 `m_ready` 를 다시 켜는 곳이 없음)
    - `LobbyStatus`: 0 대기 중 / 1 준비 완료 / 2 게임 중. 같은 1바이트 자리를 상태값으로 쓰고, 모르는 값은 디코드 실패
    - 서버 `GetLobbyEntries`: 세션이 `InGame` 이면 게임 중, 로비면 준비 여부. 판 시작 통지 뒤에도 로비 목록을 다시 보내 판 밖 로비 인원 화면이 바로 바뀜
    - 클라 로비 칸: 준비 완료(초록·체크), 게임 중(금색·표적 아이콘), 대기 중(회색·시계)
    - 로비 항목 의미가 바뀌어 `PROTOCOL_VERSION` 7 → 8
  - 2) 부활 아이템 (`[#2]`, 서버. 계획서 3장 "사망한 접속 아군 중 무작위 1명, 없으면 전체 회복")
    - 문제 3가지: 사망자를 하나 넣고 바로 `break` 해서 항상 첫 사망자만 부활 / 자리를 비운(로비로 복귀·끊김) 탱크도 대상 / `INT_MIN~INT_MAX` 난수 `% 개수` 로 음수 인덱스 가능
    - 서버 `Tank::IsConnected/SetConnected` 추가. 로비로 복귀·판 중 끊김이면 false, 재접속 ACK 때 true (`ServerWorld::SetPlayerConnected`)
    - 죽었고 접속 중인 탱크만 모아 `uniform_int_distribution(0, 개수-1)` 로 선택, 대상이 없으면 살아 있는 전원 회복
  - 3) 잠금 객체 (`[#3]`, 공용. 계획서 5장, 12/1 DevLog 미해결 항목)
    - 새 파일 `Shared/Source/Net/CriticalSection.h`: `CriticalSection`(생성자 Initialize·소멸자 Delete) + `CsLock`(만들 때 Enter, 블록을 벗어날 때 Leave)
    - `NetQueue`·`NetCloseBox`·`StopSignal`·`LatestMailbox` 의 수동 `Enter/LeaveCriticalSection` 을 모두 교체 (직접 호출 0곳). 중간 return·예외에도 잠금이 풀림
  - 4) 타이틀 입력칸 클릭 (`[#4]`, 클라)
    - 서버 주소·닉네임 칸을 클릭하면 전체 선택이 돼서 한 글자를 고치려다 전부 지워졌다 → 클릭은 칸만 옮기고 커서를 끝에. 전체 선택은 Ctrl+A·Tab 이동·오류 안내 때만
  - 5) 넌블로킹 접속 + 시간 제한 (`[#5]`, 클라. 계획서 5장, 12/1 DevLog 미해결 항목)
    - 예전: 블로킹 `connect()` 라 응답 없는 IP 에서 OS 기본값(약 21초) 동안 멈추고 '뒤로'로 취소도 안 됐다
    - 소켓을 넌블로킹으로 바꾼 뒤 connect → `select`(쓰기 가능 = 성공, 예외 = 실패) + `SO_ERROR` 확인
    - 100ms 씩 나눠 기다리며 종료 요청 확인 → 접속 중 뒤로가기·창 닫기가 0.1초 안에 취소. `CONNECT_TIMEOUT_MS` 3초 지나면 실패 (로그: 접속 시간 초과 / 접속 실패 / 접속 취소)
  - 6) Terrain 을 Shared 로 (`[#6]`, 공용·서버·클라. 계획서 6장)
    - 서버 `Server/Source/Terrain` 과 클라 `Client/Source/Terrain` 에 같은 생성 코드가 두 벌 → `Shared/Source/Game/Terrain` 하나로 합침 (클라의 `Clear`·`HasGenerated` + 서버의 `CheckCollision`)
    - 지형 데이터를 실행 중에 공유하는 것은 아님: 서버는 BASELINE 에 시드만 보내고, 서버·클라가 같은 코드로 각자 생성 (이전과 같음). 한쪽만 고쳐 판정과 화면이 어긋날 위험을 없앰
    - include `"Terrain.h"` → `"Game/Terrain.h"`, 서버·클라 vcxproj 에서 옛 Terrain 항목 삭제, Shared vcxproj 에 추가
  - 7) 추진계획서 → Project Progress Report 변경 표시 (Google 문서)
    - 원래 계획은 취소선, 바뀐 내용은 빨간 글씨로 89곳 표시 (DevLog 의 "[계획서 변경 필요]" 항목 + 코드 대조)
    - 코드 대신 계획서를 고친 항목: 결과 후 5초 자동 복귀 → 결과 화면 버튼으로 복귀 / 로비 UDP 연결 유지 신호 → TCP PING 으로 대신 / RulesConfig 불러오기·규칙 전송 → 공용 `RulesConfig.h` 상수 + `PROTOCOL_VERSION` 확인
    - 그 밖에 PING 방향(클라 → 서버), 점프는 UDP 입력 비트, 입력·위치 30Hz, 1틱 순서, 보스 집결 60초, 보스 패턴 실행 분리, ClientNet 소유 구조, 세션 상태 전환(재접속), 모듈·구조체 이름을 실제 코드에 맞춤
- 브랜치 / PR — `feature/jh-plan-gaps`, 커밋 `f53afdd`(`[#1]`), `3b93e2d`(`[#2]`), `12855ec`(`[#3]`), `cc42f29`(`[#4]`), `28aef96`(`[#5]`), `ce9fd41`(`[#6]`), PR #38
- 검증

  | 항목 | 방법 | 결과 |
  |---|---|---|
  | 빌드 | Debug 솔루션 전체 (프로젝트 파일이 바뀌어 솔루션 다시 불러오기) | |
  | 로비 상태 | 클라 3개: 두 명이 판 시작 → 남은 한 명 화면에 '게임 중', ESC → 로비로 복귀하면 '대기 중', 재접속하면 '게임 중' | |
  | 부활 아이템 | 3인 판에서 두 명 사망 후 부활 아이템 여러 번 → 매번 같은 사람이 아님, 사망자가 로비로 복귀한 상태면 다른 사망자 또는 전원 회복 | |
  | 잠금 객체 | 접속 → 로비 → 판 → 종료까지 평소와 같음 (동작 변화 없는 정리) | |
  | 입력칸 클릭 | IP 칸 클릭 후 Backspace → 한 글자만 지워짐, Ctrl+A 후 입력 → 전체 교체 | |
  | 넌블로킹 접속 | 서버 끈 127.0.0.1 → 바로 실패 안내, 응답 없는 IP → 약 3초 뒤 실패, 기다리는 중 '뒤로' → 바로 타이틀·`접속 취소` 로그 | |
  | Terrain 공유 | 지형 모양·언덕 충돌·점프로 올라가기·몬스터·보스가 지형 위에 서 있는지 | |

- 팀원이 알아 둘 것
  - **전원 (프로토콜)**: `PROTOCOL_VERSION` 8 → 서버·클라를 같이 새로 빌드
  - **전원 (프로젝트 파일)**: Terrain 이 `Shared/Source/Game/Terrain` 으로 이동. 머지 뒤 VS 솔루션을 다시 불러오고, 지형 코드를 고칠 때는 이 파일만 고치면 서버·클라에 같이 반영됨
  - 임계영역을 새로 쓸 때는 `CRITICAL_SECTION` 을 직접 쓰지 말고 `CriticalSection` + `CsLock lock(cs);`
  - 서버 `Tank` 에 접속 여부(`IsConnected`)가 생김. 접속한 사람만 대상으로 해야 하는 효과가 있으면 이 값을 쓸 것
- 문제·메모
  - 12/3 일정(Release·새 PC 실행·녹화)은 이번 작업 뒤로 미룸
  - 보스 집결 시간: 11/24 이재민 DevLog 에 180초로 바꿀 예정이라고 되어 있으나 현재 코드는 60초 → 계획서에도 60초로 표시. 바꾸면 `RulesConfig::BOSS_GATHER_START_SECONDS` 와 계획서 한 칸만 고치면 됨
  - 재접속 본인 확인은 여전히 닉네임만 사용 (토큰 확인은 하지 않음)

## 2026-12-05 (토)
### 권정혁
- 작업 — PING 이 로비에서도 33~70ms 로 흔들리고 가끔 크게 튀는 문제를 코드 구조에서 찾아 수정
  - 한 줄 요약: 같은 공유기 안이라 실제 왕복은 1ms 안팎인데, 잰 값에 스레드·루프가 서로 기다리는 시간과 서버의 Nagle 지연이 섞여 있었다. PONG 은 서버 TCP 스레드가 바로 보내고, 왕복 시간은 클라 TCP 스레드가 재도록 바꿨다
  - 원인 1) 기다리는 시간이 왕복 시간에 섞임 (33~70ms 흔들림)

    | 구간 | 더해지던 시간 |
    |---|---|
    | 클라 메인이 PING 을 큐에 넣음 → TCP 스레드가 select(10ms)에서 깨어남 | 0~10ms |
    | 서버 TCP 스레드 수신 → 메인의 다음 틱(30Hz)에서 PONG 생성 | 0~33ms |
    | 서버 메인이 PONG 을 큐에 넣음 → TCP 스레드가 select(10ms)에서 깨어남 | 0~10ms |
    | 클라 TCP 스레드 수신 → 클라 메인의 다음 프레임(60fps)에서 받은 시각을 찍음 | 0~17ms |

  - 원인 2) 서버 소켓에 Nagle 이 켜져 있음 (가끔 크게 튐)
    - 클라는 `TCP_NODELAY` 로 꺼 두었지만 서버는 accept 한 소켓에 끄지 않았다
    - 서버가 직전에 보낸 작은 데이터(로비 상태·사건)의 ACK 를 못 받은 동안 PONG 을 붙잡아 두고, 클라의 지연 ACK(최대 약 200ms)와 겹치면 크게 튄다
  - 1) 서버 (`[#1]`)
    - `TcpThread.cpp` `AddSocketInfo`: 접속한 소켓마다 `TCP_NODELAY` 켬 → 서버·클라 모두 Nagle 끔
    - `TcpThread.cpp` 수신부: PING 프레임을 받으면 TCP 스레드가 그 자리에서 같은 본문으로 PONG 을 sendbuf 에 붙임. PING 사건은 메인에도 그대로 넘겨 '살아 있음'(5초 시간 초과 판정)은 메인이 계속 판단
    - `GameServer::HandlePing`: 더 이상 PONG 을 보내지 않음
  - 2) 클라 (`[#2]`)
    - `ClientTcpThread.cpp` `DrainSendRequests`: PING 프레임이면 실제로 sendbuf 에 넣는 순간의 시각으로 본문을 다시 찍음
    - `ClientTcpThread.cpp` 수신부: PONG 을 받은 즉시 왕복 시간 계산 → `TcpChannel::lastRttMs`(atomic) 에 저장
    - `ClientNet::GetRttMs()` 는 이 값을 읽음. 새 연결이면 -1 로 초기화('PING -'). PING 을 보내는 주기와 시간 초과 판정은 메인이 그대로 함
  - 알아 둘 점: PONG 을 통신 스레드가 보내므로 서버 **메인 루프만** 멈춘 경우는 클라의 PING 으로 알 수 없음 (게임 중이면 UDP 상태가 끊겨 화면에서 드러남)
- 브랜치 / PR — `fix/jh-ping-measure`, 커밋 `d293b17`(`[#1]`), `7ead531`(`[#2]`), PR #번호
- 검증

  | 항목 | 방법 | 결과 |
  |---|---|---|
  | 빌드 | Debug 솔루션 전체 (Server·Client·TestLib) | |
  | 같은 PC | 로비 PING 이 1~2ms 근처로 안정 | |
  | 다른 PC (같은 공유기) | 몇 ms 대로 안정, 100ms 대로 튀지 않음 | |
  | 게임 중 | 몬스터·사건이 많을 때도 PING 안정 | |
  | 시간 초과 | 서버를 끄면 클라가 약 5초 뒤 끊김 안내, F8 느린 수신자 시험에서 서버가 끊음 | |

- 문제·메모
  - 다른 PC 가 서버일 때 이 PC 에서 접속이 안 된 것은 코드가 아니라 네트워크 구조 문제: 두 PC 가 다른 대역(192.168.55.x / 192.168.35.x)이고 서버 쪽이 공유기 안쪽(NAT)이라 밖에서 들어가는 연결이 막힘. 같은 공유기에 연결해서 시험
