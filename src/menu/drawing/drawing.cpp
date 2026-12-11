#include "drawing.h"

#include "../../dependencies/imgui/imgui.h"

#include "../../dependencies/imgui/imgui_freetype.h"

#include "../../misc/xor/xor.h"
#include "../../misc/memory/memory.h"
#include "../../auth/crypto/crypto.h"

struct cached_font
{
	__int32 identifier;
	__int32 type;
	float scale;
	ImFont* font;
};

namespace drawing
{
	std::vector<draw_item> m_temp_drawlist;
	std::vector<draw_item> m_drawlist;
	std::vector<cached_font> m_cached_fonts;

	bool m_streamproof_menus = false;
	bool m_rebuild_fonts;
}

void drawing::update_drawlist()
{
	m_drawlist = m_temp_drawlist;
}

void drawing::new_drawlist()
{
	m_temp_drawlist.clear();
}

std::vector<draw_item> drawing::get_drawlist()
{
	auto drawlist_copy = m_drawlist;

	return drawlist_copy;
}

void drawing::draw_line(float x, float y, float x2, float y2, int r, int g, int b, int a, int width, bool pixels)
{
	m_temp_drawlist.push_back({ draw_type::line, x, y, x2, y2, r, g, b, a, 0, false, "", false, width, 0, 0, 0, pixels});
}

void drawing::draw_rect(float x, float y, float w, float h, int r, int g, int b, int a, bool filled, float rounding, float thickness, bool pixels, int rounding_flags)
{
	m_temp_drawlist.push_back({ draw_type::rect, x, y, w, h, r, g, b, a, rounding_flags, filled, "", false, 0, 0, rounding, thickness, pixels });
}

void drawing::draw_circle(float x, float y, int radius, int ew, int r, int g, int b, int a, bool filled, float thickness, bool pixels)
{
	m_temp_drawlist.push_back({ draw_type::circle, x, y, thickness, 0, r, g, b, a, 0, filled, "", false, radius, ew, 0, 0, pixels });
}

void drawing::draw_text(std::string text, float x, float y, float scale, int r, int g, int b, int a, bool centered, bool outline, bool pixels, bool right, int font)
{
	m_temp_drawlist.push_back({ draw_type::text, x, y, scale, 0, r, g, b, a, font, centered, text, outline, ( right ? 1 : 0), 0, 0, 0, pixels });
}

void drawing::draw_cursor(int type)
{
	m_temp_drawlist.push_back({ draw_type::cursor, 0, 0, 0, 0, type, 0, 0, 0, 0, 0, "", 0});
}

void drawing::set_streamproof(bool status)
{
	m_streamproof_menus = status;
}

bool drawing::get_streamproof()
{
	auto streamproof_copy = m_streamproof_menus;

	return streamproof_copy;
}

bool drawing::rebuild_fonts()
{
	bool rebuild_fonts = m_rebuild_fonts;

	m_rebuild_fonts = false;

	return rebuild_fonts;
}

struct custom_font
{
	__int32 identifier;
	float scale;
	__int32 size;
	char* data;
};

std::vector<custom_font> custom_fonts;

int drawing::load_font(std::string data, __int32 size, float scale)
{
	__int32 identifier = crypto::rand_secure() % INT_MAX;

	char* font_str = new char[size];

	std::string decrypted = crypto::base64decode(crypto::base64decode(data));

	memory::_memcpy((uint8_t*)font_str, (uint8_t*)decrypted.data(), size);

	custom_font font;

	font.identifier = identifier;
	font.scale = scale;
	font.size = size;
	font.data = font_str;

	custom_fonts.push_back(font);

	return identifier;
}

struct texture
{
	__int32 identifier;
	ID3D11ShaderResourceView* texture;
};

std::vector<texture> textures;
std::vector<texture_cache> textures_cache;

std::vector<texture_cache> drawing::get_texture_cache()
{
	std::vector<texture_cache> cache = textures_cache;

	textures_cache.clear();

	return cache;
}

void drawing::push_texture(__int32 indentifier, ID3D11ShaderResourceView* shader)
{
	texture txt;

	txt.texture = shader;
	txt.identifier = indentifier;


	textures.push_back(txt);
}

