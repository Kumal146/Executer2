#include "aimbot.h"



double radians_to_degrees(double radians)
{
	const double pi = 3.14159265358979323846;

	return radians * (180.0 / pi);
}


double degrees_to_radians(double degrees)
{
	const double pi = 3.14159265358979323846;

	return degrees * (pi / 180.0);
}

#include "../../../misc/xor/xor.h"
#include "../../../dependencies/imgui/imgui.h"
#include "../../../dependencies/imgui/imgui_internal.h"
#include "../../camera/camera.h"
#include "../../../misc/keybinds/keybinds.h"

#include "../../../invoker/Natives.h"

struct hitbox
{
	std::string name;
	__int32 bone_id;
};

namespace aimbot
{
	bool m_enabled;
	bool m_target_peds;
	bool m_visible_check;
	bool m_silent;
	bool m_fov;
	bool m_draw_fov;
	float m_fov_value = 90.f;
	float m_smooth_value = 0.f;
	bool m_lock;
	bool m_draw_target;
	int m_keybind;
	int m_distance = 300;
	int m_misschance = 0;

	vec3 m_last_target;

	__int32 m_locked_ped = 0;
	__int32 m_selected_hitbox2 = 31086;

	int m_aimbot_type = 0;
	const char* m_aimbot_types[]{ "Mouse", "SilentAim", "MagicBullets" };

	int m_selected_hitbox = 0;
	const char* m_hitboxes[]{ "Head", "Neck", "Chest", "Pelvis" };

	ImColor fov_color = ImColor(255, 255, 255, 255);
	float fov_color_temp[4] = { 255.f, 255.f, 255.f, 255.f };
}

std::vector<__int32> get_peds()
{
	std::vector<__int32> buf;

	__int32 veh;
	__int32 pair = invoker::Invoke<__int32>(0xFB012961, &veh);

	while (true)
	{
		__int32 next_veh;

		auto pair_next = invoker::Invoke<__int32>(0xAB09B548, pair, &next_veh);
		if (!pair_next)
			break;
		else
			buf.push_back(next_veh);
	}

	invoker::Invoke<__int32>(0x9615C2AD, pair);

	return buf;
}

vec3 calc_angle(vec3 LocalPlayerPos, vec3 TargetPos)
{
	vec3 diff = LocalPlayerPos - TargetPos;
	vec3 ret;

	float length = diff.length();
	ret.y = asinf(diff.y / length);
	ret.x = -atan2f(diff.x, -diff.z);

	return ret * 57.29578f;
}

void aimbot::run(__int32 w, __int32 h)
{
	m_last_target = { 0,0,0 };

	if (m_enabled)
	{
		if (SAFE_CALL(GetAsyncKeyState)(m_keybind) & 0x8000) {

			__int32 closest_ped;
			vec3 target_bone;
			vec3 target_bone2d;
			float closest_distance = 99999.f;

			for (auto ped : get_peds())
			{
				if (ped == PLAYER::GET_PLAYER_PED(-1))
					continue;
				
				if (!ENTITY::IS_ENTITY_ON_SCREEN(ped) || invoker::Invoke<bool>(0x5F9532F3B5CC2551, ped))
					continue;

				auto indexid = NETWORK::NETWORK_GET_NETWORK_ID_FROM_ENTITY(ped);

				auto it = std::find(Friend.begin(), Friend.end(), PLAYER::GET_PLAYER_NAME(indexid));
				if (it != Friend.end())
				    continue;

				Vector3 playerCoords = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), true);
				Vector3 pedCoords = ENTITY::GET_ENTITY_COORDS(ped, true);

				Vector3 DistanceCalculation = playerCoords - pedCoords;

				double Distance12 = sqrtf(DistanceCalculation.x * DistanceCalculation.x + DistanceCalculation.y * DistanceCalculation.y + DistanceCalculation.z * DistanceCalculation.z);

				if (Distance12 > m_distance)
					continue;

				if (m_aimbot_type == 1)
					if (ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(PLAYER::PLAYER_PED_ID(), ped, 19))
						continue;

				if (m_visible_check)
					if (!ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(PLAYER::PLAYER_PED_ID(), ped, 19))
						continue;
				
				if (!m_target_peds)
					if (!PED::IS_PED_A_PLAYER(ped))
						continue;
				
				auto coords = PED::GET_PED_BONE_COORDS(ped, m_selected_hitbox2, 0, 0, 0);

				vec3 coords_2d = camera::world_to_screen({ coords.x, coords.y, coords.z }, w, h);

				float distance = coords_2d.distance({ w / 2.f, h / 2.f, 0 });

				if (m_fov_value < distance)
					continue;

				if (m_lock)
					if (m_locked_ped != 0)
						if (m_locked_ped != ped)
							continue;

				if (distance < closest_distance)
				{
					closest_distance = distance;
					closest_ped = ped;
					target_bone = { coords.x, coords.y, coords.z };
					target_bone2d = coords_2d;
					m_last_target = target_bone2d;
				}
			}
			
			if (closest_distance != 99999.f)
			{
				if (m_locked_ped == 0)
					m_locked_ped = closest_ped;

				if (m_aimbot_type == 0)
				{

					CPlayerAngles* camera = camera::get_camera();

					vec3 crosshair = camera->m_cam_pos;

					float distance_2d = target_bone2d.distance(crosshair);
					float distance = target_bone.distance(crosshair);

					vec3 tps_angles = camera->m_tps_angles;
					vec3 fps_angles = camera->m_fps_angles;
					vec3 final = vec3((target_bone.x - crosshair.x) / distance, (target_bone.y - crosshair.y) / distance, (target_bone.z - crosshair.z) / distance);

					camera->m_fps_angles = final.smooth(fps_angles, m_smooth_value);
					camera->m_tps_angles = final.smooth(tps_angles, m_smooth_value);

				}
				else if (m_aimbot_type == 1)
				{
					int missChance = m_misschance;
					int randomNumber = rand() % 100;

					if (randomNumber >= missChance) {
						if (PED::IS_PED_SHOOTING(PLAYER::PLAYER_PED_ID()))
							MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS(target_bone.x, target_bone.y, target_bone.z + 0.02, target_bone.x, target_bone.y, target_bone.z, WEAPON::GET_WEAPON_DAMAGE(WEAPON::GET_SELECTED_PED_WEAPON(PLAYER::PLAYER_PED_ID()), NULL), true, WEAPON::GET_SELECTED_PED_WEAPON(PLAYER::PLAYER_PED_ID()), PLAYER::PLAYER_PED_ID(), true, false, 5000.0);
                    }
				}
				else if (m_aimbot_type == 2)
				{
					if (PED::IS_PED_SHOOTING(PLAYER::PLAYER_PED_ID()))
						MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS(target_bone.x, target_bone.y, target_bone.z + 0.02, target_bone.x, target_bone.y, target_bone.z, WEAPON::GET_WEAPON_DAMAGE(WEAPON::GET_SELECTED_PED_WEAPON(PLAYER::PLAYER_PED_ID()), NULL), true, WEAPON::GET_SELECTED_PED_WEAPON(PLAYER::PLAYER_PED_ID()), PLAYER::PLAYER_PED_ID(), true, false, 5000.0);
				}
			}
		}
		else
			m_locked_ped = 0;
	}
}

