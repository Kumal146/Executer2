#include "conhost.h"

#include "../../../misc/memory/memory.h"
#include "../../../misc/xor/xor.h"

namespace conhost
{
	char* m_is_production;
}

bool __declspec(noinline) conhost::init(std::string a1, std::string a2)
{
	__int64 conhost_v2 = memory::get_module_a(_("conhost-v2.dll"));

	if (conhost_v2)
	{
		__int64 is_production_scan = (__int64)memory::find_pattern_image((PCHAR)conhost_v2, a1.data(), a2.data());

		a1.clear();
		a2.clear();

		if (!is_production_scan)
			return false;

		m_is_production = (char*)(is_production_scan + *reinterpret_cast<int*>(is_production_scan + 0x7) + 0xB);

		return true;
	}
	else
		return false;
}

void conhost::enable_production_mode_bypass()
{
	*m_is_production = 0;
}