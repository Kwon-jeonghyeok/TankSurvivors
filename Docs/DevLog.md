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