#ifndef NON_ISOLATED_H
#define NON_ISOLATED_H

#include <iostream>
#include <vector>

namespace non_isolated
{
	void init();
	void draw();
	void run_code(std::string, std::string);
	void run_all(std::string);
	void push_runtime(__int64 address, void* L);
	std::vector<std::string> get_runtimes();
}

#endif