#include <iostream>
#include <stdexcept>
#include <any>
#include <string>
#include <cstring>
#include <bitset>
#include <vector>
#include <ws2tcpip.h>
#include "MessageType.h"

#include "Net/NetInterface.h"
#define TCP_BUFSIZE NET_MAX_DATA
#define UDP_BUFSIZE NET_MAX_DATA