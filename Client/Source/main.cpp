#include "Net/WinsockContext.h"     // winsock2.h 가 windows.h 보다 먼저 와야 해서 맨 위에
#include "ClientApp.h"

int main(int argc, char** argv)
{
	net::WinsockContext winsock;
	if (!winsock.Ok()) return 1;

	ClientApp app;
	if (!app.Init(argc, argv)) return 1;
	return app.Run();
}
