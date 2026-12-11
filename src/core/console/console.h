#ifndef CONSOLE_H
#define CONSOLE_h

#include <Windows.h>
#include <iostream>
#include <vector>

namespace console
{
	void log(std::string, int r, int g, int b);
	std::string handle_command(std::string);
	void clear();
	void draw();
	void draw_overlay();
}

#endif