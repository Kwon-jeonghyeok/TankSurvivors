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

## 2026-11-03 (화)
### 권정혁
- 작업: TCP 연결·부분 송수신·종료 (#이슈번호)
  - 클라 TCP 스레드(connect, select 10ms, TCP_NODELAY), ClientNet(Start/Stop/ProcessNetwork)
  - TCP 프레임 [u16 size][u16 type] + RecvBuffer 로 부분 수신·메시지 경계 처리 (서버·클라 공통)
  - 클라 부분 송신(sendbuf/sendbytes), 정상 종료(LEAVE·SHUTDOWN, shutdown SD_SEND, 제한 시간)
- 브랜치 / PR: feature/jh-tcp-connect, PR #번호
- 검증: Debug 빌드 O, 2클라이언트 O, 쪼갠 프레임·붙은 프레임 O, 클라/서버 정상·강제 종료 O
- 메모: 랜선 끊김 같은 무응답 끊김은 PING/PONG(세션 단계)에서 처리 예정

###신승민
- 작업: Codex 구조체 작성, TCP Codex 함수 구현.
  - 검증을 위해 PING/PONG에 한하여 동작함, 라이브러리 검증용 프로젝트 생성.
  - TCP Codex는 타입, 크기, 전송 시간과 단일 구조체의 포인터를 입력받고 문자열을 출력하거나, 역으로 문자열을 이용해 입력받은 주소에 해당 정보를 포함하는 구조체를 생성. 입출력은 사용하는 구조체를 공유함.
- 브랜치 / PR: feature/sm-codec-frame, PR #번호
- 검증: Debug 빌드 O
- 메모: 작업이 엄청나게 지연된 것 때문에 이전 커밋들과 호환되지 않으며, 파일이나 구조체의 이름이 중복되기 쉬운 상태. Encode의 출력/Decode의 입출력 양식 변경 예정.