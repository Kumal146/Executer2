#ifndef WEAPONMOD_H
#define WEAPONMOD_H

namespace weapon
{
	bool init();

	__int64 get_weapon_from_hash(__int32 hash);
	void set_no_recoil(__int32 hash, bool enabled);
	void set_no_spread(__int32 hash, bool enabled);
	auto setammo(bool) -> void;
	auto damagemo(bool) -> void;
	auto infitammo(bool) -> void;

	void draw();
	void tick();

}

#endif