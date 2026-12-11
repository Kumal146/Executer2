#include "auth.h"
#include <Windows.h>

#include <nlohmann/json.hpp>

#include "crypto/crypto.h"
#include "sockets/sockets.h"

#include "../misc/xor/xor.h"

enum packet_type
{
	connect_packet,
	login_packet,
	register_packet,
	products_packet,
	claim_packet,
	inject_packet,
	report_packet,

	injected_packet,
	fetch_packet,
	get_premium_menus_packet,
	inject_premium_menu_packet,
	stream_file_packet,
	offset_packet,
	pattern_packet,
	mask_packet,
	shellcode_packet,
	server_connect_packet,
	get_free_menus_packet,
	inject_free_menu_packet,
	heartbeat_packet,
	get_ida_pattern
};

namespace auth
{
	std::string server;
	std::string connect_ticket;
	std::string login_ticket;
}

namespace
{
	std::string m_username;
	std::string m_id;
	std::vector<product> m_premium_menus;
	bool m_requested_menus;
}

#define aes1 _("frAQBc8Wsa1xVPfv")
#define aes2 _("JcrgRYwTiizs2trQ")

std::string send_packet(int type, std::string content)
{
	nlohmann::json packet;

	std::string key = crypto::random_string(16);
	std::string iv = crypto::random_string(16);

	packet[std::to_string(crypto::hash_compiletime(_("type")))] = type;

	packet[std::to_string(crypto::hash_compiletime(_("key")))] = crypto::base64encode(key);
	packet[std::to_string(crypto::hash_compiletime(_("iv")))] = crypto::base64encode(iv);

	packet[std::to_string(crypto::hash_compiletime(_("content")))] = crypto::base64encode(crypto::aes256encrypt(crypto::base64encode(content), key, iv));

	std::string encrypted_aes = crypto::aes256encrypt(packet.dump(), aes1, aes2);//crypto::rsaencrypt(packet.dump(), n, e);

	std::string raw_response = sockets::send(((std::string)_("pito") + crypto::base64encode(encrypted_aes)).c_str());

	std::string decrypted = crypto::aes256decrypt(crypto::base64decode(raw_response), aes1, aes2);

	nlohmann::json response_content = nlohmann::json::parse(decrypted);

	std::string decrypted_payload = crypto::base64decode(crypto::aes256decrypt(crypto::base64decode(response_content[std::to_string(crypto::hash_compiletime(_("content")))]), crypto::base64decode(response_content[std::to_string(crypto::hash_compiletime(_("key")))]), crypto::base64decode(response_content[std::to_string(crypto::hash_compiletime(_("iv")))])));

	return decrypted_payload;
}

bool auth::connect(std::string id)
{
	m_id = id;

	nlohmann::json content;

	content[std::to_string(crypto::hash_compiletime(_("id")))] = id;

	nlohmann::json response = nlohmann::json::parse(send_packet(injected_packet, content.dump()));

	m_username = response[std::to_string(crypto::hash_compiletime(_("homie")))].get<std::string>();

	return (crypto::hash(response[std::to_string(crypto::hash_compiletime(_("vato")))].get<std::string>().c_str()) == crypto::hash_compiletime(_("teranasa")));
}

std::pair<__int32, __int32> auth::fetch()
{
	nlohmann::json content;

	content[std::to_string(crypto::hash_compiletime(_("id")))] = m_id;

	nlohmann::json response = nlohmann::json::parse(send_packet(fetch_packet, content.dump()));

	return { std::stoi(response[std::to_string(crypto::hash_compiletime(_("wan")))].get<std::string>()), std::stoi(response[std::to_string(crypto::hash_compiletime(_("tu")))].get<std::string>()) };
}

std::vector<product> auth::get_premium_menus()
{
	if (!m_requested_menus)
	{
		m_requested_menus = true;

		nlohmann::json content;

		content[std::to_string(crypto::hash_compiletime(_("id")))] = m_id;

		nlohmann::json response = nlohmann::json::parse(send_packet(get_premium_menus_packet, content.dump()));

		if (response[std::to_string(crypto::hash_compiletime(_("status")))] == crypto::hash_compiletime(_("mariwano")))
		{
			for (const auto& item : response[std::to_string(crypto::hash_compiletime(_("products")))])
				m_premium_menus.push_back({ item[std::to_string(crypto::hash_compiletime(_("name")))], item[std::to_string(crypto::hash_compiletime(_("label")))], item[std::to_string(crypto::hash_compiletime(_("id")))] });

			return m_premium_menus;
		}
		else
			return {};
	}
	else
		return m_premium_menus;
}

std::string auth::inject_premium_menu(std::string injection_id)
{
	nlohmann::json content;

	content[std::to_string(crypto::hash_compiletime(_("id")))] = m_id;
	content[std::to_string(crypto::hash_compiletime(_("injection_id")))] = injection_id;

	nlohmann::json response = nlohmann::json::parse(send_packet(inject_premium_menu_packet, content.dump()));

	if (response[std::to_string(crypto::hash_compiletime(_("status")))] == crypto::hash_compiletime(_("pixomcin")))
	{
		std::string menu = crypto::base64decode((response[std::to_string(crypto::hash_compiletime(_("cumload")))].get<std::string>()));

		return menu;
	}
	else
		return {};
}

std::string __declspec(noinline) auth::get_stream(int i)
{
	nlohmann::json content;

	content[std::to_string(crypto::hash_compiletime(_("id")))] = m_id;
	content[std::to_string(crypto::hash_compiletime(_("injection_id")))] = i;

	nlohmann::json response = nlohmann::json::parse(send_packet(stream_file_packet, content.dump()));

	if (response[std::to_string(crypto::hash_compiletime(_("status")))] == crypto::hash_compiletime(_("papajolote")))
	{
		std::string menu = crypto::base64decode((response[std::to_string(crypto::hash_compiletime(_("cumload")))].get<std::string>()));

		if (i == 4)
			menu = crypto::base64decode(menu);

		return menu;
	}
	else
		return {};
}

bool auth::connected(std::string ip)
{
	nlohmann::json content;

	content[std::to_string(crypto::hash_compiletime(_("id")))] = m_id;
	content[std::to_string(crypto::hash_compiletime(_("ip")))] = ip;

	nlohmann::json response = nlohmann::json::parse(send_packet(server_connect_packet, content.dump()));

	return (response[std::to_string(crypto::hash_compiletime(_("status")))] == crypto::hash(_("mariwanomaster")));
}

std::string __declspec(noinline) auth::get_pattern(int i)
{
	nlohmann::json content;

	content[std::to_string(crypto::hash(_("id")))] = m_id;
	content[std::to_string(crypto::hash(_("pako")))] = i;

	nlohmann::json response = nlohmann::json::parse(send_packet(pattern_packet, content.dump()));

	return crypto::base64decode((response[std::to_string(crypto::hash(_("morcilla")))].get<std::string>()));
}

std::string __declspec(noinline) auth::get_mask(int i)
{
	nlohmann::json content;

	content[std::to_string(crypto::hash(_("id")))] = m_id;
	content[std::to_string(crypto::hash(_("owo")))] = i;

	nlohmann::json response = nlohmann::json::parse(send_packet(mask_packet, content.dump()));

	return crypto::base64decode((response[std::to_string(crypto::hash(_("chorizo")))].get<std::string>()));
}

std::string auth::get_username()
{
	return m_username;
}