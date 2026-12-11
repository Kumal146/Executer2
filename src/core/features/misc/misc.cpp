#include "misc.h"

#include "../../../invoker/natives.h"
#include "../../../dependencies/imgui/imgui.h"
#include "../../../misc/xor/xor.h"
#include "../../../dependencies/imgui/imgui_internal.h"
#include "../../misc/net/net.h"
#include "../../../menu/renderer/renderer.h"
#include "../../../menu/renderer/fonts/color.h"

namespace misc {
	char plate_text[8] = "";
	ImColor primary_color = ImColor(255, 255, 255);
	ImColor secondary_color = ImColor(255, 255, 255);
	float color1[4] = { 255.f, 255.f, 255.f, 255.f };
	float color2[4] = { 255.f, 255.f, 255.f, 255.f };
	int m_speed = 1;
	bool m_boost, m_vhgod;
}

auto misc::speed(bool enabled) -> void
{
	static bool cached;
	static int cached2;

	if (enabled != cached) {

		auto veh1 = PED::GET_VEHICLE_PED_IS_IN(PLAYER::PLAYER_PED_ID(), true);

		if (enabled)
			VEHICLE::MODIFY_VEHICLE_TOP_SPEED(veh1, m_speed);
		else
			VEHICLE::MODIFY_VEHICLE_TOP_SPEED(veh1, 1);
	}
	else if (cached2 == m_speed) {

		auto veh1 = PED::GET_VEHICLE_PED_IS_IN(PLAYER::PLAYER_PED_ID(), true);

		VEHICLE::MODIFY_VEHICLE_TOP_SPEED(veh1, m_speed);
	}

	cached2 = m_speed;
	cached = enabled;
}

auto misc::vehiclegodmode(bool enabled) -> void
{
	static bool cached;

	if (enabled != cached) {

		auto veh1 = PED::GET_VEHICLE_PED_IS_IN(PLAYER::PLAYER_PED_ID(), true);
		ENTITY::SET_ENTITY_INVINCIBLE(veh1, enabled);
	}

	cached = enabled;
}

