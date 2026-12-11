#include "weapon.h"

#include "../../../misc/memory/pattern.h"
#include "../../../invoker/Natives.h"
#include "../../../dependencies/imgui/imgui.h"
#include "../../../dependencies/imgui/imgui_internal.h"

struct cached_data
{
	__int32 identifier;
	float data;
};

namespace weapon
{
	int m_recoil_offset, m_ammo;
	int m_spread_offset = 0x84;

	bool m_norecoil, m_nospread, m_damagemod, m_infinitammo;

	float m_damage = 1.f;

	static char searchText[128] = "";
	static int selected_index_weapon = 0;

	std::vector<cached_data> m_cached_recoil;
	std::vector<cached_data> m_cached_spread;

	uint16_t* m_weapon_count;
	uint64_t** m_weapon_list;
}

template<typename T>
inline T get_address(__int64 address)
{
	__int64 target = *(__int32*)(address);
	target += (address + 4);

	return (T)target;
}

__int64 weapon::get_weapon_from_hash(__int32 weapon_hash)
{
	for (int i = 0; i < *m_weapon_count - 1; i++)
	{
		auto weapon = (*m_weapon_list)[i];
		auto hash = *(uint32_t*)(weapon + 16);

		if (hash == weapon_hash)
		{
			return weapon;
		}
	}

	return 0;
}

auto weapon::setammo(bool enabled) -> void
{
	if (enabled) {
		auto hash = WEAPON::GET_SELECTED_PED_WEAPON(PLAYER::PLAYER_PED_ID());

		WEAPON::SET_PED_AMMO(PLAYER::PLAYER_PED_ID(), hash, 255, true);
	}
}

void weapon::set_no_recoil(__int32 hash, bool enabled)
{
	static bool cached;

	Hash weaponHash;
	WEAPON::GET_CURRENT_PED_WEAPON(PLAYER::PLAYER_PED_ID(), &weaponHash, true);

	if (enabled != cached)
		if (enabled)
			*(float*)(get_weapon_from_hash(weaponHash) + m_recoil_offset) = 0.f;
		else
			*(float*)(get_weapon_from_hash(weaponHash) + m_recoil_offset) = 1.f;

	cached = enabled;
}

auto weapon::damagemo(bool enabled) -> void
{
	static bool cached;
	static float dam;

	if (enabled != cached)
	{
		if (enabled)
			PLAYER::SET_PLAYER_WEAPON_DAMAGE_MODIFIER(PLAYER::PLAYER_PED_ID(), m_damage);
		else
			PLAYER::SET_PLAYER_WEAPON_DAMAGE_MODIFIER(PLAYER::PLAYER_PED_ID(), 1.f);
	}
	else if (m_damage != dam){

		PLAYER::SET_PLAYER_WEAPON_DAMAGE_MODIFIER(PLAYER::PLAYER_PED_ID(), m_damage);
	}

	dam = m_damage;
	cached = enabled;
}

auto weapon::infitammo(bool enabled) -> void
{
	static bool cached;

	if (enabled != cached)
	{
		if (enabled)
			WEAPON::SET_PED_INFINITE_AMMO_CLIP(PLAYER::PLAYER_PED_ID(), true);
		else
			WEAPON::SET_PED_INFINITE_AMMO_CLIP(PLAYER::PLAYER_PED_ID(), false);
	}

	cached = enabled;
}

void weapon::set_no_spread(__int32 hash, bool enabled)
{
	static bool cached;

	Hash weaponHash;
	WEAPON::GET_CURRENT_PED_WEAPON(PLAYER::PLAYER_PED_ID(), &weaponHash, true);

	if (enabled != cached)
		if (enabled)
			*(float*)(get_weapon_from_hash(weaponHash) + m_spread_offset) = 0.f;
		else
			*(float*)(get_weapon_from_hash(weaponHash) + m_spread_offset) = 1.f;

	cached = enabled;
}

bool weapon::init()
{
	m_recoil_offset = *Utility::pattern(E("48 8B 47 40 F3 0F 10 B0 ? ? ? ?")).count(0).get(0).get<int>(8);

	auto location = Utility::pattern(E("45 33 D2 85 C0 74 ? 44 0F B7 05")).count(0).get(0).get<char>();

	m_weapon_count = get_address<uint16_t*>((__int64)location + 11);
	m_weapon_list = get_address<uint64_t**>((__int64)location + 26);

	return true;
}

const char* stristr(const char* haystack, const char* needle) {
	int needleLen = strlen(needle);
	if (needleLen == 0)
		return haystack;

	for (; *haystack; haystack++) {
		if (_strnicmp(haystack, needle, needleLen) == 0)
			return haystack;
	}

	return nullptr;
}

void weapon::draw()
{

	ImGui::BeginGroup();
	{

		ImGui::BeginChild(E("Weapon Spawning"), ImVec2(240, 380));
		{
			ImGui::InputText(E("Search a Weapon"), searchText, IM_ARRAYSIZE(searchText));

			if (ImGui::BeginListBox("##", ImVec2(ImGui::GetWindowSize().x - 40, ImGui::GetWindowSize().y - 110))) {
				for (int i = 0; i < sizeof(weaponsList) / sizeof(DWORD); i++) {
					DWORD weaponHash = weaponsList[i];

					const char* weaponName = get_weapon_name(weaponHash);

					if (searchText[0] == '\0' || stristr(weaponName, searchText) != NULL) {
						bool is_selected = (selected_index_weapon == i);

						if (ImGui::Selectable(weaponName, is_selected)) {
							if (ImGui::IsItemClicked()) {
								selected_index_weapon = i;
							}
						}
					}
				}
				ImGui::EndListBox();
			}

			if (ImGui::Button(E("Give Weapon"), ImVec2(120, 20))) {
				WEAPON::GIVE_WEAPON_TO_PED(PLAYER::PLAYER_PED_ID(), weaponsList[selected_index_weapon], 300, false, false);
			}
		}
		ImGui::EndChild();

	}
	ImGui::EndGroup();

	ImGui::SameLine();

	ImGui::BeginGroup();
	{

		ImGui::BeginChild(E("Modifications"), ImVec2(240, 230));
		{

			ImGui::Checkbox(E("No Recoil"), &m_norecoil);
			ImGui::Checkbox(E("No Spread"), &m_nospread);
			ImGui::Checkbox(E("Infinite Ammo"), &m_infinitammo);

			ImGui::Checkbox(E("Damage-Multiplier"), &m_damagemod);
			
			if (m_damagemod) {
				ImGui::SliderFloat(E("Damage Scale"), &m_damage, 0, 10.f);
			}

			ImGui::SliderInt(E("Ammo"), &m_ammo, 0, 9999);
			if (ImGui::Button(E("Set Weapon-Ammo"))) {
				WEAPON::ADD_AMMO_TO_PED(PLAYER::PLAYER_PED_ID(), WEAPON::GET_SELECTED_PED_WEAPON(PLAYER::PLAYER_PED_ID()), m_ammo);
			}

		}
		ImGui::EndChild();

	}
	ImGui::EndGroup();
}

void weapon::tick()
{
	set_no_recoil(0, m_norecoil);
	set_no_spread(0, m_nospread);
	infitammo(m_infinitammo);
	damagemo(m_damagemod);
}