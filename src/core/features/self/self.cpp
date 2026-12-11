#include "self.h"

#include "../../../invoker/natives.h"
#include "../../../dependencies/imgui/imgui.h"
#include "../../../misc/xor/xor.h"
#include "../../../dependencies/imgui/imgui_internal.h"
#include "../../misc/net/net.h"
#include "../online/online.h"

#include <iostream>
#include <vector>
#include <cstdlib>
#include <ctime>

namespace self
{
	bool m_godmode, m_stamina, m_ragdoll, m_noclip, m_invisible, m_antihs, m_fastrun, m_glifegod, m_autoarm, m_autoarmxp, m_name, m_nocollision, m_fakedead, m_fastswim, m_superjump, m_nowater;
	int m_armor, m_health, m_hotkey_noclip;
	float m_noclipspeed = 0.1f;
	float m_fastrunspeed = 1.f;
}

std::vector<__int32> get_vehicles1()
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

#include "../../../misc/keybinds/keybinds.h"

auto self::godmode(bool enabled) -> void
{
	static bool cached;

	if (enabled != cached)
		ENTITY::SET_ENTITY_INVINCIBLE(PLAYER::PLAYER_PED_ID(), enabled);

	cached = enabled;
}

auto self::glifegodmode(bool enabled) -> void
{
	static bool cached;

	if (enabled != cached)
		ENTITY::SET_ENTITY_ONLY_DAMAGED_BY_RELATIONSHIP_GROUP(PLAYER::PLAYER_PED_ID(), enabled, 7841.120);

	cached = enabled;
}

auto self::superjump(bool enabled) -> void
{
	if (enabled)
		MISC::SET_SUPER_JUMP_THIS_FRAME(PLAYER::PLAYER_PED_ID());
}

auto self::invisible(bool enabled) -> void
{
	static bool cached;
	int alpha = 255;

	if (enabled == true)
		alpha = 0;
	else
		alpha = 255;

	if (enabled != cached)
		ENTITY::SET_ENTITY_ALPHA(PLAYER::PLAYER_PED_ID(), alpha, false);

	cached = enabled;
}

auto self::antihs(bool enabled) -> void
{
	static bool cached;

	if (enabled != cached)
		PED::SET_PED_SUFFERS_CRITICAL_HITS(PLAYER::PLAYER_PED_ID(), enabled);

	cached = enabled;
}

auto self::infinite_stamina(bool enabled) -> void
{
	if (enabled)
		invoker::Invoke<bool>(0xA9EC16C7, PLAYER::PLAYER_PED_ID(), invoker::Invoke<int>(0xD014AB79, PLAYER::PLAYER_PED_ID()));
}

auto self::fastrunspeed(bool enabled) -> void
{
	static bool cached;

	if (enabled != cached)
	{
		if (enabled)
			PLAYER::SET_RUN_SPRINT_MULTIPLIER_FOR_PLAYER(PLAYER::PLAYER_PED_ID(), m_fastrunspeed);
		else
			PLAYER::SET_RUN_SPRINT_MULTIPLIER_FOR_PLAYER(PLAYER::PLAYER_PED_ID(), 1.f);
	}

	cached = enabled;
}

auto self::nowater(bool enabled) -> void
{
	static bool cached;

	if (enabled != cached)
	{
		if (enabled)
			MISC::WATER_OVERRIDE_SET_STRENGTH(999999.0);
		else
			MISC::WATER_OVERRIDE_SET_STRENGTH(0.0);
	}

	cached = enabled;
}

auto self::noragdoll(bool enabled) -> void
{
	static bool cached;

	if (enabled != cached)
	{
		if (enabled)
			PED::SET_PED_CAN_RAGDOLL(PLAYER::PLAYER_PED_ID(), false);
		else
			PED::SET_PED_CAN_RAGDOLL(PLAYER::PLAYER_PED_ID(), true);
	}

	cached = enabled;
}

