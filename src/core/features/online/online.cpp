#include "online.h"

#include "../../../invoker/Natives.h"
#include "../../../dependencies/imgui/imgui.h"
#include "../../../misc/xor/xor.h"

#include "../aimbot/aimbot.h"

#include <iostream>
#include <string>
#include <sstream>

namespace online
{
	__int32 m_selected_player;
	__int32 m_selected_vehicle;
}

std::vector<__int32> get_vehicles()
{
	std::vector<__int32> buf;

	__int32 veh;
	__int32 pair = invoker::Invoke<__int32>(0x15E55694, &veh);

	while (true)
	{
		__int32 next_veh;

		auto pair_next = invoker::Invoke<__int32>(0x8839120D, pair, &next_veh);

		if (!pair_next)
			break;
		else
			buf.push_back(next_veh);
	}

	invoker::Invoke<__int32>(0x9227415A, pair);

	return buf;
}

float distance_to(PVector3 v, PVector3 v2)
{
	return float(sqrtf(powf(v.x - v2.x, 2.0) + powf(v.y - v2.y, 2.0) + powf(v.z - v2.z, 2.0)));
}

void online::draw()
{

	ImGui::BeginGroup();
	{
		ImGui::BeginChild(E("PlayerList"), ImVec2(240, 186));
		{
			if (ImGui::BeginListBox("##", ImVec2(ImGui::GetWindowSize().x - 40, ImGui::GetWindowSize().y - 166)))
			{
				for (int i = 0; i <= 128; i++)
				{
					bool is_active = NETWORK::NETWORK_IS_PLAYER_ACTIVE(i);

					if (!is_active)
						continue;


					auto name = PLAYER::GET_PLAYER_NAME(i);

					if (ImGui::Selectable(name, (i == m_selected_player))) {
						if (ImGui::IsItemClicked()) {
							m_selected_player = i;
						}
					}
				}
				ImGui::EndListBox();
			}
		}
		ImGui::EndChild();

		ImGui::BeginChild(E("VehicleList"), ImVec2(240, 185));
		{
			if (ImGui::BeginListBox("##", ImVec2(ImGui::GetWindowSize().x - 40, ImGui::GetWindowSize().y - 165))) {
				auto vehicle_list = get_vehicles();
				auto self_coords = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), true);

				std::vector<std::pair<int, float>> sorted_vehicles;

				for (auto vehicle : vehicle_list)
				{
					if (!vehicle || vehicle == 0)
						continue;

					PVector3 coords = ENTITY::GET_ENTITY_COORDS(vehicle, true);
					float distance = distance_to(coords, self_coords);

					sorted_vehicles.push_back(std::make_pair(vehicle, distance));
				}

				std::sort(sorted_vehicles.begin(), sorted_vehicles.end(), [](const auto& a, const auto& b) {
					return a.second < b.second;
				});

				for (const auto& pair : sorted_vehicles)
				{
					auto vehicle = pair.first;
					auto entity_model = ENTITY::GET_ENTITY_MODEL(vehicle);
					auto name = VEHICLE::GET_DISPLAY_NAME_FROM_VEHICLE_MODEL(entity_model);

					static int unique_id = 1;
					std::string name_str(name, strlen(name));

					int position = std::distance(sorted_vehicles.begin(), std::find(sorted_vehicles.begin(), sorted_vehicles.end(), pair));
					name_str += "##" + std::to_string(position);

					bool is_selected = (m_selected_vehicle == vehicle);

					if (ImGui::Selectable(name_str.c_str(), (vehicle == m_selected_vehicle))) {

						if (ImGui::IsItemClicked()) {
							m_selected_vehicle = vehicle;
						}
					}
				}

				ImGui::EndListBox();
			}
		}
		ImGui::EndChild();
	}
	ImGui::EndGroup();

	ImGui::SameLine();

	ImGui::BeginGroup();
	{
		ImGui::BeginChild(E("Player Options"), ImVec2(240, 186));
		{
			auto playercoords = ENTITY::GET_ENTITY_COORDS(PLAYER::GET_PLAYER_PED(m_selected_player), true);

			if (playercoords.x != 0) {

				auto it = std::find(aimbot::Friend.begin(), aimbot::Friend.end(), PLAYER::GET_PLAYER_NAME(m_selected_player));
				if (it != aimbot::Friend.end()) {
					if (ImGui::Button(E("Remove Friend"), ImVec2(120, 20))) {
						int index = it - aimbot::Friend.begin();
						aimbot::Friend.erase(aimbot::Friend.begin() + index);
					}
				}
				else {
					if (ImGui::Button(E("Add Friend"), ImVec2(120, 20))) {
						aimbot::Friend.push_back(PLAYER::GET_PLAYER_NAME(m_selected_player));
					}
				}

				if (ImGui::Button(E("Teleport to Player"), ImVec2(120, 20))) {
					ENTITY::SET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), playercoords.x, playercoords.y, playercoords.z + 1.f, true, true, true, false);
				}

				if (ImGui::Button(E("Copy Outfit"), ImVec2(120, 20))) {
					PED::CLONE_PED_TO_TARGET(PLAYER::GET_PLAYER_PED(m_selected_player), PLAYER::PLAYER_PED_ID());
				}

				if (ImGui::Button(E("Give All Weapons"), ImVec2(120, 20))) {
					for (int i = 0; i < sizeof(weaponsList) / sizeof(weaponsList[0]); i++) {
						WEAPON::GIVE_WEAPON_TO_PED(PLAYER::GET_PLAYER_PED(m_selected_player), weaponsList[i], 200, false, false);
					}
				}

				if (ImGui::Button(E("Remove All Weapons"), ImVec2(120, 20))) {
					for (int i = 0; i < sizeof(weaponsList) / sizeof(weaponsList[0]); i++) {
						WEAPON::REMOVE_WEAPON_FROM_PED(PLAYER::GET_PLAYER_PED(m_selected_player), weaponsList[i]);
					}
				}

				if (ImGui::Button(E("Kill Player"), ImVec2(120, 20))) {
					Vector3 targetCoords = PED::GET_PED_BONE_COORDS(PLAYER::GET_PLAYER_PED(m_selected_player), 31086, 0, 0, 0);
					MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS(playercoords.x, playercoords.y, playercoords.z, targetCoords.x, targetCoords.y, targetCoords.z, 9000, 0, MISC::GET_HASH_KEY("WEAPON_PISTOL"), PLAYER::PLAYER_PED_ID(), true, false, 9000.0);
				}

				if (ImGui::Button(E("Taze Player"), ImVec2(120, 20))) {
					Vector3 targetCoords = PED::GET_PED_BONE_COORDS(PLAYER::GET_PLAYER_PED(m_selected_player), 31086, 0, 0, 0);
					MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS(playercoords.x, playercoords.y, playercoords.z, targetCoords.x, targetCoords.y, targetCoords.z, 1, 0, MISC::GET_HASH_KEY("WEAPON_STUNGUN"), PLAYER::PLAYER_PED_ID(), true, false, 9000.0);
				}
			}
		}
		ImGui::EndChild();

		ImGui::BeginChild(E("Vehicle Options"), ImVec2(240, 185));
		{
			auto carcoords = ENTITY::GET_ENTITY_COORDS(m_selected_vehicle, true);

			if (carcoords.x != 0) {

				if (ImGui::Button(E("Warp"), ImVec2(120, 20))) {
					NETWORK::NETWORK_REQUEST_CONTROL_OF_ENTITY(m_selected_vehicle);
					PED::SET_PED_INTO_VEHICLE(PLAYER::PLAYER_PED_ID(), m_selected_vehicle, -1);
				}

				if (ImGui::Button(E("Unlock Vehicle"), ImVec2(120, 20))) {
					VEHICLE::SET_VEHICLE_DOORS_LOCKED_FOR_ALL_PLAYERS(m_selected_vehicle, false);
				}

				if (ImGui::Button(E("Lock Vehicle"), ImVec2(120, 20))) {
					VEHICLE::SET_VEHICLE_DOORS_LOCKED_FOR_ALL_PLAYERS(m_selected_vehicle, true);
				}

				if (ImGui::Button(E("Fuck Vehicle"), ImVec2(120, 20))) {
					NETWORK::_NETWORK_CONCEAL_ENTITY(m_selected_vehicle, true);
				}
			}
		}
		ImGui::EndChild();
	}
	ImGui::EndGroup();
}

void online::tick()
{

}