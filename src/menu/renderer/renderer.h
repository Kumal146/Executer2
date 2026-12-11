#ifndef RENDERER_H
#define RENDERER_H

extern int open_key = 0x2D;
extern bool g_show_menu = true;
extern bool block_input = true;
extern bool netevent_bypass = false;

namespace renderer
{
	bool hook();
	bool unhook();
}

#endif