auto self::nocollison(bool enabled) -> void
{
	static bool cached;

	if (enabled != cached)
	{
		if (enabled) {

			auto vehicle_list = get_vehicles1();

			for (auto vehicle : vehicle_list)
			{
				if (!vehicle || vehicle == 0)
					continue;
				//
				ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(PLAYER::PLAYER_PED_ID(), vehicle, false);
			}
		}
		else {
			auto vehicle_list = get_vehicles1();

			for (auto vehicle : vehicle_list)
			{
				if (!vehicle || vehicle == 0)
					continue;

				ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(PLAYER::PLAYER_PED_ID(), vehicle, true);
			}
		}
	}

	cached = enabled;
}

auto self::fakedead(bool enabled) -> void
{
	if (enabled)
	{
		PED::SET_PED_TO_RAGDOLL(PLAYER::PLAYER_PED_ID(), 1000, 1000, 0, true, true, false);
	}
}

auto self::fastswim(bool enabled) -> void
{
	static bool cached;

	if (enabled != cached)
	{
		if (enabled) {
			PLAYER::SET_SWIM_MULTIPLIER_FOR_PLAYER(PLAYER::PLAYER_PED_ID(), 1.49f);
		}
		else {
			PLAYER::SET_SWIM_MULTIPLIER_FOR_PLAYER(PLAYER::PLAYER_PED_ID(), 1.f);
		}
	}

	cached = enabled;
}

auto self::autofarm(bool enabled) -> void
{

	if (enabled)
	{
		PVector3 pedCoords = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), true);

		std::vector<int> nearbyPeds;
		int maxPeds = 64;

		nearbyPeds.reserve(maxPeds);
		int count = PED::GET_PED_NEARBY_PEDS(PLAYER::PLAYER_PED_ID(), nearbyPeds.data(), -1);

		for (int i = 0; i < count; i++)
		{
			int pedHandle = nearbyPeds[i];

			if (pedHandle != 0 && !PED::IS_PED_A_PLAYER(pedHandle) && pedHandle != PLAYER::PLAYER_PED_ID())
			{
				PVector3 newCoords = pedCoords;
				newCoords.x += 1.5;
				newCoords.y += 1.5;
				newCoords.z = pedCoords.z;

				ENTITY::SET_ENTITY_COORDS_NO_OFFSET(pedHandle, newCoords.x, newCoords.y, newCoords.z, false, false, false);

				ENTITY::SET_ENTITY_HEALTH(pedHandle, 0, true);

				PAD::_SET_CONTROL_NORMAL(0, 355, 1.0);
				PAD::_SET_CONTROL_NORMAL(0, 356, 1.0);
				PAD::_SET_CONTROL_NORMAL(0, 86, 1.0);
			}
		}
	}
}

auto self::autofarmxp(bool enabled) -> void
{

	if (enabled)
	{
		PVector3 pedCoords = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), true);

		std::vector<int> nearbyPeds;
		int maxPeds = 64;

		nearbyPeds.reserve(maxPeds);
		int count = PED::GET_PED_NEARBY_PEDS(PLAYER::PLAYER_PED_ID(), nearbyPeds.data(), -1);

		for (int i = 0; i < count; i++)
		{
			int pedHandle = ENTITY::GET_PED_INDEX_FROM_ENTITY_INDEX(i);

			if (pedHandle != 0 && !PED::IS_PED_A_PLAYER(pedHandle) && pedHandle != PLAYER::PLAYER_PED_ID())
			{
				PVector3 newCoords = pedCoords;
				newCoords.x += 1.5;
				newCoords.y += 1.5;
				newCoords.z = pedCoords.z;

				ENTITY::SET_ENTITY_COORDS_NO_OFFSET(pedHandle, newCoords.x, newCoords.y, newCoords.z, false, false, false);

				PVector3 coordsZombie = ENTITY::GET_ENTITY_COORDS(pedHandle, true);

				PVector3 boneArray = PED::GET_PED_BONE_COORDS(pedHandle, 31086, 0, 0, 0);
				if (boneArray.x != 0)
				{
					MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS(coordsZombie.x, coordsZombie.y, coordsZombie.z, boneArray.x, boneArray.y, boneArray.z, 9000.0, 0, MISC::GET_HASH_KEY("WEAPON_MICROSMG"), PLAYER::PLAYER_PED_ID(), true, false, 1000.0);
				}
			}
		}
	}
}

