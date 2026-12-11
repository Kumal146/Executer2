#include "keybinds.h"

#include <vector>

namespace keybinds
{
	std::vector<int> m_cache;
}

void keybinds::handle_keys(UINT uMsg, WPARAM wParam)
{
	if (m_cache.empty())
		for (int i = 0; i < 192; i++)
			m_cache.push_back(false);

	for (int i = 0; i < 192; i++)
	{
		if (uMsg == WM_KEYDOWN && LOWORD(wParam) == i)
			m_cache.at(i) = 1;

		if (uMsg == WM_KEYUP && LOWORD(wParam) == i)
			m_cache.at(i) = 0;
	}
}

int keybinds::get_key_async_state(__int32 i)
{
	int value = m_cache.at(i);

	if (value == 0)
		return value;
	else
	{
		if (value == 1)
		{
			m_cache.at(i) = 2;

			return -32767;
		}
		else
		{
			return -1;
		}
	}
}