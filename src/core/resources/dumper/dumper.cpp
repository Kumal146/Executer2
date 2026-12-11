#include "dumper.h"

#include "../resources/resources.h"
//#include "../../../SDK/fiDevice.h"

/*
namespace dumper
{
	std::vector<ResourceDump*> m_resources;
}

size_t Read(void* buffer, size_t length, fiDevice* device, uint64_t handle)
{
	return device->Read(handle, buffer, length);
}

size_t Write(void* buffer, size_t length, fiDevice* device, uint64_t handle)
{
	return device->Write(handle, buffer, length);
}

std::string ReadFile(std::string path)
{
	auto device = GetDevice(path.c_str(), true);
	auto handle = device->Open(path.c_str(), true);
	auto size = device->GetFileLengthLong(path.c_str());
	auto curSize = device->Seek(handle, 0, SEEK_CUR);

	size_t length = size - curSize;

	if (length != 0)
	{
		std::vector<uint8_t> retval(length);

		if (length < 0 || length >= retval.max_size())
			return "";

		retval.resize(length);

		Read(&retval[0], retval.size(), device, handle);

		device->Close(handle);

		return std::string(retval.begin(), retval.end());
	}
	else
		return "";
}

void WriteFile(std::string path, std::vector<uint8_t> buff)
{
	auto device = GetDevice(path.c_str(), true);
	auto handle = device->Open(path.c_str(), false);

	Write(&buff[0], buff.size(), device, handle);

	device->Close(handle);
}

void CreateFile(std::string path, std::vector<uint8_t> buff)
{
	auto device = GetDevice(path.c_str(), true);
	auto handle = device->Open(path.c_str(), false);

	Write(&buff[0], buff.size(), device, handle);

	device->Close(handle);
}

void dumper::dump()
{
	m_resources.clear();

	auto resources = resources::get_resource_list();

	for (int i = 0; i < resources.size(); i++)
	{
		auto resource = resources.at(i);

		ResourceDump* res = new ResourceDump;

		res->name = resource.first;

		if (resource.first == (std::string)_("_cfx_internal"))
			continue;

		auto device = GetDevice(resource.second.c_str(), true);

		fiFindData findData;
		auto handle = device->FindFirst(resource.second.c_str(), &findData);

		if (handle != -1)
		{
			do
			{
				std::string path = resource.second + findData.fileName + (findData.fileAttributes & FILE_ATTRIBUTE_DIRECTORY ? "/" : "");

				std::string relative_path = (std::string)findData.fileName + (std::string)(findData.fileAttributes & FILE_ATTRIBUTE_DIRECTORY ? "/" : "");

				if (!(findData.fileAttributes & FILE_ATTRIBUTE_DIRECTORY))
				{
					std::string content = ReadFile(path);

					/*
					if (content.find(_("'Evolution.Bypass'")) != std::string::npos)
					{
						Console::get()->add_log((std::string)_("[anticheat] Found Evolution-AC in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
						Resources::get()->blacklist(resource.name);
					}

					if (content.find((std::string)_("FiveguardConfClient")) != std::string::npos)
					{
						Console::get()->add_log((std::string)_("[anticheat] Found Five Guard in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
						Resources::get()->blacklist(resource.name);
					}

					if (content.find((std::string)_("Screenshot Helper")) != std::string::npos)
					{
						Console::get()->add_log((std::string)_("[anticheat] Found a Screenshot helper in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
						Resources::get()->blacklist(resource.name);
					}

					if (content.find((std::string)_("FiveEye - Best FiveM AntiCheat")) != std::string::npos)
					{
						Console::get()->add_log((std::string)_("[anticheat] Found FiveEye in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
						Resources::get()->blacklist(resource.name);
					}

					if (content.find((std::string)_("CarlosLR-AC")) != std::string::npos)
					{
						Console::get()->add_log((std::string)_("[anticheat] Found LR-AC in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
						Resources::get()->blacklist(resource.name);
					}

					if (content.find((std::string)_("PhoenixAC DRM Loader")) != std::string::npos)
					{
						Console::get()->add_log((std::string)_("[anticheat] Found Phoenix-AC in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
						Resources::get()->blacklist(resource.name);
					}
					

					if (!content.empty())
						res->files.push_back({ relative_path, content });
					else
						res->files.push_back({ relative_path, "" });
				}
				else
				{
					std::string folder = resource.second + findData.fileName + (std::string)_("/");
					auto second_device = GetDevice(folder.c_str(), true);

					fiFindData second_findData;
					auto second_handle = second_device->FindFirst(folder.c_str(), &second_findData);

					if (second_handle != -1)
					{
						do
						{
							if (!(second_findData.fileAttributes & FILE_ATTRIBUTE_DIRECTORY))
							{

								std::string path = folder + second_findData.fileName + (second_findData.fileAttributes & FILE_ATTRIBUTE_DIRECTORY ? "/" : "");

								std::string relative_path = (std::string)folder + second_findData.fileName + (std::string)(second_findData.fileAttributes & FILE_ATTRIBUTE_DIRECTORY ? "/" : "");

								std::string path_s = (std::string)_("resources:/") + resource.first;
								std::string::size_type i = relative_path.find(path_s);

								if (i != std::string::npos)
									relative_path.erase(i, path_s.length());

								std::string content = ReadFile(path);


								/*if (content.find(_("'Evolution.Bypass'")) != std::string::npos)
								{
									Console::get()->add_log((std::string)_("[anticheat] Found Evolution-AC in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
									Resources::get()->blacklist(resource.name);
								}

								if (content.find((std::string)_("FiveguardConfClient")) != std::string::npos)
								{
									Console::get()->add_log((std::string)_("[anticheat] Found Five Guard in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
									Resources::get()->blacklist(resource.name);
								}

								if (content.find((std::string)_("Screenshot Helper")) != std::string::npos)
								{
									Console::get()->add_log((std::string)_("[anticheat] Found a Screenshot helper in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
									Resources::get()->blacklist(resource.name);
								}

								if (content.find((std::string)_("FiveEye - Best FiveM AntiCheat")) != std::string::npos)
								{
									Console::get()->add_log((std::string)_("[anticheat] Found FiveEye in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
									Resources::get()->blacklist(resource.name);
								}

								if (content.find((std::string)_("CarlosLR-AC")) != std::string::npos)
								{
									Console::get()->add_log((std::string)_("[anticheat] Found LR-AC in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
									Resources::get()->blacklist(resource.name);
								}

								if (content.find((std::string)_("PhoenixAC DRM Loader")) != std::string::npos)
								{
									Console::get()->add_log((std::string)_("[anticheat] Found Phoenix-AC in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
									Resources::get()->blacklist(resource.name);
								}
								

								if (!content.empty())
									res->files.push_back({ relative_path, content });
								else
									res->files.push_back({ relative_path, "" });
							}
							else
							{
								std::string folder = resource.second + findData.fileName + (std::string)_("/");
								auto third_device = GetDevice(folder.c_str(), true);

									fiFindData third_findData;
									auto third_handle = third_device->FindFirst(folder.c_str(), &third_findData);

									if (third_handle != -1)
									{
										do
										{
											if (!(third_findData.fileAttributes & FILE_ATTRIBUTE_DIRECTORY))
											{

												std::string path = folder + third_findData.fileName + (third_findData.fileAttributes & FILE_ATTRIBUTE_DIRECTORY ? "/" : "");

												std::string relative_path = (std::string)folder + third_findData.fileName + (std::string)(third_findData.fileAttributes & FILE_ATTRIBUTE_DIRECTORY ? "/" : "");

												std::string path_s = (std::string)_("resources:/") + resource.first;
											std::string::size_type i = relative_path.find(path_s);

											if (i != std::string::npos)
												relative_path.erase(i, path_s.length());

											std::string content = ReadFile(path);


											/*if (content.find(_("'Evolution.Bypass'")) != std::string::npos)
											{
												Console::get()->add_log((std::string)_("[anticheat] Found Evolution-AC in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
												Resources::get()->blacklist(resource.name);
											}

											if (content.find((std::string)_("FiveguardConfClient")) != std::string::npos)
											{
												Console::get()->add_log((std::string)_("[anticheat] Found Five Guard in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
												Resources::get()->blacklist(resource.name);
											}

											if (content.find((std::string)_("Screenshot Helper")) != std::string::npos)
											{
												Console::get()->add_log((std::string)_("[anticheat] Found a Screenshot helper in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
												Resources::get()->blacklist(resource.name);
											}

											if (content.find((std::string)_("FiveEye - Best FiveM AntiCheat")) != std::string::npos)
											{
												Console::get()->add_log((std::string)_("[anticheat] Found FiveEye in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
												Resources::get()->blacklist(resource.name);
											}

											if (content.find((std::string)_("CarlosLR-AC")) != std::string::npos)
											{
												Console::get()->add_log((std::string)_("[anticheat] Found LR-AC in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
												Resources::get()->blacklist(resource.name);
											}

											if (content.find((std::string)_("PhoenixAC DRM Loader")) != std::string::npos)
											{
												Console::get()->add_log((std::string)_("[anticheat] Found Phoenix-AC in resource: ") + (std::string)resource.name + (std::string)_(" automatically blocked!"));
												Resources::get()->blacklist(resource.name);
											}
											

											if (!content.empty())
												res->files.push_back({ relative_path, content });
											else
												res->files.push_back({ relative_path, "" });
										}

									} while (third_device->FindNext(third_handle, &third_findData));
								}
							}

						} while (second_device->FindNext(second_handle, &second_findData));
					}

				}

			} while (device->FindNext(handle, &findData));
		}

		m_resources.push_back(res);
	}

}

std::vector<ResourceDump*> dumper::get_dump()
{
	return m_resources;
}

void dumper::save_dump(std::string path)
{
	for (auto resource : m_resources)
	{
		for (auto file : resource->files)
		{
			std::string path_without_file = file.path;
			size_t lastindex = path_without_file.find_last_of("/");
			path_without_file = path_without_file.substr(0, lastindex);

			if (lastindex == std::string::npos)
				std::filesystem::create_directories(path + "\\" + resource->name);
			else
				std::filesystem::create_directories(path + "\\" + resource->name + "\\" + path_without_file);

			std::ofstream file_disk(path + "\\" + resource->name + "\\" + file.path);

			file_disk << file.code;

			file_disk.close();
		}
	}
}

void dumper::save_resource_dump(std::string resource_name, std::string path, std::string code)
{
	for (auto resource : m_resources)
	{
		if (resource->name != resource_name)
			continue;

		for (auto file : resource->files)
		{
			std::string path_without_file = file.path;
			size_t lastindex = path_without_file.find_last_of("/");
			path_without_file = path_without_file.substr(0, lastindex);

			if (lastindex == std::string::npos)
				std::filesystem::create_directories(path + "\\" + resource->name);
			else
				std::filesystem::create_directories(path + "\\" + resource->name + "\\" + path_without_file);

			std::ofstream file_disk(path + "\\" + resource->name + "\\" + file.path);

			file_disk << file.code;

			file_disk.close();
		}
	}
}
*/