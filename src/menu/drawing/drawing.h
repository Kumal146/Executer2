#ifndef DRAWING_H
#define DRAWING_H

#include <iostream>
#include <vector>
#include <functional>
#include <d3d11.h>

enum draw_type
{
	rect,
	text,
	circle,
	line,
	cursor,
	image,
	shadow_rect,
	shadow_circle
};

struct draw_item
{
	char type;
	float x, y;
	float w, h;
	int r, g, b, a;
	int font;
	bool centered;
	std::string text;
	bool outline;
	int radius, smooth;
	float smoothing, thickness;
	bool pixels;
};

struct texture_cache
{
	__int32 identifier;
	std::string data;
};

namespace drawing
{
	std::vector<draw_item> get_drawlist();

	void new_drawlist();
	void update_drawlist();

	void draw_rect(float x, float y, float w, float h, int r, int g, int b, int a, bool filled, float rounding, float thickness, bool pixels, int rounding_flags);
	void draw_circle(float x, float y, int radius, int ew, int r, int g, int b, int a, bool filled, float thickness, bool pixels);
	void draw_text(std::string text, float x, float y, float scale, int r, int g, int b, int a, bool centered, bool outline, bool pixels, bool right, int font);
	void draw_line(float x, float y, float x2, float y2, int r, int g, int b, int a, int width, bool pixels);
	void draw_cursor(int type);
	void draw_image(int image, float x, float y, float w, float h);

	int load_font(std::string data, __int32 size, float scale);
	int load_image(std::string data);

	bool rebuild_fonts();

	void set_streamproof(bool status);
	bool get_streamproof();

	std::vector<texture_cache> get_texture_cache();
	void push_texture(__int32 indentifier, ID3D11ShaderResourceView* shader);

	bool draw(int window_width, int window_height);
}

#endif