__int32 aimbot::get_keybind()
{
	return m_keybind;
}

void aimbot::draw()
{

	ImGui::BeginGroup();
	{
		ImGui::BeginChild(_("Aim Assist"), ImVec2(240, 380));
		{

			ImGui::Checkbox(_("Enabled AimBot"), &m_enabled);
			int m;
			ImGui::Keybind(_("AimKey"), &m_keybind, &m); 

			ImGui::Combo(_("Aim Type"), &m_aimbot_type, m_aimbot_types, IM_ARRAYSIZE(m_aimbot_types));
			ImGui::Checkbox(_("Hard-Lock"), &m_lock);
			
			ImGui::Checkbox(_("Visible Check"), &m_visible_check);
			
			ImGui::Spacing();
			ImGui::Checkbox(_("Target Peds"), &m_target_peds);
			ImGui::Checkbox(_("Draw FOV"), &m_draw_fov);

		}
		ImGui::EndChild();
	}
	ImGui::EndGroup();

	ImGui::SameLine();

	ImGui::BeginGroup();
	{
		ImGui::BeginChild(_("Aim Settings"), ImVec2(240, 380));
		{

			ImGui::SliderFloat(_("FOV Value"), &m_fov_value, 0.f, 360.f);
			ImGui::SliderFloat(_("Smooth Value"), &m_smooth_value, 0.f, 1.f);
			ImGui::SliderInt(_("AimBot Distance"), &m_distance, 0, 1000);
			ImGui::SliderInt(_("MissChance SilentAim"), &m_misschance, 0, 100);

			ImGui::Spacing();

			if (ImGui::ColorEdit4(_("FOV Color"), fov_color_temp, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreview))
			{
				fov_color.Value.x = fov_color_temp[0];
				fov_color.Value.y = fov_color_temp[1];
				fov_color.Value.z = fov_color_temp[2];
				fov_color.Value.w = fov_color_temp[3];
				ImGui::BringWindowToFocusFront(ImGui::GetCurrentWindow());
			}

			ImGui::Spacing();

			if (ImGui::Combo(_("Aim Bone"), &m_selected_hitbox, m_hitboxes, IM_ARRAYSIZE(m_hitboxes))) {
				if (m_selected_hitbox == 0)
					m_selected_hitbox2 = 31086;
				else if (m_selected_hitbox == 1)
					m_selected_hitbox2 = 39317;
				else if (m_selected_hitbox == 2)
					m_selected_hitbox2 = 24818;
				else if (m_selected_hitbox == 3)
					m_selected_hitbox2 = 0x2E28;
			}

		}
		ImGui::EndChild();
	}
	ImGui::EndGroup();
}

void aimbot::render(__int32 w, __int32 h)
{

	if (m_draw_fov)
		ImGui::GetWindowDrawList()->AddCircle({ w / 2.f, h / 2.f }, m_fov_value, fov_color, 128);
}