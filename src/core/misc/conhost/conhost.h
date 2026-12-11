#ifndef CONHOST_H
#define CONHOST_H

#include <iostream>

namespace conhost
{
	bool init(std::string a1, std::string a2);
	void enable_production_mode_bypass();
}

#endif