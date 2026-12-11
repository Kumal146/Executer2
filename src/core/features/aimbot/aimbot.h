#ifndef AIMBOT_H
#define AIMBOT_H

#include <string>
#include <vector>


namespace aimbot
{
	void run(__int32 w, __int32 h);
	void render(__int32 w, __int32 h);
	__int32 get_keybind();
	void draw();

	std::vector<std::string> Friend;
}

#endif