#ifndef DUMPER_H
#define DUMPER_H

#include <string>
#include <vector>
#include <filesystem>
#include <fstream>

#include "../../../misc/xor/xor.h"
#include "../../../invoker/invoker.h"

struct Dump
{
	std::string path;
	std::string code;
};

struct ResourceDump
{
	std::string name;
	std::vector<Dump> files;
};

/*
namespace dumper
{
	void save_resource_dump(std::string resource_name, std::string path, std::string code);
	void save_dump(std::string path);
	void dump();
	std::vector<ResourceDump*> get_dump();
}
*/

class Dumper
{
public:

	static Dumper* get()
	{
		static Dumper instance;

		return &instance;
	}

	void dump()
	{
		m_resources.clear();
		int num_resources = invoker::Invoke<int>(0x863f27b);

		for (int i = 0; i < num_resources; i++)
		{
			
			char* resource = invoker::Invoke<char*>(0x387246b7, i);

			std::string resource_string(resource);

			if (resource_string.empty() || resource_string == (std::string)_("_cfx_internal"))
				continue;

			ResourceDump res;

			res.name = resource_string;
			auto manifest = invoker::Invoke<char*>(0x76a9ee1f, (char*)_("fxmanifest.lua"));

			if (manifest)
			{
				res.files.push_back({ (const char*)_("fxmanifest.lua") , manifest });

				std::string manifest_str = manifest;
			}
			else
			{
				
				manifest = invoker::Invoke<char*>(0x76a9ee1f, resource, (char*)_("__resource.lua"));

				if (manifest)
				{
					res.files.push_back({ (std::string)_("__resource.lua"), manifest });

					std::string manifest_str = manifest;
				}
			}

			std::vector<std::string> types = { (std::string)_("client_script"), (std::string)_("shared_script"), (std::string)_("file"), (std::string)_("data_file") };

			for (auto type : types)
			{
				
				int metadatas = invoker::Invoke<int>(0x776e864, resource, (char*)type.c_str());

				for (int i = 0; i < metadatas; i++)
				{
					
					auto path = invoker::Invoke<char*>(0x964bab1d, resource, (char*)type.c_str(), i);

					if (path)
					{
						
						auto code = invoker::Invoke<char*>(0x76a9ee1f, resource, path);

						if (code)
						{
							std::string code_str = code;



							std::string str_path = path;

							res.files.push_back({ path,code });
						}
					}
				}
			}

			m_resources.push_back(res);
		}

		dump_triggers();
	}

	void save_dump(std::string path)
	{
		if (path.empty())
			return;

		for (auto resource : m_resources)
		{
			for (auto file : resource.files)
			{
				std::string path_without_file = file.path;
				size_t lastindex = path_without_file.find_last_of(_("/"));
				path_without_file = path_without_file.substr(0, lastindex);

				if (lastindex == std::string::npos)
					std::filesystem::create_directories(path + _("\\") + resource.name);
				else
					std::filesystem::create_directories(path + _("\\") + resource.name + _("\\") + path_without_file);

				std::ofstream file_disk(path + _("\\") + resource.name + _("\\") + file.path);

				file_disk << file.code;

				file_disk.close();
			}
		}
	}

	void dump_triggers()
	{
		//return triggers;
	}

	std::vector<ResourceDump> get_dump()
	{
		return m_resources;
	}

private:

	std::vector<ResourceDump> m_resources;
};


#endif