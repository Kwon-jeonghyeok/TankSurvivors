#include "Net/WinsockContext.h"     // winsock2.h 가 windows.h 보다 먼저 와야 해서 맨 위에
#include "Net/NetInterface.h"
#include "ClientTcpThread.h"
#include <iostream>
#include <vector>
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/freeglut_ext.h>
#include <gl/glm/glm.hpp>
#include <gl/glm/ext.hpp>
#include <gl/glm/gtc/matrix_transform.hpp>
#include "MyExtern.h"
#include "MyUtils.h"
#include "MyStruct.h"
#include "MyCallback.h"
#include "Monster.h"
#include "Bullet.h"

TcpChannel g_tcp;

void main(int argc, char** argv) //--- 윈도우 출력하고 콜백함수 설정
{
	net::WinsockContext winsock;
	if (!winsock.Ok()) return;

	// 서버 주소: 실행 인자로 받고, 없으면 내 컴퓨터 (교재 TCPClient 와 같은 방식)
	const char* serverIp = (argc > 1) ? argv[1] : "127.0.0.1";

	srand(static_cast<unsigned int>(time(NULL))); // 시드 초기화
	//--- 윈도우 생성하기
	glutInit(&argc, argv);
	// q 키(glutLeaveMainLoop)나 창 닫기 때 exit() 하지 말고 glutMainLoop 에서 돌아오게 함
	glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
	glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
	glutInitWindowPosition(0, 0);
	glutInitWindowSize(SCR_WIDTH, SCR_HEIGHT);
	glutCreateWindow("Example1");
	//--- GLEW 초기화하기
	glewExperimental = GL_TRUE;
	glewInit();
	//--- 세이더 읽어와서 세이더 프로그램 만들기: 사용자 정의함수 호출
	make_vertexShaders(); //--- 버텍스 세이더 만들기
	make_fragmentShaders(); //--- 프래그먼트 세이더 만들기
	shaderProgramID = make_shaderProgram(); //--- 세이더 프로그램 만들기

	glEnable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	Init();
	CreateTank();
	//test
	for (int i = 0; i < 10; i++) {
		CreateMonster(glm::vec3(30, 0, 70), false);
		CreateMonster(glm::vec3(50, 0, 0), false);
		CreateMonster(glm::vec3(100, 0, 40), false);
		CreateMonster(glm::vec3(200, 0, 40), false);
		CreateMonster(glm::vec3(300, 0, 40), false);
		CreateMonster(glm::vec3(0, 0, 400), false);
		CreateMonster(glm::vec3(150, 0, 200), false);
		CreateMonster(glm::vec3(0, 0, 40), false);
	}
	

	glutSetCursor(GLUT_CURSOR_NONE); // 커서를 보이지 않게 함
	glutDisplayFunc(DrawScene); //--- 출력 콜백 함수
	glutReshapeFunc(Reshape);
	glutKeyboardFunc(Keyboard);
	glutKeyboardUpFunc(KeyboardUp);
	glutSpecialFunc(SpecialKey);
	glutSpecialUpFunc(SpecialKeyUp);
	glutMouseFunc(Mouse);
	glutPassiveMotionFunc(PassiveMotion);
	glutTimerFunc(0, Timer, 0);

	HANDLE hTcp = StartClientTcp(&g_tcp, serverIp, 9000);
	glutMainLoop();
	// 여기부터는 창이 닫힌 뒤 실행됨: 통신 스레드 종료
	g_tcp.stop.Request();
	if (hTcp) {
		WaitForSingleObject(hTcp, 3000);
		CloseHandle(hTcp);
	}

	glDisable(GL_DEPTH_TEST);
}