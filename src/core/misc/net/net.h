#ifndef NET_H
#define NET_H

#include <iostream>

namespace net
{
	bool init(std::string a1, std::string a2, std::string a3, std::string a4, std::string a5, std::string a6);
	std::string get_player_name();
	void set_player_name(std::string name);
	void crasher();
	void test();
	std::string get_ip();
	std::string get_ip_with_port();
	void enable_netevent_bypass();
	void disable_netevent_bypass();
	void enable_shbypass();
	void setconnection(int);
	void setconnect();

}

#endif // !NET_H