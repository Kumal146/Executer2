#include "esp.h"
#include "../../../invoker/natives.h"
#include "../../../dependencies/imgui/imgui.h"

#include "../classes/classes.h"

#include "../../camera/camera.h"
#include "../../../misc/xor/xor.h"
#include "../../../menu/renderer/fonts/fonts.h"

#include <vector>
#include <windows.h>
#include <string>
#include <sstream>
#include <algorithm>

namespace esp
{
	bool m_enabled, m_include_self, m_box, m_name, m_skeleton, m_snaplines, m_healthbar, m_armorbar, m_distance, m_corner, m_filled, m_weaponname;

	inline ImColor m_boxcolor = ImColor(0, 0, 0, 255);
	inline ImColor m_boxcolorn = ImColor(0, 0, 0, 150);

	float box_color_temp[4] = { 255.f, 255.f, 255.f, 255.f };
	float boxn_color_temp[4] = { 255.f, 255.f, 255.f, 255.f };

	inline ImColor m_cornercolor = ImColor(33, 140, 176, 255);
	inline ImColor m_cornercolorn = ImColor(252, 3, 23, 255);

	float corner_color_temp[4] = { 255.f, 255.f, 255.f, 255.f };
	float cornern_color_temp[4] = { 255.f, 255.f, 255.f, 255.f };

	inline ImColor m_skelcolor = ImColor(0, 0, 0, 255);
	inline ImColor m_skelcolorn = ImColor(0, 0, 0, 150);

	float skel_color_temp[4] = { 255.f, 255.f, 255.f, 255.f };
	float skeln_color_temp[4] = { 255.f, 255.f, 255.f, 255.f };

	int m_healthbar_pos = 0;
	int m_armorbar_pos = 0;
	int m_espdistance = 300;
	const char* m_hitboxes[]{ "Right", "Left", "Down", "Top" };
	const char* m_hitboxes2[]{ "Right", "Left", "Down", "Top" };
}

bool fontloaded = false;


auto DrawOutlinedText(ImFont* font, const std::string& text, const ImVec2& pos, float size, ImU32 color, bool center) -> VOID {

	ImGui::GetBackgroundDrawList()->PushTextureID(font->ContainerAtlas->TexID);

	std::stringstream stream(text);
	std::string line;

	float y = 0.0f;
	int index = 0;

	while (std::getline(stream, line)) {
		ImVec2 textSize = font->CalcTextSizeA(size, FLT_MAX, 0.0f, line.c_str());

		ImGui::GetBackgroundDrawList()->AddText(font, font->FontSize, ImVec2((pos.x - textSize.x / 2.0f) + 1, (pos.y + textSize.y * index)), ImGui::GetColorU32(ImVec4(0, 0, 0, 255)), line.c_str());
		ImGui::GetBackgroundDrawList()->AddText(font, font->FontSize, ImVec2(pos.x - textSize.x / 2.0f, pos.y + textSize.y * index), ImGui::GetColorU32(color), line.c_str());

		if (center) {
			ImGui::GetBackgroundDrawList()->AddText(font, font->FontSize, ImVec2((pos.x - textSize.x / 2.0f) + 1, (pos.y + textSize.y * index)), ImGui::GetColorU32(ImVec4(0, 0, 0, 255)), line.c_str());
			ImGui::GetBackgroundDrawList()->AddText(font, font->FontSize, ImVec2(pos.x - textSize.x / 2.0f, pos.y + textSize.y * index), ImGui::GetColorU32(color), line.c_str());
		}
		else {
			ImGui::GetBackgroundDrawList()->AddText(font, font->FontSize + 1, ImVec2((pos.x) + 1, (pos.y + textSize.y * index)), ImGui::GetColorU32(ImVec4(0, 0, 0, 255)), line.c_str());
			ImGui::GetBackgroundDrawList()->AddText(font, font->FontSize, ImVec2(pos.x, pos.y + textSize.y * index), ImGui::GetColorU32(color), line.c_str());
		}
	}
}

