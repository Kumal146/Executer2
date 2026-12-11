#ifndef STREAMFILES_H
#define STREAMFILES_H

#include <vector>
#include <iostream>

struct stream_file_t
{
	std::string name;
	std::vector <std::string> files;
};

namespace streamfiles
{
	bool init(std::string pattern, std::string mask);
	void save_file(std::string ip, std::string name, std::string path);
	void save_all(std::string ip, std::string path);
	std::vector<stream_file_t> dump();
	void draw();
}
#endif