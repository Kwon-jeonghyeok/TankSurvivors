#include "Codec/TcpCodec.h"
#include <iostream>
#pragma once

int main(int argc, char* argv[])
{
	void* input = new PingPong_Timecheck();//data
	PingPong_Timecheck* pDataDerived = static_cast<PingPong_Timecheck*>(input);
	
	std::cout << "m_Sendertime 입력 : ";
	std::cin >> (pDataDerived->m_Sendertime);

	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, MSG_PINGPONG_TIMECHECK, buf);//sended time
	std::cout << "Input: MSG_PINGPONG(MessageType=16): data:("<<pDataDerived->m_Sendertime<<")"<<"\n";
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(MSG_PINGPONG_TIMECHECK, 4, buf, output);
	
	PingPong_Timecheck* outputMain = dynamic_cast<PingPong_Timecheck*>(output);
	std::cout << "Output: data:(" << outputMain->m_Sendertime << ")";
}

//cpp 파일이 빌드 대상에서 제외되어 있거나, 클래스명/네임스페이스/호출 규약 등이 일치하지 않음?