int drawing::load_image(std::string data)
{
	__int32 identifier = crypto::rand_secure() % INT_MAX;

	std::string decrypted = crypto::base64decode(crypto::base64decode(data));

	textures_cache.push_back({ identifier, decrypted });

	return identifier;
}

void drawing::draw_image(int image, float x, float y, float w, float h)
{
	m_temp_drawlist.push_back({ draw_type::image, x, y, w, h, 0, 0, 0, 0, image });
}

#include "../../menu/renderer/fonts/fonts.h"
#include "../../dependencies/imgui/imgui_freetype.h"

bool drawing::draw(int window_width, int window_height)
{
	for (int i = 0; i < custom_fonts.size(); i++)
	{
		custom_font c_font = custom_fonts.at(i);

		ImGuiIO& io = ImGui::GetIO();


		ImFontConfig cfg;
		cfg.FontBuilderFlags = ImGuiFreeTypeBuilderFlags_ForceAutoHint | ImGuiFreeTypeBuilderFlags_Bitmap;
		ImFont* font = io.Fonts->AddFontFromMemoryTTF(museo_700_binary, sizeof(museo_700_binary), 12.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());

		cached_font cached;

		cached.font = font;
		cached.identifier = c_font.identifier;

		m_rebuild_fonts = true;

		m_cached_fonts.push_back(cached);

		custom_fonts.erase(custom_fonts.begin() + i);
	}

	/*
	for (int i = 0; i < textures_cache.size(); i++)
	{
		texture_cache c_texture = textures_cache.at(i);

		ID3D11ShaderResourceView* shader;

		load_texture(c_texture.data, &shader);

		texture txt;

		txt.texture = shader;
		txt.identifier = c_texture.identifier;

		textures.push_back(txt);

		textures_cache.erase(textures_cache.begin() + i);

		return false;
	}
	*/

	bool draw_cursor = false;

	auto lua_API_drawlist = get_drawlist();

	auto imgui_drawlist = ImGui::GetWindowDrawList();

	for (auto item : lua_API_drawlist)
	{
		float x, y, w, h;

		if (item.type == draw_type::image)
		{
			x = item.x;
			y = item.y;
			w = item.x + item.w;
			h = item.y + item.h;

			ID3D11ShaderResourceView* shader = nullptr;

			for (auto texture : textures)
				if (item.font == texture.identifier)
					shader = texture.texture;

			if (shader != nullptr)
				imgui_drawlist->AddImage((ImU64)shader, ImVec2(x, y), ImVec2(w, h));
		}

		if (item.type == draw_type::rect)
		{
			if (item.pixels == false)
			{
				x = item.x * window_width;
				y = item.y * window_height;
				w = item.w * window_width;
				h = item.h * window_height;

				if (!item.centered)
					imgui_drawlist->AddRectFilled({ x - w / 2, y - h / 2 }, { x + w / 2,  y + h / 2 }, ImColor(item.r, item.g, item.b, item.a), item.smoothing, item.font);
				else
					imgui_drawlist->AddRect({ x - w / 2, y - h / 2 }, { x + w / 2,  y + h / 2 }, ImColor(item.r, item.g, item.b, item.a), item.smoothing, item.font, item.thickness);
			}
			else
			{
				x = item.x;
				y = item.y;
				w = item.w;
				h = item.h;

				if (!item.centered)
					imgui_drawlist->AddRectFilled({ x - w / 2, y - h / 2 }, { x + w / 2,  y + h / 2 }, ImColor(item.r, item.g, item.b, item.a), item.smoothing, item.font);
				else
					imgui_drawlist->AddRect({ x - w / 2, y - h / 2 }, { x + w / 2,  y + h / 2 }, ImColor(item.r, item.g, item.b, item.a), item.smoothing, item.font, item.thickness);
			}
		}

		if (item.type == draw_type::circle)
		{
			if (item.pixels == false)
			{
				x = item.x * window_width;
				y = item.y * window_height;

				if (item.centered)
					imgui_drawlist->AddCircleFilled({ x, y }, item.radius, ImColor(item.r, item.g, item.b, item.a), item.smooth);
				else
					imgui_drawlist->AddCircle({ x, y }, item.radius, ImColor(item.r, item.g, item.b, item.a), item.smooth, item.w);
			}
			else
			{
				x = item.x;
				y = item.y;

				if (item.centered)
					imgui_drawlist->AddCircleFilled({ x, y }, item.radius, ImColor(item.r, item.g, item.b, item.a), item.smooth);
				else
					imgui_drawlist->AddCircle({ x, y }, item.radius, ImColor(item.r, item.g, item.b, item.a), item.smooth, item.w);
			}
		}

		if (item.type == draw_type::line)
		{
			if (item.pixels == false)
			{
				x = item.x * window_width;
				y = item.y * window_height;
				float x2 = item.w * window_height;
				float y2 = item.h * window_height;

				imgui_drawlist->AddLine({ x, y }, { x2, y2 }, ImColor(item.r, item.g, item.b, item.a), (float)item.radius);
			}
			else
			{
				x = item.x;
				y = item.y;
				float x2 = item.w;
				float y2 = item.h;

				imgui_drawlist->AddLine({ x, y }, { x2, y2 }, ImColor(item.r, item.g, item.b, item.a), (float)item.radius);
			}
		}

		//	shadow_rect,		
		// shadow_circle

		if (item.type == draw_type::shadow_rect)
		{
			if (item.pixels)
			{
				x = item.x;
				y = item.y;
				w = item.w;
				h = item.h;

				imgui_drawlist->AddShadowRect({ x - w / 2, y - h / 2 }, { x + w / 2,  y + h / 2 }, ImColor(item.r, item.g, item.b, item.a), item.thickness, ImVec2(0.5, 0.5), item.font, item.smoothing);
			}
		}

		if (item.type == draw_type::shadow_circle)
		{
			if (item.pixels)
			{
				
			}
		}

		if (item.type == draw_type::cursor)
			draw_cursor = true;
	}

	for (auto item : lua_API_drawlist)
	{
		float x, y, w, h;

		if (item.type == draw_type::text)
		{
			ImFont* current_font = nullptr;

			if (item.font == 0)
			{
				for (auto font : m_cached_fonts)
					if (font.scale == item.w && font.identifier == 0)
						current_font = font.font;

				if (current_font == nullptr)
				{
					ImGuiIO& io = ImGui::GetIO();

					float size = (item.w * 34.f);

					current_font = io.Fonts->AddFontFromFileTTF(_("C:\\robloz\\4.ttf"), size);

			
					

					cached_font font;

					font.font = current_font;
					font.scale = item.w;
					font.identifier = 0;

					m_rebuild_fonts = true;

					m_cached_fonts.push_back(font);
				}
			}
			else
			{
				for (auto font : m_cached_fonts)
					if (font.identifier == item.font)
						current_font = font.font;
			}

			if (current_font == nullptr)
				continue;

			if (current_font->IsLoaded())
			{
				ImGui::PushFont(current_font);

				if (item.pixels == false)
				{
					x = item.x * window_width;
					y = item.y * window_height;

					auto text = item.text.c_str();

					if (item.centered)
					{
						if (item.radius == 1)
						{
							if (item.outline)
							{
								imgui_drawlist->AddText({ (x - ImGui::CalcTextSize(text).x / 2) - 1, y + ImGui::CalcTextSize(text).y / 2 }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ (x - ImGui::CalcTextSize(text).x / 2) + 1, y + ImGui::CalcTextSize(text).y / 2 }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x - ImGui::CalcTextSize(text).x / 2, (y + ImGui::CalcTextSize(text).y / 2) - 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x - ImGui::CalcTextSize(text).x / 2, (y + ImGui::CalcTextSize(text).y / 2) + 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
							}

							imgui_drawlist->AddText({ x - ImGui::CalcTextSize(text).x / 2, y + ImGui::CalcTextSize(text).y / 2 }, ImColor(item.r, item.g, item.b, item.a), item.text.c_str());
						}
						else
						{
							if (item.outline)
							{
								imgui_drawlist->AddText({ (x - ImGui::CalcTextSize(text).x / 2) - 1, y + ImGui::CalcTextSize(text).y / 2 }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ (x - ImGui::CalcTextSize(text).x / 2) + 1, y + ImGui::CalcTextSize(text).y / 2 }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x - ImGui::CalcTextSize(text).x / 2, (y + ImGui::CalcTextSize(text).y / 2) - 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x - ImGui::CalcTextSize(text).x / 2, (y + ImGui::CalcTextSize(text).y / 2) + 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
							}

							imgui_drawlist->AddText({ x - ImGui::CalcTextSize(text).x / 2, y + ImGui::CalcTextSize(text).y / 2 }, ImColor(item.r, item.g, item.b, item.a), item.text.c_str());
						}
					}
					else
					{
						if (item.radius == 1)
						{
							if (item.outline)
							{
								imgui_drawlist->AddText({ x + 1 - ImGui::CalcTextSize(item.text.c_str()).x, y }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x - 1 - ImGui::CalcTextSize(item.text.c_str()).x, y }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x - ImGui::CalcTextSize(item.text.c_str()).x, y + 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x - ImGui::CalcTextSize(item.text.c_str()).x, y - 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
							}

							imgui_drawlist->AddText({ x - ImGui::CalcTextSize(item.text.c_str()).x, y }, ImColor(item.r, item.g, item.b, item.a), item.text.c_str());
						}
						else
						{
							if (item.outline)
							{
								imgui_drawlist->AddText({ x + 1, y }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x - 1, y }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x, y + 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x, y - 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
							}

							imgui_drawlist->AddText({ x, y }, ImColor(item.r, item.g, item.b, item.a), item.text.c_str());
						}
					}
				}
				else
				{
					x = item.x;
					y = item.y;

					auto text = item.text.c_str();

					if (item.centered)
					{
						if (item.outline)
						{
							imgui_drawlist->AddText({ (x - ImGui::CalcTextSize(text).x / 2) - 1, y + ImGui::CalcTextSize(text).y / 2 }, ImColor(0, 0, 0, item.a), item.text.c_str());
							imgui_drawlist->AddText({ (x - ImGui::CalcTextSize(text).x / 2) + 1, y + ImGui::CalcTextSize(text).y / 2 }, ImColor(0, 0, 0, item.a), item.text.c_str());
							imgui_drawlist->AddText({ x - ImGui::CalcTextSize(text).x / 2, (y + ImGui::CalcTextSize(text).y / 2) - 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
							imgui_drawlist->AddText({ x - ImGui::CalcTextSize(text).x / 2, (y + ImGui::CalcTextSize(text).y / 2) + 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
						}

						imgui_drawlist->AddText({ x - ImGui::CalcTextSize(text).x / 2, y + ImGui::CalcTextSize(text).y / 2 }, ImColor(item.r, item.g, item.b, item.a), item.text.c_str());
					}
					else
					{
						if (item.radius == 1)
						{
							if (item.outline)
							{
								imgui_drawlist->AddText({ x + 1 - ImGui::CalcTextSize(item.text.c_str()).x, y }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x - 1 - ImGui::CalcTextSize(item.text.c_str()).x, y }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x - ImGui::CalcTextSize(item.text.c_str()).x, y + 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x - ImGui::CalcTextSize(item.text.c_str()).x, y - 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
							}

							imgui_drawlist->AddText({ x - ImGui::CalcTextSize(item.text.c_str()).x, y }, ImColor(item.r, item.g, item.b, item.a), item.text.c_str());
						}
						else
						{
							if (item.outline)
							{
								imgui_drawlist->AddText({ x + 1, y }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x - 1, y }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x, y + 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
								imgui_drawlist->AddText({ x, y - 1 }, ImColor(0, 0, 0, item.a), item.text.c_str());
							}

							imgui_drawlist->AddText({ x, y }, ImColor(item.r, item.g, item.b, item.a), item.text.c_str());
						}
					}
				}

				ImGui::PopFont();
			}
		}
	}

	return draw_cursor;
}