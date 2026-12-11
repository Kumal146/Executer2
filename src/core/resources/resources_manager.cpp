#include "resources_manager.h"

#include "resources/resources.h"
#include "eventlogger/eventlogger.h"
#include "dumper/dumper.h"
#include "streamfiles/streamfiles.h"

#include "../misc/net/net.h"
#include "../../misc/memory/memory.h"
#include "../console/console.h"
#include "../executor/executor.h"

#include "../../dependencies/imgui/imgui.h"

#include <regex>
#include <sstream>

char resource_searchbar[28];
char triggers_searchbar[48];

struct selected_event
{
	std::string eventName;
	std::string eventPayload;
	std::string id;
};

struct resource_trigger
{
	std::string name;
	std::vector<std::string> triggers;
};

std::vector<resource_trigger> resource_triggers;

selected_event g_client_selected_event;
selected_event g_server_selected_event;
std::string selected_blocked_server_event;
std::string selected_blocked_client_event;
char block_client_event[50];
char block_server_event[50];

bool log_client;
bool log_server;

void resources_manager::draw()
{
	if (ImGui::BeginTabBar(_("OnlineTabs")))
	{
		if (ImGui::BeginTabItem(_("Stopper")))
		{
			ImGui::InputText(_("Search"), resource_searchbar, 28);

			for (auto resource : resources::get_resources())
			{
				if (resource.find(resource_searchbar) != std::string::npos)
				{
					ImGui::Separator();

					if (ImGui::TreeNode(resource.c_str()))
					{
						
						if (ImGui::Button((_("Stop##") + resource).c_str(), ImVec2(90, 25)))
							resources::stop_resource(resource);

						if (ImGui::Button((_("Start##") + resource).c_str(), ImVec2(90, 25)))
							resources::start_resource(resource);
						
						ImGui::Text((_("Status: ") + resources::get_resource_state(resource)).c_str());

						ImGui::TreePop();
					}
				}
			}
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem(_("Dumper")))
		{
			if (ImGui::Button(_("Dump")))
				Dumper::get()->dump();

			ImGui::SameLine();

			if (ImGui::Button(_("Save Dump")))
				Dumper::get()->save_dump((std::string)_("C:\\executer\\dumps\\") + (std::string)net::get_ip());

			for (auto resource : Dumper::get()->get_dump())
				if (ImGui::CollapsingHeader(resource.name.c_str()))
					for (auto files : resource.files)
						if (ImGui::TreeNode((files.path + (std::string)_("##") + resource.name).c_str()))
						{
							if (!files.code.empty())
								ImGui::Text(files.code.c_str());

							ImGui::TreePop();
						}

			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem(_("Streams")))
			streamfiles::draw();

		if (ImGui::BeginTabItem(_("Logger")))
		{
			if (ImGui::BeginTabBar(_("##EventsTabs")))
			{
				if (ImGui::BeginTabItem(_("Server")))
				{
					ImGui::Checkbox(_("Log Server Events"), &log_server);

					std::vector<event_t> server_events = event_logger::get_server_events();

					ImGui::ListBoxHeader(_("##ServerEvents"), { 330,226 });

					int id = 0;

					for (auto event : server_events)
					{
						if (ImGui::Selectable((_("[") + event.resource + _("] ") + event.eventName + _(" ") + event.eventPayload + _("##") + std::to_string(id)).c_str(), ((event.eventName + " " + event.eventPayload + "##" + std::to_string(id)) == g_server_selected_event.id)))
						{
							g_server_selected_event.id = (event.eventName + " " + event.eventPayload + _("##") + std::to_string(id));
							g_server_selected_event.eventName = event.eventName;
							g_server_selected_event.eventPayload = event.eventPayload;
						}

						id++;
					}

					ImGui::ListBoxFooter();

					if (ImGui::Button(_("Copy")) && !g_server_selected_event.id.empty())
					{
						std::string clean_payload = g_server_selected_event.eventPayload;

						if (g_server_selected_event.eventPayload.empty() || g_server_selected_event.eventPayload == _("[]"))
							ImGui::SetClipboardText((_("TriggerServerEvent('") + g_server_selected_event.eventName + _("')")).c_str());
						else
						{
							clean_payload = clean_payload.substr(1, clean_payload.size());
							clean_payload.pop_back();

							ImGui::SetClipboardText((_("TriggerServerEvent('") + g_server_selected_event.eventName + _("', ") + clean_payload + _(")")).c_str());
						}
					}

					ImGui::SameLine();

					if (ImGui::Button(_("Run")) && !g_server_selected_event.id.empty())
					{
						LuaRuntime* runtime = new LuaRuntime;

						std::string clean_payload = g_server_selected_event.eventPayload;

						clean_payload = clean_payload.substr(1, clean_payload.size());
						clean_payload.pop_back();

						runtime->RunInternal(_("TriggerServerEvent([[") + g_server_selected_event.eventName + _("]], ") + clean_payload + _(")"));
					}

					ImGui::SameLine();

					if (ImGui::Button(_("Clear")) && !g_server_selected_event.id.empty())
						event_logger::clear_server_events();

					ImGui::SameLine();

					if (ImGui::Button(_("Block")) && !g_server_selected_event.id.empty())
						event_logger::block_server_event(g_server_selected_event.eventName);

					ImGui::EndTabItem();
				}

				if (ImGui::BeginTabItem(_("Client")))
				{
					ImGui::Checkbox(_("Log Client Events"), &log_client);

					ImGui::ListBoxHeader(_("##ClientEvents"), { 330,226 });

					int id = 0;

					std::vector<event_t> client_events = event_logger::get_client_events();

					for (auto event : client_events)
					{
						if (ImGui::Selectable((_("[") + event.resource + _("] ") + event.eventName + " " + event.eventPayload + _("##") + std::to_string(id)).c_str(), ((event.eventName + " " + event.eventPayload + "##" + std::to_string(id)) == g_client_selected_event.id)))
						{
							g_client_selected_event.id = (event.eventName + " " + event.eventPayload + _("##") + std::to_string(id));
							g_client_selected_event.eventName = event.eventName;
							g_client_selected_event.eventPayload = event.eventPayload;
						}

						id++;
					}

					ImGui::ListBoxFooter();

					if (ImGui::Button(_("Copy")) && !g_client_selected_event.id.empty())
					{
						if (g_client_selected_event.eventPayload.empty() || g_client_selected_event.eventPayload == _("[]"))
							ImGui::SetClipboardText((_("TriggerEvent('") + g_client_selected_event.eventName + _("')")).c_str());
						else
						{
							std::string clean_payload = g_client_selected_event.eventPayload;

							clean_payload = clean_payload.substr(1, clean_payload.size());
							clean_payload.pop_back();

							ImGui::SetClipboardText((_("TriggerEvent('") + g_client_selected_event.eventName + _("', ") + clean_payload + _(")")).c_str());
						}
					}

					if (ImGui::Button(_("Run")) && !g_client_selected_event.id.empty())
					{
						LuaRuntime* runtime = new LuaRuntime;

						std::string clean_payload = g_client_selected_event.eventPayload;

						clean_payload = clean_payload.substr(1, clean_payload.size());
						clean_payload.pop_back();

						runtime->RunInternal(_("TriggerEvent([[") + g_client_selected_event.eventName + _("]], ") + clean_payload + _(")"));
					}

					if (ImGui::Button(_("Clear")) && !g_client_selected_event.id.empty())
						event_logger::clear_client_events();


					if (ImGui::Button(_("Block")) && !g_client_selected_event.id.empty())
						event_logger::block_client_event(g_client_selected_event.eventName);

					ImGui::EndTabItem();
				}

				ImGui::EndTabBar();
			}

			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem(_("Blocker")))
		{
			if (ImGui::BeginTabBar(_("##EventsTabs")))
			{
				if (ImGui::BeginTabItem(_("Server")))
				{
					std::vector<std::string> blocked_server_events = event_logger::get_server_blocked_events();

					ImGui::ListBoxHeader(_("##ServerEvents"), { 330,226 });

					for (auto blocked_event : blocked_server_events)
					{
						if (ImGui::Selectable(blocked_event.c_str(), (blocked_event == selected_blocked_server_event)))
							selected_blocked_server_event = blocked_event;
					}

					ImGui::ListBoxFooter();

					if (ImGui::Button(_("Unblock")))
						event_logger::unblock_server_event(selected_blocked_server_event);


					ImGui::InputText(_("##BlockServerEvent"), block_server_event, IM_ARRAYSIZE(block_server_event));

					ImGui::SameLine();

					if (ImGui::Button(_("Block")))
						event_logger::block_server_event(block_server_event);

					ImGui::EndTabItem();
				}

				if (ImGui::BeginTabItem(_("Client")))
				{
					ImGui::ListBoxHeader(_("##ClientEvents"), { 330,226 });

					std::vector<std::string> blocked_client_events = event_logger::get_client_blocked_events();

					for (auto blocked_event : blocked_client_events)
					{
						if (ImGui::Selectable(blocked_event.c_str(), (blocked_event == selected_blocked_client_event)))
							selected_blocked_client_event = blocked_event;
					}

					ImGui::ListBoxFooter();

					if (ImGui::Button(_("Unblock")))
						event_logger::unblock_client_event(selected_blocked_client_event);


					ImGui::InputText(_("##BlockClientEvent"), block_client_event, IM_ARRAYSIZE(block_client_event));

					ImGui::SameLine();

					if (ImGui::Button(_("Block")))
						event_logger::block_client_event(block_client_event);

					ImGui::EndTabItem();
				}

				ImGui::EndTabBar();
			}

			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem(_("Triggers")))
		{
			ImGui::InputText(_("Search"), triggers_searchbar, 48);

			
			for (auto resource : Dumper::get()->get_dump())
			{
				bool found = false;

				for (int i = 0; i < resource_triggers.size(); i++)
					if (resource_triggers.at(i).name == resource.name)
					{
						found = true;

						break;
					}

				if (!found)
				{
					resource_trigger trigger;

					trigger.name = resource.name;

					std::vector<std::string> tempy;

					for (auto files : resource.files)
					{
						if (!files.code.empty())
						{
							std::regex pattern(_("TriggerServerEvent\\([^()]*\\(([^()]|\\(([^()]+)\\))*\\)[^()]*\\)"));

							auto words_begin = std::sregex_iterator(files.code.begin(), files.code.end(), pattern);
							auto words_end = std::sregex_iterator();

							for (std::sregex_iterator i = words_begin; i != words_end; ++i)
							{
								std::smatch match = *i;

								std::string buff;

								buff.resize(128);

								memory::_memset((uint8_t*)buff.data(), 0, 128);
								memory::_memcpy((uint8_t*)buff.data(), (uint8_t*)match.str().data(), match.str().length());

								tempy.push_back(buff);
							}
						}

						ImGui::TreePop();
					}

					trigger.triggers = tempy;

					resource_triggers.push_back(trigger);
				}

				bool should_draw = false;

				for (auto trigger : resource_triggers)
				{
					if (trigger.name == resource.name)
						for (auto buff : trigger.triggers)
						{
							if (buff.find(triggers_searchbar) != std::string::npos)
								should_draw = true;
						}
				}

				if(should_draw)
					if (ImGui::CollapsingHeader(resource.name.c_str()))
					{
						for (auto trigger : resource_triggers)
							if (trigger.name == resource.name)
							{
								int i2 = 0;

								for (auto buff : trigger.triggers)
								{
									std::string buff_str(buff, 255);

									if (buff_str.find(triggers_searchbar) != std::string::npos)
									{
										std::stringstream ss;

										ss << i2;

										ImGui::InputText((_("##uwu") + ss.str()).c_str(), buff.data(), 128);

										ImGui::SameLine();

										if (ImGui::Button((_("Execute##") + ss.str()).c_str()))
										{
											LuaRuntime* runtime = new LuaRuntime;

											runtime->Run(buff_str);
											runtime->Stop();

											delete runtime;
										}
									}

									i2++;
								}

								break;
							}
					}
			}
			

			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem(_("Console")))
		{
			console::draw();
		}

		ImGui::EndTabBar();
	}

	event_logger::set_log_client_events(log_client);
	event_logger::set_log_server_events(log_server);

	ImGui::EndTabItem();
}