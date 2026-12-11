#ifndef SELF_H
#define SELF_H

namespace self
{
	auto godmode(bool) -> void;
	auto infinite_stamina(bool) -> void;
	auto noragdoll(bool) -> void;
	auto noclip(bool) -> void;
	auto invisible(bool) -> void;
	auto antihs(bool) -> void;
	auto fastrunspeed(bool) -> void;
	auto glifegodmode(bool) -> void;
	auto autofarm(bool) -> void;
	auto autofarmxp(bool) -> void;
	auto nocollison(bool) -> void;
	auto fakedead(bool) -> void;
	auto fastswim(bool) -> void;
	auto superjump(bool) -> void;
	auto nowater(bool) -> void;

	void draw();
	void tick();
}

#endif