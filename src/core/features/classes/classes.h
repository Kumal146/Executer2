#pragma once

#include "includes.h"
#include <d3d9.h>
#include <d3dx9.h>
#pragma comment(lib, "d3d9.lib")
// d3dx9 lib linked via NuGet Microsoft.DXSDK.D3DX targets
#include <DirectXMath.h>
#include <iostream>

class Vector2 final {
public:
	float x, y;

	Vector2(const float x, const float y) : x(x), y(y) { }
	constexpr Vector2() : x(0.0f), y(0.0f) { };
};

class Vector3 final
{
public:

	float x, y, z;

	Vector3(const float x, const float y, const float z) : x(x), y(y), z(z) {}
	Vector3 operator + (const Vector3& rhs) const { return Vector3(x + rhs.x, y + rhs.y, z + rhs.z); }
	Vector3 operator - (const Vector3& rhs) const { return Vector3(x - rhs.x, y - rhs.y, z - rhs.z); }
	Vector3 operator * (const float& rhs) const { return Vector3(x * rhs, y * rhs, z * rhs); }
	Vector3 operator / (const float& rhs) const { return Vector3(x / rhs, y / rhs, z / rhs); }
	bool operator == (const Vector3& rhs) const { return x == rhs.x && y == rhs.y && z == rhs.z; }
	Vector3& operator += (const Vector3& rhs) { return *this = *this + rhs; }
	Vector3& operator -= (const Vector3& rhs) { return *this = *this - rhs; }
	Vector3& operator *= (const float& rhs) { return *this = *this * rhs; }
	Vector3& operator /= (const float& rhs) { return *this = *this / rhs; }
	float Length() const { return sqrt(x * x + y * y + z * z); }
	Vector3 Normalize() const { return *this * (1 / Length()); }
	float Distance(const Vector3& rhs) const { return (*this - rhs).Length(); }
	void Invert() { *this *= -1; }
	static Vector3 FromM128(__m128 in) { return Vector3(in.m128_f32[0], in.m128_f32[1], in.m128_f32[2]); }
};

struct Vector4 {
	float x, y, z, w;
};

class Vector3Fix {
public:
	Vector3Fix() = default;

	Vector3Fix(float x, float y, float z) :
		x(x), y(y), z(z)
	{}

	// Conversion de Vector3Fix en Vector3
	operator Vector3() const {
		return Vector3(x, y, z);
	}

public:
	float x{};
private:
	char m_padding1[0x04]{};
public:
	float y{};
private:
	char m_padding2[0x04]{};
public:
	float z{};
private:
	char m_padding3[0x04]{};
};

DWORD weaponsList[] = {
	0x93E220BD, 0xA0973D5E, 0x24B17070, 0x2C3731D9, 0xAB564B93, 0x787F0BB, 0xBA45E8B8, 0x23C9F95C, 0xFDBC8A50, 0x497FACC3, //Throwables
	0x34A67B97, 0xFBAB5776, 0x060EC506, //Miscellaneous
	0xB1CA77B1, 0xA284510B, 0x42BF8A85, 0x7F7497E5, 0x6D544C99, 0x63AB0442, 0x0781FE4A, 0xB62D1F67, //Heavy Weapons
	0x05FC3C11, 0x0C472FE2, 0xA914799, 0xC734385A, 0x6A6C02E0, //Sniper Rifles
	0x9D07F764, 0x7FD62962, 0xDBBD7280, 0x61012683, //Light Machine Guns
	0xBFEFFF6D, 0x394F415C, 0x83BF0278, 0xFAD1F1C9, 0xAF113F99, 0xC0A3098D, 0x969C3D67, 0x7F229F94, 0x84D6FAFD, 0x624FE830, //Assault Rifles
	0x13532244, 0x2BE6766B, 0x78A97CD0, 0xEFE7E2DF, 0x0A3D4D34, 0xDB1AA450, 0xBD248B55, 0x476BF155, //Submachine Guns
	0x1B06D571, 0xBFE256D4, 0x5EF9FEC4, 0x22D8FE39, 0x3656C8C1, 0x99AEEB3B, 0xBFD21232, 0x88374054, 0xD205520E, 0x83839C4, 0x47757124, 0xDC4DB296, 0xC1B3C3D1, 0xCB96392F, 0x97EA20B8, 0xAF3696A1, //Pistols
	0x92A27487, 0x958A4A8F, 0xF9E6AA4B, 0x84BD7BFD, 0x8BB05FD7, 0x440E4788, 0x4E875F73, 0xF9DCBF2D, 0xD8DF3C3C, 0x99B507EA, 0xDD5DF8D9, 0xDFE37640, 0x678B81B1, 0x19044EE0, 0xCD274149, 0x94117305, 0x3813FC08, //Mele
	0x1D073A89, 0x555AF99A, 0x7846A318, 0xE284C527, 0x9D61E50F, 0xA89CB99E, 0x3AABBBAA, 0xEF951FBB, 0x12E82D3D
};

