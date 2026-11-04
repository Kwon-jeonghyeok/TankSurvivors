#include "Codec/TcpCodec.h"
#include <iostream>
#pragma once

int main(int argc, char* argv[])
{
	void* input = new PingPong((std::uint32_t)456);//data
	PingPong* pDataDerived = static_cast<PingPong*>(input);
	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, msg_Pingpong, buf, (std::uint32_t)123);//sended time
	std::cout << "Input: msg_Pingpong(MessageType=16): sended time:123, data:(456)\n\n";
	MessageStruct* output = new MessageStruct;
	TcpCodecTryDecode(buf, &output);

	std::cout << "Output: MessageType=" << (output->Head.msgType) << ", sended time:" << output->Head.m_OtherTime;
	PingPong* outputMain = dynamic_cast<PingPong*>(output->Main);
	std::cout << ", data:(" << outputMain->m_Sendertime << ")";
}

//cpp 파일이 빌드 대상에서 제외되어 있거나, 클래스명/네임스페이스/호출 규약 등이 일치하지 않음?