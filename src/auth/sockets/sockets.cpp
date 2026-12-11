#include "sockets.h"

#include <windows.h>
#include <iostream>
#include <TlHelp32.h>
#include <sstream>
#include <thread>

#include "../../misc/xor/xor.h"
#include "../../misc/lazy_importer/lazy_importer.h"

#pragma comment (lib, "Ws2_32.lib")

int receive_stream(SOCKET sock, std::string& data, int buffer_size)
{
	int bytes_received;
	int total_bytes_received = 0;
	char* buffer = new char[buffer_size];

	do
	{
		bytes_received = IMPORT(recv)(sock, buffer, buffer_size, 0);

		if (bytes_received > 0)
		{
			data.append(buffer, bytes_received);
			total_bytes_received += bytes_received;
		}
		else if (bytes_received == SOCKET_ERROR)
		{
			return SOCKET_ERROR;
		}
	} while (bytes_received > 0);

	return total_bytes_received;
}

std::string sockets::send(const char* msg)
{
	WSAData wsaData;
	WORD DllVersion = MAKEWORD(2, 1);
	SOCKET server_connection;

	if (WSAStartup(DllVersion, &wsaData) != 0)
		return "";

	SOCKADDR_IN addr;

	int sizeofaddr = sizeof(addr);

	addr.sin_addr.s_addr = IMPORT(inet_addr)(_("45.83.104.64"));
	addr.sin_port = IMPORT(htons)(42066);
	addr.sin_family = AF_INET;

	server_connection = IMPORT(socket)(AF_INET, SOCK_STREAM, NULL);

	if (IMPORT(connect)(server_connection, (SOCKADDR*)&addr, sizeofaddr) != 0)
		return (char*)0;

	std::stringstream number_of_bytes_ss;

	number_of_bytes_ss << IMPORT(strlen)(msg);

	::send(server_connection, number_of_bytes_ss.str().c_str(), 10, NULL);
	::send(server_connection, msg, strlen(msg), NULL);

	char bytes_received_buff[10];
	int bytes_received_length = 10;

	int received_status = recv(server_connection, bytes_received_buff, bytes_received_length, 0);

	if (received_status > 0)
	{
		int request_bytes = std::stoi(bytes_received_buff);

		std::string request_buffer;

		request_buffer.reserve(request_bytes);

		receive_stream(server_connection, request_buffer, request_bytes);

		return request_buffer;
	}
}

std::pair<char*, std::string> sockets::send_buffer(const char* msg)
{
	WSAData wsaData;
	WORD DllVersion = MAKEWORD(2, 1);
	SOCKET server_connection;

	if (IMPORT(WSAStartup)(DllVersion, &wsaData) != 0)
		return { 0, "" };

	SOCKADDR_IN addr;

	int sizeofaddr = sizeof(addr);

	addr.sin_addr.s_addr = IMPORT(inet_addr)(_("45.83.104.64"));
	addr.sin_port = IMPORT(htons)(42066);
	addr.sin_family = AF_INET;

	server_connection = socket(AF_INET, SOCK_STREAM, NULL);

	if (connect(server_connection, (SOCKADDR*)&addr, sizeofaddr) != 0)
		return { 0, "" };

	std::stringstream number_of_bytes_ss;

	number_of_bytes_ss << IMPORT(strlen)(msg);

	::send(server_connection, number_of_bytes_ss.str().c_str(), 10, NULL);
	::send(server_connection, msg, IMPORT(strlen)(msg), NULL);

	char bytes_received_buff[10];
	int bytes_received_length = 10;

	int received_status = IMPORT(recv)(server_connection, bytes_received_buff, bytes_received_length, 0);

	if (received_status > 0)
	{
		int request_bytes = std::stoi(bytes_received_buff);

		char* request_buffer = new char[request_bytes];

		int received_status = IMPORT(recv)(server_connection, request_buffer, request_bytes, 0);

		char bytes_received_buff2[10];
		int bytes_received_length2 = 10;

		int received_status2 = IMPORT(recv)(server_connection, bytes_received_buff2, bytes_received_length2, 0);

		if (received_status2 > 0)
		{
			int buffer_length = std::stoi(bytes_received_buff2);

			std::string data;

			data.reserve(buffer_length);

			int bytes_received = receive_stream(server_connection, data, buffer_length);

			return { request_buffer, data };
		}
	}
}