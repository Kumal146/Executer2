#include "handler.h"
#include "aimbot/aimbot.h"
#include "esp/esp.h"
#include "self/self.h"
#include "misc/misc.h"
#include "weapon/weapon.h"

namespace functions
{
	__int32 m_w, m_h;
}

void functions::render(__int32 w, __int32 h)
{
	m_w = w;
	m_h = h;

	aimbot::render(w, h);
	esp::render(w, h);
}

void functions::tick()
{
	misc::tick();
	weapon::tick();
	self::tick();
	aimbot::run(m_w, m_h);
}