int ticksSinceLastToggle = 0;

auto self::noclip(bool enabled) -> void
{

	if (keybinds::get_key_async_state(m_hotkey_noclip) < 0) {

		ticksSinceLastToggle++;

		if (ticksSinceLastToggle >= 3) {
			m_noclip = !m_noclip;
			ticksSinceLastToggle = 0;
		}
	}

	if (enabled)
	{
		int player = PLAYER::PLAYER_PED_ID();
		float relative_heading;

		if (!PED::IS_PED_IN_ANY_VEHICLE(player, true)) {
			ENTITY::SET_ENTITY_VELOCITY(player, 0.0000001, 0.0000001, 0.0000001);
			relative_heading = CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING() + ENTITY::GET_ENTITY_HEADING(player);
		}
		else {
			player = PED::GET_VEHICLE_PED_IS_IN(player, true);
			VEHICLE::SET_VEHICLE_GRAVITY(player, false);
			relative_heading = CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING();
		}

		float relative_pitch = CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH();

		float pitch = -sin(relative_heading * 3.14159265358979323846f / 180.0);
		float roll = cos(relative_heading * 3.14159265358979323846f / 180.0);
		float yaw = sin(relative_pitch * 3.14159265358979323846f / 180.0);

		float normalize = sqrt(pitch * pitch + roll * roll + yaw * yaw);

		if (normalize != 0)
		{
			pitch = pitch / normalize;
			roll = roll / normalize;
			yaw = yaw / normalize;
		}

		Vector3 coords = ENTITY::GET_ENTITY_COORDS(player, true);
		float speed = m_noclipspeed;

		if (keybinds::get_key_async_state('W') < 0)
		{
			coords.x = coords.x + speed * pitch;
			coords.y = coords.y + speed * roll;
			coords.z = coords.z + speed * yaw;
		}

		if (keybinds::get_key_async_state('S') < 0)
		{
			coords.x = coords.x - speed * pitch;
			coords.y = coords.y - speed * roll;
			coords.z = coords.z - speed * yaw;
		}

		if (keybinds::get_key_async_state('A') < 0)
		{
			coords.x = coords.x - speed * roll;
			coords.y = coords.y + speed * pitch;
		}

		if (keybinds::get_key_async_state('D') < 0)
		{ 
			coords.x = coords.x + speed * roll;
			coords.y = coords.y - speed * pitch;
		}

		ENTITY::SET_ENTITY_COORDS_NO_OFFSET(player, coords.x, coords.y, coords.z, true, true, true);
	}
}

