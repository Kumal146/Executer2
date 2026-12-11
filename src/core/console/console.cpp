#include "console.h"

#include "../../dependencies/imgui/imgui.h"
#include "../../misc/xor/xor.h"
#include "../../misc/lazy_importer/lazy_importer.h"

struct notifications
{
	std::string msg;
	int timer;
	uint64_t start_time;
	ImColor col;
};
namespace console
{
	std::vector<std::pair<std::string, ImColor>> m_logs;
	std::vector<notifications> m_notifications;
	char m_cmd[2028] = "";

	std::vector<std::pair<std::string, ImColor>> get_logs();
}

std::vector<std::string> split_command(std::string command)
{
	std::vector<std::string> buffer;
	std::string temp;

	int index = 0;

	for (auto ch : command)
	{
		index++;

		if (ch != ' ')
			temp.push_back(ch);
		else
		{
			buffer.push_back(temp);
			temp.erase();
		}

		if (index == command.length())
			buffer.push_back(temp);
	}

	return buffer;
}

std::vector<std::pair<std::string, ImColor>> console::get_logs()
{
	std::vector<std::pair<std::string, ImColor>> logs_copy = m_logs;
	return logs_copy;
}

std::string console::handle_command(std::string command)
{
	auto cmd = split_command(command);

	if (cmd.at(0) == _("clear"))
		m_logs.clear();

	if (cmd.at(0) != _("clear"))
		m_logs.push_back({ command, ImColor(255,255,255) });

	if (cmd.at(0) == _("copy"))
		ImGui::SetClipboardText(m_logs.at(m_logs.size() - 2).first.c_str());

	return "";
}

void console::clear()
{
	m_logs.clear();
}

void console::log(std::string text, int r, int g, int b)
{
	m_logs.push_back({ text, { r, g, b } });
	m_notifications.push_back({ text, 5000, IMPORT(GetTickCount64)(), {r, g, b} });
}

void console::draw()
{
	ImGui::BeginChild(_("##ConsoleChild"), { 458 - 20 ,311 - 40 }, false, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoResize);

	for (auto log : console::get_logs())
		ImGui::TextColored(log.second, log.first.c_str());

	ImGui::EndChild();

	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 10);

	ImGui::PushItemWidth(ImGui::GetWindowSize().x - 20);

	ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(15 / 255.f, 15 / 255.f, 15 / 255.f, 1.f));
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(15 / 255.f, 15 / 255.f, 15 / 255.f, 1.f));

	if (ImGui::InputText(_("##Cmd"), m_cmd, IM_ARRAYSIZE(m_cmd), ImGuiInputTextFlags_EnterReturnsTrue))
	{
		console::handle_command(m_cmd);

		for (int i = 0; i < sizeof(m_cmd); i++)
			m_cmd[i] = NULL;
	}

	ImGui::PopStyleColor();
	ImGui::PopStyleColor();

	ImGui::EndTabItem();
}

void console::draw_overlay()
{
	ImDrawList* drawlist = ImGui::GetWindowDrawList();

	for (int i = 0; i < m_notifications.size(); i++)
	{
		int alpha = 255;

		if (m_notifications.at(i).start_time + 500 >= IMPORT(GetTickCount64)())
		{
			alpha = round(255 / 500.f * (IMPORT(GetTickCount64)() - m_notifications.at(i).start_time));
		}

		if (m_notifications.at(i).start_time + 4500 <= IMPORT(GetTickCount64)())
		{
			alpha = 255 - round(255 / 500.f * ((IMPORT(GetTickCount64)() - m_notifications.at(i).start_time) - 4500));
		}

		drawlist->AddText(ImVec2(5, 5 + i * (ImGui::CalcTextSize(m_notifications.at(i).msg.c_str()).y + 5)), m_notifications.at(i).col, m_notifications.at(i).msg.c_str());

		if (m_notifications.at(i).timer + m_notifications.at(i).start_time <= IMPORT(GetTickCount64)())
			m_notifications.erase(m_notifications.begin() + i);
	}
}