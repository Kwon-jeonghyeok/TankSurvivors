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