ImVec2 get_bone_coords(int ped, int bone, __int32 w, __int32 h)
{
	float screenX, screenY;
	PVector3 bone_pos = PED::GET_PED_BONE_COORDS(ped, bone, 0, 0, 0);
	if (bone_pos.x != 0.0f || bone_pos.y != 0.0f || bone_pos.z != 0.0f) {
		vec3 screen = camera::world_to_screen({ bone_pos.x, bone_pos.y, bone_pos.z }, w, h);

		if (screen.x != 0.0f || screen.y != 0.0f || screen.z != 0.0f)
			return ImVec2(screen.x, screen.y);
		else {
			return ImVec2(0, 0);
		}
	}
	else {
		return ImVec2(0, 0);
	}
}

inline void DrawHealthBarhorizontal(ImVec2 pos, ImVec2 pos2, ImVec2 dim, ImColor col)
{
	ImGui::GetBackgroundDrawList()->AddLine(ImVec2(pos.x + dim.y, pos.y), ImVec2(pos2.x, pos.y), col, dim.x);
}

inline void DrawHealthBar(ImVec2 pos, ImVec2 dim, ImColor col)
{
	ImGui::GetBackgroundDrawList()->AddLine(pos, ImVec2(pos.x, pos.y - dim.y), col, dim.x);
}

Vector3 get_bone_coords_world(int ped, int bone)
{
	return PED::GET_PED_BONE_COORDS(PLAYER::GET_PLAYER_PED(ped), bone, 0, 0, 0);
}

