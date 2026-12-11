#ifndef CRYPTO_H
#define CRYPTO_H

#include <iostream>

namespace crypto
{
	auto hash(const char*) -> __int32;
	auto random_string(int) -> std::string;
	auto base64encode(std::string) -> std::string;
	auto base64decode(std::string) -> std::string;
	std::string aes256encrypt(std::string, std::string, std::string);
	auto aes256decrypt(std::string, std::string, std::string) -> std::string;
	auto sha256hash(char*, size_t) -> std::string;
	auto md5hash(char*, size_t) -> std::string;
	auto cr32chash(char*, size_t) -> std::string;
	auto rsaencrypt(std::string, std::string, std::string) -> std::string;
	auto rsadecrypt(std::string, std::string, std::string, std::string) -> std::string;
	auto rand_secure() -> unsigned int;

	inline constexpr char to_lower2(const char c)
	{
		return (c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c;
	}

	inline constexpr __int32 hash_compiletime(const char* str)
	{
		uint32_t hash = 0;

		for (; *str; ++str)
		{
			hash += to_lower2(*str);
			hash += (hash << 10);
			hash ^= (hash >> 6);
		}

		hash += (hash << 3);
		hash ^= (hash >> 11);
		hash += (hash << 15);

		return hash;
	}
}

#endif // !CRYPTO_H