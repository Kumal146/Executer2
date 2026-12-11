#ifndef AUTH_H
#define AUTH_H

#include <iostream>
#include <vector>

struct product
{
	std::string name;
	std::string label;
	std::string id;
};

namespace auth
{
	bool connect(std::string id);

	std::pair<__int32, __int32> fetch();
	std::string get_stream(int i);

	std::vector<product> get_premium_menus();
	std::string inject_premium_menu(std::string injection_id);

	bool connected(std::string ip);

	std::string get_username();

	std::string get_pattern(int i);
	std::string get_mask(int i);
}

#endif // !AUTH_H