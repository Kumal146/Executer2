#ifndef KEYBINDS_H
#define KEYBINDS_H

#include <Windows.h>

namespace keybinds
{
	void handle_keys(UINT uMsg, WPARAM wParam);
	int get_key_async_state(__int32 i);
}

#endif