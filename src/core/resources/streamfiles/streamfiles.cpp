#include "streamfiles.h"

#include "../../../misc/memory/memory.h"
#include "../../../misc/xor/xor.h"
#include "../resources/resources.h"
#include "../../../invoker/invoker.h"
#include "../../../dependencies/imgui/imgui.h"
#include "../../misc/net/net.h"

#define STB_IMAGE_IMPLEMENTATION
#include "../../../menu/renderer/misc/file_dialog/ImFileDialog.h"
namespace streamfiles
{
	std::vector<stream_file_t> m_streamfiles_dump;
	char m_stream_searchbar[28];

	bool m_dumping;
	int m_current_stream;
	int m_total_streams;
	std::string m_current_stream_name = _("none");
	std::string m_selected_stream;
}

#include <set>
#include <filesystem>
#include <fstream>

namespace streamfiles
{
	std::vector<stream_file_t> m_dump;
}

std::set<std::string>* g_customStreamingFileRefs;

bool streamfiles::init(std::string pattern_s, std::string mask)
{
	__int64 gta_streaming_five = memory::get_module_a(_("gta-streaming-five.dll"));

	if(gta_streaming_five)
	{
		__int64 pattern = (__int64)memory::find_pattern_image((PCHAR)gta_streaming_five, pattern_s.data(), mask.data()); // "\x48\x8B\x3D\x00\x00\x00\x00\x48\x3B\x1F\x75\x3C\x80\x7E\x19\x00\x74\x36" "xxx????xxxxxxxxxxx"

		g_customStreamingFileRefs = (std::set<std::string>*)(pattern + *reinterpret_cast<int*>(pattern + 0x3) + 0x7);
	}

	return true;
}

std::vector<stream_file_t> streamfiles::dump()
{
	m_dump.clear();

	std::set<std::string> streamfiles = *g_customStreamingFileRefs;

	for (auto streamfile : streamfiles)
	{
		bool found = false;
		int found_at = 0;

		auto dot = streamfile.find(".");

		if (dot != std::string::npos)
		{
			std::string file_name = streamfile.substr(0, dot);
			for (auto dumped : m_dump)
			{
				if (dumped.name == file_name)
				{
					found = true;
					break;
				}

				found_at++;
			}

			if (found)
				m_dump.at(found_at).files.push_back(streamfile);
			else
			{
				stream_file_t stream_file;

				stream_file.name = file_name;
				stream_file.files.push_back(streamfile);

				m_dump.push_back(stream_file);
			}
		}
	}

	return m_dump;
}

static size_t get_write_function(void* data, size_t size, size_t nmemb, void* userp)
{
	size_t realsize = size * nmemb;

	std::string* str = static_cast<std::string*>(userp);

	str->append(static_cast<char*>(data), realsize);

	return realsize;
}

void streamfiles::save_file(std::string ip, std::string name, std::string path)
{
	auto resource_list = resources::get_resource_list();

	std::string resource = "";

	for (auto streamfiles : m_dump)
	{
		if (streamfiles.name == name)
		{
			for (auto file : streamfiles.files)
			{	
				if (resource.empty())
				{
					for (auto resources : resource_list)
					{
						std::string url = _("http://") + ip + _("/files/") + resources.first + ("/") + file;

						/*
						auto request = get_request(url);

						if (request.first == 200)
						{
							resource = resources.first;

							std::filesystem::create_directories(path + _("streams\\") + streamfiles.name);

							std::ofstream file_disk(path + _("streams\\") + streamfiles.name + "\\" + file);

							file_disk << request.second;

							file_disk.close();
						}
						*/
					}
				}
				else
				{
					std::string url = _("http://") + ip + _("/files/") + resource + ("/") + file;

					/*
					auto request = get_request(url);

					if (request.first == 200)
					{
						std::filesystem::create_directories(path + _("streams\\") + streamfiles.name);

						std::ofstream file_disk(path + _("streams\\") + streamfiles.name + "\\" + file);

						file_disk << request.second;

						file_disk.close();
					}
					*/
				}
			}
		}
	}
}