void misc::draw()
{
	ImGui::BeginChild(E("Vehicle Options"), ImVec2(240, 380));
	{
		ImGui::InputText(E("Plate Text"), plate_text, IM_ARRAYSIZE(plate_text));

		if (ImGui::Button(E("Update Plate")))
		{
			if (PED::IS_PED_IN_ANY_VEHICLE(PLAYER::PLAYER_PED_ID(), true)) {
				auto car = PED::GET_VEHICLE_PED_IS_IN(PLAYER::PLAYER_PED_ID(), true);
				VEHICLE::SET_VEHICLE_NUMBER_PLATE_TEXT(car, plate_text);
			}
		}

		if (ImGui::ColorEdit4(E("Primary Color"), color1, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreview))
		{
			primary_color.Value.x = color1[0];
			primary_color.Value.y = color1[1];
			primary_color.Value.z = color1[2];
			primary_color.Value.w = color1[3];
		}

		if (ImGui::ColorEdit4(E("Secondary Color"), color2, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreview))
		{
			secondary_color.Value.x = color2[0];
			secondary_color.Value.y = color2[1];
			secondary_color.Value.z = color2[2];
			secondary_color.Value.w = color2[3];
		}

		if (ImGui::Button(E("Update Color")))
		{
			if (PED::IS_PED_IN_ANY_VEHICLE(PLAYER::PLAYER_PED_ID(), true)) {
				auto current_vehicle = PED::GET_VEHICLE_PED_IS_IN(PLAYER::PLAYER_PED_ID(), true);

				VEHICLE::SET_VEHICLE_CUSTOM_PRIMARY_COLOUR(current_vehicle, primary_color.Value.x, primary_color.Value.y, primary_color.Value.z);
				VEHICLE::SET_VEHICLE_CUSTOM_SECONDARY_COLOUR(current_vehicle, secondary_color.Value.x, secondary_color.Value.y, secondary_color.Value.z);

			}
		}

		if (ImGui::Button(E("Repair Vehicle")))
		{
			if (PED::IS_PED_IN_ANY_VEHICLE(PLAYER::PLAYER_PED_ID(), true)) {
				auto current_vehicle = PED::GET_VEHICLE_PED_IS_IN(PLAYER::PLAYER_PED_ID(), true);
				VEHICLE::SET_VEHICLE_BODY_HEALTH(current_vehicle, 1000.0);
				VEHICLE::SET_DISABLE_VEHICLE_ENGINE_FIRES(current_vehicle, true);
				VEHICLE::_SET_VEHICLE_WHEELS_DEAL_DAMAGE(current_vehicle, false);
				VEHICLE::SET_VEHICLE_FIXED(current_vehicle);
				VEHICLE::SET_VEHICLE_TYRE_FIXED(current_vehicle, true);
			}
		}

		if (ImGui::Button(E("Max Vehicle")))
		{
			auto veh = PED::GET_VEHICLE_PED_IS_IN(PLAYER::PLAYER_PED_ID(), true);

			VEHICLE::SET_VEHICLE_FIXED(veh);
			VEHICLE::SET_VEHICLE_DIRT_LEVEL(veh, 0.0);
			VEHICLE::SET_VEHICLE_LIGHTS(veh, 0);
			VEHICLE::SET_VEHICLE_BURNOUT(veh, false);
			VEHICLE::_SET_VEHICLE_LIGHTS_MODE(veh, 0);
			VEHICLE::SET_VEHICLE_MOD_KIT(veh, 0);
			VEHICLE::SET_VEHICLE_WHEEL_TYPE(veh, 7);
			int numMods;

			for (int i = 0; i < 13; i++) {
				numMods = VEHICLE::GET_NUM_VEHICLE_MODS(veh, i);
				VEHICLE::SET_VEHICLE_MOD(veh, i, numMods - 1, false);
			}

			VEHICLE::SET_VEHICLE_MOD(veh, 14, 16, false);
			numMods = VEHICLE::GET_NUM_VEHICLE_MODS(veh, 15);
			VEHICLE::SET_VEHICLE_MOD(veh, 15, numMods - 2, false);

			for (int i = 16; i <= 22; i++) {
				VEHICLE::TOGGLE_VEHICLE_MOD(veh, i, true);
			}

			VEHICLE::SET_VEHICLE_MOD(veh, 23, 1, false);
			VEHICLE::SET_VEHICLE_MOD(veh, 24, 1, false);
			numMods = VEHICLE::GET_NUM_VEHICLE_MODS(veh, 25);
			VEHICLE::SET_VEHICLE_MOD(veh, 25, numMods - 1, false);

			numMods = VEHICLE::GET_NUM_VEHICLE_MODS(veh, 27);
			VEHICLE::SET_VEHICLE_MOD(veh, 27, numMods - 1, false);
			numMods = VEHICLE::GET_NUM_VEHICLE_MODS(veh, 28);
			VEHICLE::SET_VEHICLE_MOD(veh, 28, numMods - 1, false);

			numMods = VEHICLE::GET_NUM_VEHICLE_MODS(veh, 30);
			VEHICLE::SET_VEHICLE_MOD(veh, 30, numMods - 1, false);

			numMods = VEHICLE::GET_NUM_VEHICLE_MODS(veh, 33);
			VEHICLE::SET_VEHICLE_MOD(veh, 33, numMods - 1, false);
			numMods = VEHICLE::GET_NUM_VEHICLE_MODS(veh, 34);
			VEHICLE::SET_VEHICLE_MOD(veh, 34, numMods - 1, false);
			numMods = VEHICLE::GET_NUM_VEHICLE_MODS(veh, 35);
			VEHICLE::SET_VEHICLE_MOD(veh, 35, numMods - 1, false);
			numMods = VEHICLE::GET_NUM_VEHICLE_MODS(veh, 38);
			VEHICLE::SET_VEHICLE_MOD(veh, 38, numMods - 1, true);

			VEHICLE::SET_VEHICLE_WINDOW_TINT(veh, 1);
			VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(veh, false);
			VEHICLE::SET_VEHICLE_NUMBER_PLATE_TEXT_INDEX(veh, 5);
		}

		ImGui::Checkbox(E("Engine Boost"), &m_boost);

		if (m_boost)
			ImGui::SliderInt(E("Engine-Power Multiplier"), &m_speed, 0, 500);

		if (ImGui::Button(E("Clean Vehicle")))
		{
			if (PED::IS_PED_IN_ANY_VEHICLE(PLAYER::PLAYER_PED_ID(), true)) {
				auto car = PED::GET_VEHICLE_PED_IS_IN(PLAYER::PLAYER_PED_ID(), true);
				VEHICLE::SET_VEHICLE_DIRT_LEVEL(car, 0);
			}
		}

		if (ImGui::Button(E("Open all Doors")))
		{
			if (PED::IS_PED_IN_ANY_VEHICLE(PLAYER::PLAYER_PED_ID(), true)) {
				auto car = PED::GET_VEHICLE_PED_IS_IN(PLAYER::PLAYER_PED_ID(), true);
				for (int i = 1; i < 7; i++) {
					VEHICLE::SET_VEHICLE_DOOR_OPEN(car, i, true, true);
				}
			}
		}

		if (ImGui::Button(E("Close all Doors")))
		{
			if (PED::IS_PED_IN_ANY_VEHICLE(PLAYER::PLAYER_PED_ID(), true)) {
				auto car = PED::GET_VEHICLE_PED_IS_IN(PLAYER::PLAYER_PED_ID(), true);
				for (int i = 1; i < 7; i++) {
					VEHICLE::SET_VEHICLE_DOOR_SHUT(car, i, true);
				}
			}
		}
	}
	ImGui::EndChild();
}

void misc::tick() {
	vehiclegodmode(m_vhgod);
	speed(m_boost);
}