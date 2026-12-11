#ifndef SOCKETS_H
#define SOCKETS_H

#include <iostream>

namespace sockets
{
	std::string send(const char*);
	std::pair<char*, std::string> send_buffer(const char*);
}

#endif // !SOCKETS_H