void streamfiles::save_all(std::string ip, std::string path)
{
	std::thread([ip, path] 
	{
		m_dumping = true;
		m_total_streams = 0;

		for (auto stream : m_streamfiles_dump)
			for (auto files : stream.files)
				m_total_streams++;

		std::string ip_clean = ip.substr(0, ip.find(_(":")));

		{
			auto resource_list = resources::get_resource_list();

			std::string resource = "";

			int i = 0;

			for (auto streamfiles : m_dump)
			{
				for (auto file : streamfiles.files)
				{
					if (resource.empty())
					{
						for (auto resources : resource_list)
						{
							std::string url = _("http://") + ip + _("/files/") + resources.first + ("/") + file;

							/*
							auto request = get_request(url);

							if (request.first == 200)
							{
								m_current_stream_name = file;

								resource = resources.first;

								std::filesystem::create_directories(path + _("streams\\") + streamfiles.name);

								std::ofstream file_disk(path + _("streams\\") + streamfiles.name + "\\" + file);

								file_disk << request.second;

								file_disk.close();

								i++;
								m_current_stream = i;
							}
							*/
						}
					}
					else
					{
						std::string url = _("http://") + ip + _("/files/") + resource + ("/") + file;

						/*
						auto request = get_request(url);

						if (request.first == 200)
						{
							std::filesystem::create_directories(path + _("streams\\") + streamfiles.name);

							m_current_stream_name = file;

							std::ofstream file_disk(path + _("streams\\") + streamfiles.name + "\\" + file);

							file_disk << request.second;

							file_disk.close();

							i++;
							m_current_stream = i;
						}
						*/
					}
				}
			}
		}
		m_dumping = false;
	}).detach();
}

void streamfiles::draw()
{
	if (ImGui::Button(_("Dump##Streams")))
		m_streamfiles_dump = dump();

	ImGui::SameLine();

	if (ImGui::Button(_("Save All##Streams")))
		ifd::FileDialog::Instance().Open(_("SaveAllStrimz"), _("Select a Directory"), _(""));

	if (ifd::FileDialog::Instance().IsDone(_("SaveAllStrimz")))
	{
		if (ifd::FileDialog::Instance().HasResult()) 
		{
			std::string result = ifd::FileDialog::Instance().GetResult().string();

			std::string ip_str = net::get_ip_with_port();

			save_all(ip_str, result);
		}

		ifd::FileDialog::Instance().Close();
	}

	ImGui::Separator();

	if (m_dumping)
	{
		std::string name_copy = m_current_stream_name;

		ImGui::Text(_("%d/%d Current: %s"), m_current_stream, m_total_streams, name_copy.c_str());
	}

	ImGui::InputText(_("Search"), m_stream_searchbar, 28);

	for (auto stream : m_streamfiles_dump)
		if (stream.name.find(m_stream_searchbar) != std::string::npos)
			if (ImGui::CollapsingHeader(stream.name.c_str()))
			{
				for (auto files : stream.files)
					ImGui::Text(files.c_str());

				if (ImGui::Button((_("Save##") + stream.name).c_str()))
				{
					m_selected_stream = stream.name;
					ifd::FileDialog::Instance().Open(_("SaveSingleStrimz"), _("Select a Directory"), _(""));
				}

				if (ifd::FileDialog::Instance().IsDone(_("SaveSingleStrimz")))
				{
					if (ifd::FileDialog::Instance().HasResult()) 
					{
						std::string result = ifd::FileDialog::Instance().GetResult().string();

						std::string ip_str = net::get_ip_with_port();

						save_file(ip_str, m_selected_stream, result);
					}

					ifd::FileDialog::Instance().Close();
				}
			}

	ImGui::EndTabItem();
}