inline const char* get_weapon_name(DWORD hash)
{
	const char* dagger = "weapon_dagger";
	const char* bat = "weapon_bat";
	const char* bottle = "weapon_bottle";
	const char* crowbar = "weapon_crowbar";
	const char* unarmed = "weapon_unarmed";
	const char* flashlight = "weapon_flashlight";
	const char* golfclub = "weapon_golfclub";
	const char* hammer = "weapon_hammer";
	const char* hatchet = "weapon_hatchet";
	const char* knuckle = "weapon_knuckle";
	const char* knife = "weapon_knife";
	const char* machete = "weapon_machete";
	const char* switchblade = "weapon_switchblade";
	const char* nightstick = "weapon_nightstick";
	const char* wrench = "weapon_wrench";
	const char* battleaxe = "weapon_battleaxe";
	const char* poolcue = "weapon_poolcue";
	const char* pistol = "weapon_pistol";
	const char* pistolmk2 = "weapon_pistol_mk2";
	const char* doubleaction = "weapon_doubleaction";
	const char* microsmg = "weapon_microsmg";
	const char* smg = "weapon_smg";
	const char* tacticalrifle = "weapon_tacticalrifle";
	const char* smgmk2 = "weapon_smg_mk2";
	const char* assaultsmg = "weapon_assaultsmg";
	const char* combatpdw = "weapon_combatpdw";
	const char* machinepistol = "weapon_machinepistol";
	const char* minismg = "weapon_minismg";
	const char* pumpshotgun = "weapon_pumpshotgun";
	const char* pumpshotgun_mk2 = "weapon_pumpshotgun_mk2";
	const char* sawnoffshotgun = "weapon_sawnoffshotgun";
	const char* assaultshotgun = "weapon_assaultshotgun";
	const char* bullpupshotgun = "weapon_bullpupshotgun";
	const char* musket = "weapon_musket";
	const char* heavyshotgun = "weapon_heavyshotgun";
	const char* dbshotgun = "weapon_dbshotgun";
	const char* autoshotgun = "weapon_autoshotgun";
	const char* combatshotgun = "weapon_combatshotgun";
	const char* assaultrifle = "weapon_assaultrifle";
	const char* assaultrifle_mk2 = "weapon_assaultrifle_mk2";
	const char* carbinerifle = "weapon_carbinerifle";
	const char* carbinerifle_mk2 = "weapon_carbinerifle_mk2";
	const char* advancedrifle = "weapon_advancedrifle";
	const char* specialcarbine = "weapon_specialcarbine";
	const char* specialcarbine_mk2 = "weapon_specialcarbine_mk2";
	const char* bullpuprifle = "weapon_bullpuprifle";
	const char* bullpuprifle_mk2 = "weapon_bullpuprifle_mk2";
	const char* compactrifle = "weapon_compactrifle";
	const char* militaryrifle = "weapon_militaryrifle";
	const char* heavyrifle = "weapon_heavyrifle";
	const char* machine_gun = "weapon_mg";
	const char* combatmg = "weapon_combatmg";
	const char* combatmg_mk2 = "weapon_combatmg_mk2";
	const char* gusenberg = "weapon_gusenberg";
	const char* sniperrifle = "weapon_sniperrifle";
	const char* heavysniper = "weapon_heavysniper";
	const char* heavysniper_mk2 = "weapon_heavysniper_mk2";
	const char* marksmanrifle = "weapon_marksmanrifle";
	const char* marksmanrifle_mk2 = "weapon_marksmanrifle_mk2";
	const char* rpg = "weapon_rpg";
	const char* grenadelauncher = "weapon_grenadelauncher";
	const char* grenadelauncher_smoke = "weapon_grenadelauncher_smoke";
	const char* minigun = "weapon_minigun";
	const char* firework = "weapon_firework";
	const char* railgun = "weapon_railgun";
	const char* hominglauncher = "weapon_hominglauncher";
	const char* compactlauncher = "weapon_compactlauncher";
	const char* rayminigun = "weapon_rayminigun";
	const char* emplauncher = "weapon_emplauncher";
	const char* railgunxm3 = "weapon_railgunxm3";
	const char* grenade = "weapon_grenade";
	const char* bzgas = "weapon_bzgas";
	const char* smokegrenade = "weapon_smokegrenade";
	const char* flare = "weapon_flare";
	const char* molotov = "weapon_stickybomb";
	const char* stickybomb = "weapon_stickybomb";
	const char* proxmine = "weapon_proxmine";
	const char* snowball = "weapon_snowball";
	const char* pipebomb = "weapon_pipebomb";
	const char* ball = "weapon_ball";
	const char* petrolcan = "weapon_petrolcan";
	const char* fireextinguisher = "weapon_fireextinguisher";
	const char* vintagepistol = "weapon_vintagepistol";
	const char* stungun = "weapon_stungun";
	const char* snspistolmk2 = "weapon_snspistol_mk2";
	const char* snspistol = "weapon_snspistol";
	const char* revolvermk2 = "weapon_revolver_mk2";
	const char* revolver = "weapon_revolver";
	const char* pistol50 = "weapon_pistol50";
	const char* parachute = "weapon_parachute";
	const char* marksmanpistol = "weapon_marksmanpistol";
	const char* heavypistol = "weapon_heavypistol";
	const char* flaregun = "weapon_flaregun";
	const char* combatpistol = "weapon_combatpistol";
	const char* appistol = "weapon_appistol";

	switch (hash) {
	case 0xD1D5F52B:
		return tacticalrifle;
		break;
	case 0x92A27487:
		return dagger;
		break;
	case 0x958A4A8F:
		return bat;
		break;
	case 0xF9E6AA4B:
		return bottle;
		break;
	case 0x84BD7BFD:
		return crowbar;
		break;
	case 0xA2719263:
		return unarmed;
		break;
	case 0x8BB05FD7:
		return flashlight;
		break;
	case 0x440E4788:
		return golfclub;
		break;
	case 0x4E875F73:
		return hammer;
		break;
	case 0xF9DCBF2D:
		return hatchet;
		break;
	case 0xD8DF3C3C:
		return knuckle;
		break;
	case 0x99B507EA:
		return knife;
		break;
	case 0xDD5DF8D9:
		return machete;
		break;
	case 0xDFE37640:
		return switchblade;
		break;
	case 0x678B81B1:
		return nightstick;
		break;
	case 0x19044EE0:
		return wrench;
		break;
	case 0xCD274149:
		return battleaxe;
		break;
	case 0x94117305:
		return poolcue;
		break;
	case 0x1B06D571:
		return pistol;
		break;
	case 0xBFE256D4:
		return pistolmk2;
		break;
	case 0x5EF9FEC4:
		return combatpistol;
		break;
	case 0x22D8FE39:
		return appistol;
		break;
	case 0x3656C8C1:
		return stungun;
		break;
	case 0x99AEEB3B:
		return pistol50;
		break;
	case 0xBFD21232:
		return snspistol;
		break;
	case 0x88374054:
		return snspistolmk2;
		break;
	case 0xD205520E:
		return heavypistol;
		break;
	case 0x83839C4:
		return vintagepistol;
		break;
	case 0x47757124:
		return flaregun;
		break;
	case 0xDC4DB296:
		return marksmanpistol;
		break;
	case 0xC1B3C3D1:
		return revolver;
		break;
	case 0xCB96392F:
		return revolvermk2;
		break;
	case 0x97EA20B8:
		return doubleaction;
		break;
	case 0x13532244:
		return microsmg;
		break;
	case 0x2BE6766B:
		return smg;
		break;
	case 0x78A97CD0:
		return smgmk2;
		break;
	case 0xEFE7E2DF:
		return assaultsmg;
		break;
	case 0xA3D4D34:
		return combatpdw;
		break;
	case 0xDB1AA450:
		return machinepistol;
		break;
	case 0xBD248B55:
		return minismg;
		break;
	case 0x1D073A89:
		return pumpshotgun;
		break;
	case 0x555AF99A:
		return pumpshotgun_mk2;
		break;
	case 0x7846A318:
		return sawnoffshotgun;
		break;
	case 0xE284C527:
		return assaultshotgun;
		break;
	case 0x9D61E50F:
		return bullpupshotgun;
		break;
	case 0xA89CB99E:
		return musket;
		break;
	case 0x3AABBBAA:
		return heavyshotgun;
		break;
	case 0xEF951FBB:
		return dbshotgun;
		break;
	case 0x12E82D3D:
		return autoshotgun;
		break;
	case 0xBFEFFF6D:
		return assaultrifle;
		break;
	case 0x394F415C:
		return assaultrifle_mk2;
		break;
	case 0x83BF0278:
		return carbinerifle;
		break;
	case 0xFAD1F1C9:
		return carbinerifle_mk2;
		break;
	case 0xAF113F99:
		return advancedrifle;
		break;
	case 0xC0A3098D:
		return specialcarbine;
		break;
	case 0x969C3D67:
		return specialcarbine_mk2;
		break;
	case 0x7F229F94:
		return bullpuprifle;
		break;
	case 0x84D6FAFD:
		return bullpuprifle_mk2;
		break;
	case 0x624FE830:
		return compactrifle;
		break;
	case 0x9D07F764:
		return machine_gun;
		break;
	case 0x7FD62962:
		return combatmg;
		break;
	case 0xDBBD7280:
		return combatmg_mk2;
		break;
	case 0x61012683:
		return gusenberg;
		break;
	case 0x5FC3C11:
		return sniperrifle;
		break;
	case 0xC472FE2:
		return heavysniper;
		break;
	case 0xA914799:
		return heavysniper_mk2;
		break;
	case 0xC734385A:
		return marksmanrifle;
		break;
	case 0x6A6C02E0:
		return marksmanrifle_mk2;
		break;
	case 0xB1CA77B1:
		return rpg;
		break;
	case 0xA284510B:
		return grenadelauncher;
		break;
	case 0x4DD2DC56:
		return grenadelauncher_smoke;
		break;
	case 0x42BF8A85:
		return minigun;
		break;
	case 0x7F7497E5:
		return firework;
		break;
	case 0x6D544C99:
		return railgun;
		break;
	case 0x63AB0442:
		return hominglauncher;
		break;
	case 0x781FE4A:
		return compactlauncher;
		break;
	case 0x93E220BD:
		return grenade;
		break;
	case 0xA0973D5E:
		return bzgas;
		break;
	case 0xFDBC8A50:
		return smokegrenade;
		break;
	case 0x497FACC3:
		return flare;
		break;
	case 0x24B17070:
		return molotov;
		break;
	case 0x2C3731D9:
		return stickybomb;
		break;
	case 0xAB564B93:
		return proxmine;
		break;
	case 0x787F0BB:
		return snowball;
		break;
	case 0xBA45E8B8:
		return pipebomb;
		break;
	case 0x23C9F95C:
		return ball;
		break;
	case 0x34A67B97:
		return petrolcan;
		break;
	case 0x60EC506:
		return fireextinguisher;
		break;
	case 0xFBAB5776:
		return parachute;
		break;
	default:
		return unarmed;
		break;
	}
}

struct scrVector
{
	float x;

private:
	uint32_t pad;

public:
	float y;

private:
	uint32_t pad2;

public:
	float z;

private:
	uint32_t pad3;
};