void self::draw()
{
	ImGui::BeginGroup();
	{
		ImGui::BeginChild(E("LocalPlayer"), ImVec2(240, 380));
		{

			ImGui::Checkbox(E("GodMode"), &m_godmode);
			ImGui::Checkbox(E("Invisible"), &m_invisible);

			ImGui::Checkbox(E("AntiHS"), &m_antihs);
			ImGui::Checkbox(E("Infinite Stamina"), &m_stamina);
			ImGui::Checkbox(E("No-Ragdoll"), &m_ragdoll);
			ImGui::Checkbox(E("Fake Dead"), &m_fakedead);
			ImGui::Checkbox(E("Fast Swim"), &m_fastswim);

			if (ImGui::Button(E("Teleport to Waypoint"), ImVec2(200, 25))) {
				int WaypointHandle = HUD::GET_FIRST_BLIP_INFO_ID(8);
				if (HUD::DOES_BLIP_EXIST(WaypointHandle))
				{
					PVector3 waypoint1 = HUD::GET_BLIP_COORDS(WaypointHandle);

					PED::SET_PED_COORDS_KEEP_VEHICLE(PLAYER::PLAYER_PED_ID(), waypoint1.x, waypoint1.y, waypoint1.z);

				}
			}

			if (ImGui::Button(E("Revive"), ImVec2(200, 25))) {
				auto coords = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), true);
				NETWORK::NETWORK_RESURRECT_LOCAL_PLAYER(coords.x, coords.y, coords.z, ENTITY::GET_ENTITY_HEADING(PLAYER::PLAYER_PED_ID()), true, false, 0);
				GRAPHICS::ANIMPOSTFX_STOP(E("DeathFailOut"));
			}

			if (ImGui::Button(E("Suicide"), ImVec2(200, 25))) {
				ENTITY::SET_ENTITY_HEALTH(PLAYER::PLAYER_PED_ID(), 0, 0);
			}

			if (ImGui::Button(E("Roll Infinity"), ImVec2(200, 25))) {
				STATS::STAT_SET_INT(MISC::GET_HASH_KEY("MP0_STRENGTH"), 1100, true);
				STATS::STAT_SET_INT(MISC::GET_HASH_KEY("MP0_WHEELIE_ABILITY"), 1100, true);
				STATS::STAT_SET_INT(MISC::GET_HASH_KEY("MP0_DRIVING_ABILITY"), 1100, true);
				STATS::STAT_SET_INT(MISC::GET_HASH_KEY("MP0_FLYING_ABILITY"), 1100, true);
				STATS::STAT_SET_INT(MISC::GET_HASH_KEY("MP0_SHOOTING_ABILITY"), 1100, true);
				STATS::STAT_SET_INT(MISC::GET_HASH_KEY("MP0_STEALTH_ABILITY"), 1100, true);
			}

			if (ImGui::Button(E("Random Outfit"), ImVec2(200, 25))) {
				PED::SET_PED_RANDOM_COMPONENT_VARIATION(PLAYER::PLAYER_PED_ID(), false);
				PED::SET_PED_RANDOM_PROPS(PLAYER::PLAYER_PED_ID());
			}

			ImGui::SliderInt(E("Health"), &m_health, 0, 200);

			ImGui::SliderInt(E("Armor"), &m_armor, 0, 100);

			if (ImGui::Button(E("Set Healh"), ImVec2(90, 25))) {
				ENTITY::SET_ENTITY_HEALTH(PLAYER::PLAYER_PED_ID(), m_health, 0);
			}

			ImGui::SameLine();

			if (ImGui::Button(E("Set Armor"), ImVec2(90, 25))) {
				PED::SET_PED_ARMOUR(PLAYER::PLAYER_PED_ID(), m_armor);
			}
		}
		ImGui::EndChild();
	}
	ImGui::EndGroup();

	ImGui::SameLine();

	ImGui::BeginGroup();
	{

		ImGui::BeginChild(E("Movement"), ImVec2(240, 186));
		{
			static int m = 0;
			ImGui::Checkbox(E("Noclip"), &m_noclip);
			ImGui::SliderFloat(E("NoClip Speed"), &m_noclipspeed, 0.01f, 5.f);
			ImGui::Keybind(E("NoClip Key"), &m_hotkey_noclip, &m);
		}
		ImGui::EndChild();

		ImGui::BeginChild(E("Extinction"), ImVec2(240, 185));
		{
			ImGui::Checkbox(E("GLife GodMode"), &m_glifegod);
			ImGui::Checkbox(E("Auto Farm"), &m_autoarm);
			ImGui::Checkbox(E("Auto Farm XP"), &m_autoarmxp);

		}
		ImGui::EndChild();

	}
	ImGui::EndGroup();
}

void self::tick()
{
	noclip(m_noclip);
	godmode(m_godmode);
	infinite_stamina(m_stamina);
	noragdoll(m_ragdoll);
	invisible(m_invisible);
	antihs(m_antihs);
	fastrunspeed(m_fastrun);
	glifegodmode(m_glifegod);
	autofarm(m_autoarm);
	autofarmxp(m_autoarmxp);
	fakedead(m_fakedead);
	fastswim(m_fastswim);
}