void esp::render(__int32 w, __int32 h)
{

	if (!m_enabled)
		return;

	int window_size = w;
	int height_size = h;

	for (int i = 0; i <= 128; i++)
	{
		int ped = PLAYER::GET_PLAYER_PED(i);

		if (!m_include_self)
			if (ped == PLAYER::GET_PLAYER_PED(-1))
				continue;

		if (ENTITY::IS_ENTITY_ON_SCREEN(ped))
		{
			bool is_active = NETWORK::NETWORK_IS_PLAYER_ACTIVE(i);

			if (!is_active)
				continue;

			Vector3 playerCoords = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), true);
			Vector3 pedCoords = ENTITY::GET_ENTITY_COORDS(ped, true);

			Vector3 DistanceCalculation = playerCoords - pedCoords;

			double Distance1 = sqrtf(DistanceCalculation.x * DistanceCalculation.x + DistanceCalculation.y * DistanceCalculation.y + DistanceCalculation.z * DistanceCalculation.z);

			if (Distance1 > m_espdistance)
				continue;

			auto head = get_bone_coords(ped, 31086, w, h);
			auto l_foot = get_bone_coords(ped, 14201, w, h);
			auto r_foot = get_bone_coords(ped, 52301, w, h);

			auto PedCoords = ENTITY::GET_ENTITY_COORDS(ped, true);
			auto Ped_Location = camera::world_to_screen({ PedCoords.x, PedCoords.y, PedCoords.z }, w, h);

			float Foot_Middle = (l_foot.y + r_foot.y) / 2.f;

			float Height = abs(head.y - Foot_Middle) * 1.35f;
			float Width = (Height / 1.80f);
			float HealthDistance = Width / 16;


			if (m_box)
			{
				if (ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(ped, PLAYER::PLAYER_PED_ID(), 17)) {
					ImGui::GetBackgroundDrawList()->AddRect(ImVec2(Ped_Location.x - Width / 2, Ped_Location.y - Height / 2), ImVec2(Ped_Location.x + Width / 2, Ped_Location.y + Height / 2), m_boxcolor, 0, 0, 0.5 * 1);
				}
				else {
					ImGui::GetBackgroundDrawList()->AddRect(ImVec2(Ped_Location.x - Width / 2, Ped_Location.y - Height / 2), ImVec2(Ped_Location.x + Width / 2, Ped_Location.y + Height / 2), m_boxcolorn, 0, 0, 0.5 * 1);

				}
			}

			if (m_corner)
			{
				ImColor caca = { 0, 0, 0 ,255 };
				if (ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(ped, PLAYER::PLAYER_PED_ID(), 17))
				{
					caca = m_cornercolor;
				}
				else
				{
					caca = m_cornercolorn;
				}

				float CornerSize = (Width) / 4.f;

				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x - Width / 2, Ped_Location.y - Height / 2), ImVec2(Ped_Location.x - Width / 2, (Ped_Location.y - Height / 2) + CornerSize), ImColor(0, 0, 0, 255), 1.8 * 1);
				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x - Width / 2, Ped_Location.y - Height / 2), ImVec2((Ped_Location.x - Width / 2) + CornerSize, Ped_Location.y - Height / 2), ImColor(0, 0, 0, 255), 1.8 * 1);

				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x + Width / 2, Ped_Location.y - Height / 2), ImVec2(Ped_Location.x + Width / 2, (Ped_Location.y - Height / 2) + CornerSize), ImColor(0, 0, 0, 255), 1.8 * 1);
				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x + Width / 2, Ped_Location.y - Height / 2), ImVec2((Ped_Location.x + Width / 2) - CornerSize, Ped_Location.y - Height / 2), ImColor(0, 0, 0, 255), 1.8 * 1);

				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x - Width / 2, Ped_Location.y + Height / 2), ImVec2(Ped_Location.x - Width / 2, (Ped_Location.y + Height / 2) - CornerSize), ImColor(0, 0, 0, 255), 1.8 * 1);
				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x - Width / 2, Ped_Location.y + Height / 2), ImVec2((Ped_Location.x - Width / 2) + CornerSize, Ped_Location.y + Height / 2), ImColor(0, 0, 0, 255), 1.8 * 1);

				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x + Width / 2, Ped_Location.y + Height / 2), ImVec2(Ped_Location.x + Width / 2, (Ped_Location.y + Height / 2) - CornerSize), ImColor(0, 0, 0, 255), 1.8 * 1);
				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x + Width / 2, Ped_Location.y + Height / 2), ImVec2((Ped_Location.x + Width / 2) - CornerSize, Ped_Location.y + Height / 2), ImColor(0, 0, 0, 255), 1.8 * 1);

				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x - Width / 2, Ped_Location.y - Height / 2), ImVec2(Ped_Location.x - Width / 2, (Ped_Location.y - Height / 2) + CornerSize), caca, 1 * 1);
				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x - Width / 2, Ped_Location.y - Height / 2), ImVec2((Ped_Location.x - Width / 2) + CornerSize, Ped_Location.y - Height / 2), caca, 1 * 1);

				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x + Width / 2, Ped_Location.y - Height / 2), ImVec2(Ped_Location.x + Width / 2, (Ped_Location.y - Height / 2) + CornerSize), caca, 1 * 1);
				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x + Width / 2, Ped_Location.y - Height / 2), ImVec2((Ped_Location.x + Width / 2) - CornerSize, Ped_Location.y - Height / 2), caca, 1 * 1);

				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x - Width / 2, Ped_Location.y + Height / 2), ImVec2(Ped_Location.x - Width / 2, (Ped_Location.y + Height / 2) - CornerSize), caca, 1 * 1);
				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x - Width / 2, Ped_Location.y + Height / 2), ImVec2((Ped_Location.x - Width / 2) + CornerSize, Ped_Location.y + Height / 2), caca, 1 * 1);

				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x + Width / 2, Ped_Location.y + Height / 2), ImVec2(Ped_Location.x + Width / 2, (Ped_Location.y + Height / 2) - CornerSize), caca, 1 * 1);
				ImGui::GetBackgroundDrawList()->AddLine(ImVec2(Ped_Location.x + Width / 2, Ped_Location.y + Height / 2), ImVec2((Ped_Location.x + Width / 2) - CornerSize, Ped_Location.y + Height / 2), caca, 1 * 1);
			}

			if (m_box || m_corner)
			{
				if (m_filled)
				{
					ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(Ped_Location.x - Width / 2, Ped_Location.y - Height / 2), ImVec2(Ped_Location.x + Width / 2, Ped_Location.y + Height / 2), ImColor(0, 0, 0, 35));
				}
			}

			if (m_armorbar)
			{

				float HealthPercentage = Height / 100 * (PED::GET_PED_ARMOUR(ped));
				float HealthPercentagee = Height / 100 * 100;

				float fixedhealth = PED::GET_PED_ARMOUR(ped);

				float fixedhealthh = 100;

				ImColor col = ImColor(10, 145, 255, 255);
				ImColor coll = ImColor(0, 0, 0, 255);

				float  caca = (Width) / 8.f;
				if (Distance1 < 20)
				{
					caca = (Width) / 10.f;
				}
				float HealthPercentageeee = Width / 100 * (PED::GET_PED_ARMOUR(ped));

				if (m_armorbar_pos == 0)
				{
					if (fixedhealth != 0)
						DrawHealthBar(ImVec2((Ped_Location.x + Width / 1.90) + HealthDistance, Ped_Location.y + Height / 2), ImVec2(2, HealthPercentagee), coll);
					DrawHealthBar(ImVec2((Ped_Location.x + Width / 1.90) + HealthDistance, Ped_Location.y + Height / 2), ImVec2(1.8, HealthPercentage), col);

				}
				else if (m_armorbar_pos == 1)
				{
					if (fixedhealth != 0)
						DrawHealthBar(ImVec2((Ped_Location.x - Width / 1.90) - HealthDistance, Ped_Location.y + Height / 2), ImVec2(2, HealthPercentagee), coll);
					DrawHealthBar(ImVec2((Ped_Location.x - Width / 1.90) - HealthDistance, Ped_Location.y + Height / 2), ImVec2(1.8, HealthPercentage), col);

				}
				else if (m_armorbar_pos == 2)
				{

					if (fixedhealth != 0)
						DrawHealthBarhorizontal(ImVec2((Ped_Location.x - Width / 2), (Ped_Location.y + Height / 1.95) + caca + 5), ImVec2(Ped_Location.x - Width / 2, (Ped_Location.y + Height / 2) + caca + 5), ImVec2(2, HealthPercentageeee), coll);
					DrawHealthBarhorizontal(ImVec2((Ped_Location.x - Width / 2), (Ped_Location.y + Height / 1.95) + caca + 5), ImVec2(Ped_Location.x - Width / 2, (Ped_Location.y + Height / 2) + caca + 5), ImVec2(1.8, HealthPercentageeee), col);

				}
				else if (m_armorbar_pos == 3)
				{
					if (fixedhealth != 0)
						DrawHealthBarhorizontal(ImVec2((Ped_Location.x - Width / 2), (Ped_Location.y - Height / 1.95) - 20), ImVec2(Ped_Location.x - Width / 2, (Ped_Location.y - Height / 2) - 20), ImVec2(2, HealthPercentageeee), coll);
					DrawHealthBarhorizontal(ImVec2((Ped_Location.x - Width / 2), (Ped_Location.y - Height / 1.95) - 20), ImVec2(Ped_Location.x - Width / 2, (Ped_Location.y - Height / 2) - 20), ImVec2(1.8, HealthPercentageeee), col);
				}
			}

			if (m_healthbar) {

				float health = ENTITY::GET_ENTITY_HEALTH(ped);
				float maxHealth = ENTITY::GET_ENTITY_MAX_HEALTH(ped);

				float HealthPercentage = Height / 100 * (health - 100);
				float HealthPercentagee = Height / 100 * 100;
				float fixedhealth = health / 2;

				ImColor	col = ImColor(52, 176, 48, 255);
				ImColor coll = ImColor(0, 0, 0, 255);

				float  caca = (Width) / 8.f;
				if (Distance1 < 20)
				{
					caca = (Width) / 10.f;
				}

				float HealthPercentageeee = Width / 100 * (health - 100);

				if (m_healthbar_pos == 0)
				{
					if (fixedhealth != 0)
						DrawHealthBar(ImVec2((Ped_Location.x + Width / 2) + HealthDistance, Ped_Location.y + Height / 2), ImVec2(2, HealthPercentagee), coll);

					DrawHealthBar(ImVec2((Ped_Location.x + Width / 2) + HealthDistance, Ped_Location.y + Height / 2), ImVec2(1.8, HealthPercentage), col);

				}
				else if (m_healthbar_pos == 1)
				{
					if (fixedhealth != 0)
						DrawHealthBar(ImVec2((Ped_Location.x - Width / 2) - HealthDistance, Ped_Location.y + Height / 2), ImVec2(2, HealthPercentagee), coll);

					DrawHealthBar(ImVec2((Ped_Location.x - Width / 2) - HealthDistance, Ped_Location.y + Height / 2), ImVec2(1.8, HealthPercentage), col);

				}
				else if (m_healthbar_pos == 2)
				{

					if (fixedhealth != 0)
						DrawHealthBarhorizontal(ImVec2((Ped_Location.x - Width / 2), (Ped_Location.y + Height / 2) + caca + 5), ImVec2(Ped_Location.x - Width / 2, (Ped_Location.y + Height / 2) + caca + 5), ImVec2(2, HealthPercentageeee), coll);
					
					DrawHealthBarhorizontal(ImVec2((Ped_Location.x - Width / 2), (Ped_Location.y + Height / 2) + caca + 5), ImVec2(Ped_Location.x - Width / 2, (Ped_Location.y + Height / 2) + caca + 5), ImVec2(1.8, HealthPercentageeee), col);

				}
				else if (m_healthbar_pos == 3)
				{
					if (fixedhealth != 0)
						DrawHealthBarhorizontal(ImVec2((Ped_Location.x - Width / 2), (Ped_Location.y - Height / 2) - 20), ImVec2(Ped_Location.x - Width / 2, (Ped_Location.y - Height / 2) - 20), ImVec2(2, HealthPercentageeee), coll);
					
					DrawHealthBarhorizontal(ImVec2((Ped_Location.x - Width / 2), (Ped_Location.y - Height / 2) - 20), ImVec2(Ped_Location.x - Width / 2, (Ped_Location.y - Height / 2) - 20), ImVec2(1.8, HealthPercentageeee), col);

				}
				
			}

			if (m_skeleton)
			{
				auto head = get_bone_coords(ped, 39317, w, h);
				auto shoulder_r = get_bone_coords(ped, 0x9D4D, w, h);
				auto shoulder_l = get_bone_coords(ped, 0xB1C5, w, h);
				auto forearm_r = get_bone_coords(ped, 0x6E5C, w, h);
				auto forearm_l = get_bone_coords(ped, 0xEEEB, w, h);
				auto hand_r = get_bone_coords(ped, 0xDEAD, w, h);
				auto hand_l = get_bone_coords(ped, 0x49D9, w, h);
				auto pelvis = get_bone_coords(ped, 0x2E28, w, h);
				auto l_thigh = get_bone_coords(ped, 58271, w, h);
				auto r_thigh = get_bone_coords(ped, 51826, w, h);
				auto l_claf = get_bone_coords(ped, 0xF9BB, w, h);
				auto r_claf = get_bone_coords(ped, 0x9000, w, h);
				auto l_foot = get_bone_coords(ped, 14201, w, h);
				auto r_foot = get_bone_coords(ped, 52301, w, h);

				ImColor caca = { 0, 0, 0 ,255 };
				if (ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(ped, PLAYER::PLAYER_PED_ID(), 17))
				{
					caca = m_skelcolor;
				}
				else
				{
					caca = m_skelcolorn;
				}

				if (head.x != 0 && head.y != 0 && shoulder_r.x != 0 && shoulder_r.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(head, shoulder_r, caca, 1);

				if (head.x != 0 && head.y != 0 && shoulder_l.x != 0 && shoulder_l.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(head, shoulder_l, caca, 1);

				if (shoulder_r.x != 0 && shoulder_r.y != 0 && forearm_r.x != 0 && forearm_r.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(shoulder_r, forearm_r, caca, 1);

				if (forearm_r.x != 0 && forearm_r.y != 0 && hand_r.x != 0 && hand_r.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(forearm_r, hand_r, caca, 1);

				if (shoulder_l.x != 0 && shoulder_l.y != 0 && forearm_l.x != 0 && forearm_l.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(shoulder_l, forearm_l, caca, 1);

				if (forearm_l.x != 0 && forearm_l.y != 0 && hand_l.x != 0 && hand_l.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(forearm_l, hand_l, caca, 1);

				if (head.x != 0 && head.y != 0 && pelvis.x != 0 && pelvis.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(head, pelvis, caca, 1);

				if (pelvis.x != 0 && pelvis.y != 0 && l_thigh.x != 0 && l_thigh.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(pelvis, l_thigh, caca, 1);

				if (pelvis.x != 0 && pelvis.y != 0 && r_thigh.x != 0 && r_thigh.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(pelvis, r_thigh, caca, 1);

				if (l_thigh.x != 0 && l_thigh.y != 0 && l_claf.x != 0 && l_claf.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(l_thigh, l_claf, caca, 1);

				if (r_thigh.x != 0 && r_thigh.y != 0 && r_claf.x != 0 && r_claf.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(r_thigh, r_claf, caca, 1);

				if (l_claf.x != 0 && l_claf.y != 0 && l_foot.x != 0 && l_foot.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(l_claf, l_foot, caca, 1);

				if (r_claf.x != 0 && r_claf.y != 0 && r_foot.x != 0 && r_foot.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(r_claf, r_foot, caca, 1);
			}

			if (m_snaplines && i != 128)
			{
				auto head = get_bone_coords(ped, 12844, w, h);

				if (head.x != 0 && head.y != 0)
					ImGui::GetBackgroundDrawList()->AddLine(head, { window_size / 2.f, height_size / 2.f }, ImColor(255, 255, 255));
			}

			std::string name = PLAYER::GET_PLAYER_NAME(i);

			if (m_name)
			{
				auto head = get_bone_coords(ped, 31086, w, h);

				auto playername12 = PLAYER::GET_PLAYER_NAME(i);
				ImVec2 TextSize = ImGui::CalcTextSize((char*)playername12);

				DrawOutlinedText(ImGui::GetFont(), playername12, ImVec2(Ped_Location.x, Ped_Location.y - Height / 2 - 5 - 10), 14, ImColor(255, 255, 255), true);
			}

			if (m_distance)
			{
				auto leftFoot = get_bone_coords(ped, 14201, w, h);
				auto rightFoot = get_bone_coords(ped, 52301, w, h);
				auto coords = ENTITY::GET_ENTITY_COORDS(PLAYER::GET_PLAYER_PED(i), true);
				auto coords2 = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), true);

				ImVec2 avgFootPosition((leftFoot.x + rightFoot.x) / 2.0f, (leftFoot.y + rightFoot.y) / 2.0f);

				auto df = MISC::GET_DISTANCE_BETWEEN_COORDS(coords2.x, coords2.y, coords2.x, coords.x, coords.y, coords.z, true);
				int dfInt = static_cast<int>(df);

				float xOffset = -3.0f;
				float yOffset = 4.f;

				ImVec2 textPosition(avgFootPosition.x + xOffset, avgFootPosition.y + yOffset);

				DrawOutlinedText(ImGui::GetFont(), std::to_string(dfInt) + "m", textPosition, 0.85f, ImColor(255, 255, 255), true);
			}

			if (m_weaponname)
			{
				Hash weaponHash;
				WEAPON::GET_CURRENT_PED_WEAPON(ped, &weaponHash, true);

				auto leftFoot = get_bone_coords(ped, 14201, w, h);
				auto rightFoot = get_bone_coords(ped, 52301, w, h);

				ImVec2 avgFootPosition((leftFoot.x + rightFoot.x) / 2.0f, (leftFoot.y + rightFoot.y) / 2.0f);

				float xOffset = -20.0f;
				float yOffset = -2.5f;

				ImVec2 textPosition(avgFootPosition.x + xOffset, avgFootPosition.y + yOffset);

				DrawOutlinedText(ImGui::GetFont(), get_weapon_name(weaponHash), textPosition, 1.f, ImColor(255, 255, 255), true);
			}
		}
	}
}

void esp::draw()
{
	ImGui::BeginGroup();
	{
		ImGui::BeginChild(E("Visuals"), ImVec2(240, 380));
		{
			ImGui::Checkbox(E("Enabled"), &m_enabled);
			ImGui::Checkbox(E("Box"), &m_box);
			ImGui::Checkbox(E("Corner"), &m_corner);

			if (m_box || m_corner) {
				ImGui::Checkbox(E("Filled-Box"), &m_filled);
			}

			ImGui::Spacing();

			ImGui::Checkbox(E("Name"), &m_name);
			ImGui::Checkbox(E("Distance"), &m_distance);
			ImGui::Checkbox(E("Weaponname"), &m_weaponname);
			ImGui::Checkbox(E("Skeleton"), &m_skeleton);
			ImGui::Checkbox(E("Snaplines"), &m_snaplines);
			ImGui::Checkbox(E("HealthBar"), &m_healthbar);
			ImGui::Checkbox(E("ArmorBar"), &m_armorbar);

			if (m_healthbar) {
				ImGui::Combo(E("HealtBar Position"), &m_healthbar_pos, m_hitboxes, IM_ARRAYSIZE(m_hitboxes));
			}

			if (m_armorbar) {
				ImGui::Combo(E("ArmorBar Position"), &m_armorbar_pos, m_hitboxes2, IM_ARRAYSIZE(m_hitboxes2));
			}

			ImGui::Spacing();
			
			ImGui::Checkbox(E("Show Self"), &m_include_self);

		}
		ImGui::EndChild();
	}
	ImGui::EndGroup();

	ImGui::SameLine();

	ImGui::BeginGroup();
	{
		ImGui::BeginChild(E("Settings"), ImVec2(240, 380));
		{

			ImGui::SliderInt(E("ESP Distance"), &m_espdistance, 0, 1000);

			if (ImGui::ColorEdit4(E("Box Color"), box_color_temp, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreview))
			{
				m_boxcolor.Value.x = box_color_temp[0];
				m_boxcolor.Value.y = box_color_temp[1];
				m_boxcolor.Value.z = box_color_temp[2];
				m_boxcolor.Value.w = box_color_temp[3];
			}

			if (ImGui::ColorEdit4(E("Box Invisible Color"), boxn_color_temp, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreview))
			{
				m_boxcolorn.Value.x = boxn_color_temp[0];
				m_boxcolorn.Value.y = boxn_color_temp[1];
				m_boxcolorn.Value.z = boxn_color_temp[2];
				m_boxcolorn.Value.w = boxn_color_temp[3];
			}

			if (ImGui::ColorEdit4(E("Corner Color"), corner_color_temp, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreview))
			{
				m_cornercolor.Value.x = corner_color_temp[0];
				m_cornercolor.Value.y = corner_color_temp[1];
				m_cornercolor.Value.z = corner_color_temp[2];
				m_cornercolor.Value.w = corner_color_temp[3];
			}

			if (ImGui::ColorEdit4(E("Corner Invisible Color"), cornern_color_temp, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreview))
			{
				m_cornercolorn.Value.x = cornern_color_temp[0];
				m_cornercolorn.Value.y = cornern_color_temp[1];
				m_cornercolorn.Value.z = cornern_color_temp[2];
				m_cornercolorn.Value.w = cornern_color_temp[3];
			}

			if (ImGui::ColorEdit4(E("Skeleton Color"), skel_color_temp, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreview))
			{
				m_skelcolor.Value.x = skel_color_temp[0];
				m_skelcolor.Value.y = skel_color_temp[1];
				m_skelcolor.Value.z = skel_color_temp[2];
				m_skelcolor.Value.w = skel_color_temp[3];
			}

			if (ImGui::ColorEdit4(E("Skeleton Invisible Color"), skeln_color_temp, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreview))
			{
				m_skelcolorn.Value.x = skeln_color_temp[0];
				m_skelcolorn.Value.y = skeln_color_temp[1];
				m_skelcolorn.Value.z = skeln_color_temp[2];
				m_skelcolorn.Value.w = skeln_color_temp[3];
			}
		}
		ImGui::EndChild();
	}
	ImGui::EndGroup();
}