#include "renderer.h"

#include "../../dependencies/imgui/imgui.h"
#include "../../dependencies/imgui/imgui_impl_win32.h"
#include "../../dependencies/imgui/imgui_impl_dx11.h"

#include "../../dependencies/imgui/imgui_internal.h"

#include "../../misc/lazy_importer/lazy_importer.h"
#include "../../misc/xor/xor.h"
#include "../../misc/memory/memory.h"
#include "../../misc/memory/pattern.h"

#include "../../core/misc/conhost/conhost.h"

#include "../../dependencies/minhook/MinHook.h"

#include "../../core/features/misc/misc.h"
#include "../../core/features/online/online.h"
#include "../../core/features/self/self.h"
#include "../../core/features/esp/esp.h"
#include "../../core/features/weapon/weapon.h"
#include "../../core/features/aimbot/aimbot.h"

#include "../../core/console/console.h"

//EXECUTER


#include "../../core/non_isolated/non_isolated.h"
#include "../../invoker/invoker.h"
#include "../../core/executor/executor.h"
#include "../../core/resources/resources/resources.h"
#include "../../core/resources/eventlogger/eventlogger.h"
#include "../../core/resources/resources_manager.h"


#include "fonts/icons.h"
#include "../../core/misc/net/net.h"
#include "../../core/threading/threading.h"

#include "../../core/features/handler.h"
#include "../drawing/drawing.h"

#include "../../auth/auth.h"

#define STB_IMAGE_IMPLEMENTATION
#include "misc/file_dialog/ImFileDialog.h"
#include "misc/text_editor/TextEditor.h"

#include <D3DX11tex.h>
// D3DX11 lib linked via NuGet Microsoft.DXSDK.D3DX targets

typedef HRESULT(__stdcall* Present) (IDXGISwapChain* pSwapChain, UINT SyncInterval, UINT Flags);
typedef LRESULT(CALLBACK* WNDPROC)(HWND, UINT, WPARAM, LPARAM);
extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

Present g_original_present;
WNDPROC g_original_wndproc;
bool g_can_show_menu = true;
bool g_inited;
ID3D11Device* pDevice = NULL;
ID3D11DeviceContext* pContext = NULL;
ID3D11RenderTargetView* mainRenderTargetView;

ID3D11ShaderResourceView* general_texture = nullptr;
ID3D11ShaderResourceView* projectile_texture = nullptr;
ID3D11ShaderResourceView* self_texture = nullptr;
ID3D11ShaderResourceView* world_texture = nullptr;
ID3D11ShaderResourceView* eye_texture = nullptr;
ID3D11ShaderResourceView* movement_texture = nullptr;
ID3D11ShaderResourceView* logo_texture = nullptr;

HWND window = NULL;
int width, height;

char serverurl[64] = "";

bool shbypass;
bool production;
bool testing = false;

ImFont* font = nullptr;
ImFont* arrow = nullptr;





std::vector<LuaRuntime*> g_runtimes;




#include "../../misc/keybinds/keybinds.h"

LRESULT __stdcall wnd_proc(const HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	keybinds::handle_keys(uMsg, wParam);

	if (uMsg == WM_KEYDOWN && LOWORD(wParam) == open_key && g_can_show_menu == true)
	{
		g_show_menu ^= 1;
		g_can_show_menu = false;
	}

	if (uMsg == WM_KEYUP && LOWORD(wParam) == open_key)
	{
		g_can_show_menu = true;

		ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam);

		if(block_input)
			return true;
	}

	if (g_show_menu)
	{
		ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam);

		if(block_input)
			return true;
	}

	return CallWindowProc(g_original_wndproc, hWnd, uMsg, wParam, lParam);
}

bool resetting = false;
bool safe_enabled = true;
bool was_enabled = false;

// Game-thread tick callback (replaces TestScriptThread::DoRun)
// Registered via threading::set_tick_callback, runs on CfxThread's OnTick
static void GameTickCallback()
{
	functions::tick();

	if (netevent_bypass)
	{
		net::enable_netevent_bypass();

		if (!resetting)
		{
			__try {
				drawing::new_drawlist();

				executor::run_bookmarks();

				drawing::update_drawlist();
			}
			__except (EXCEPTION_EXECUTE_HANDLER) {
			}
		}
		else
		{
			for (auto runtime : g_runtimes)
				runtime->Stop();

			g_runtimes.clear();

			resources::reset_runtime();

			resetting = false;
		}

		net::disable_netevent_bypass();
	}
	else
	{
		if (!resetting)
		{
			__try {
				drawing::new_drawlist();

				executor::run_bookmarks();

				drawing::update_drawlist();
			}
			__except (EXCEPTION_EXECUTE_HANDLER) {
			}
		}
		else
		{
			for (auto runtime : g_runtimes)
				runtime->Stop();

			g_runtimes.clear();

			resources::reset_runtime();

			resetting = false;
		}
	}
}

float animation_progress = 0.f;
int tab_count;
bool streamproof_menus = false;

#define lerp(a, b, t) (a + (b-a) * t)

bool thread_inited = false;
bool should_create_thread = false;
bool loadedtex = false;

TextEditor g_editor;
std::string username;

ID3D11ShaderResourceView* load_texture(std::string data)
{
	ID3D11ShaderResourceView* img;

	D3DX11_IMAGE_LOAD_INFO info;
	ID3DX11ThreadPump* pump{ nullptr };

	D3DX11CreateShaderResourceViewFromMemory(pDevice, data.data(), data.length(), &info, pump, &img, 0);

	return img;
}

bool IsMenuOpen() {
	return g_show_menu;
}

uint64_t last_heartbeat = 0;

#include "../../utils/fiDevice.h"
#include "fonts/fonts.h"
#include "../../dependencies/imgui/imgui_freetype.h"
#include "fonts/color.h"

HRESULT __stdcall hk_present(IDXGISwapChain* pSwapChain, UINT SyncInterval, UINT Flags)
{

	if (!g_inited)
	{
		if (SUCCEEDED(pSwapChain->GetDevice(__uuidof(ID3D11Device), (void**)&pDevice)))
		{
			memory::delete_function(renderer::hook);

			username = auth::get_username();

			if(!username.empty())
			{
				pDevice->GetImmediateContext(&pContext);

				DXGI_SWAP_CHAIN_DESC sd;
				ID3D11Texture2D* pBackBuffer;

				pSwapChain->GetDesc(&sd);
				pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&pBackBuffer);

				window = sd.OutputWindow;

				pDevice->CreateRenderTargetView(pBackBuffer, NULL, &mainRenderTargetView);

				pBackBuffer->Release();

				g_original_wndproc = (WNDPROC)IMPORT(SetWindowLongPtrW)(window, GWLP_WNDPROC, (LONG_PTR)wnd_proc);

				ImGui::CreateContext();

				ImGuiIO& io = ImGui::GetIO();

				io.ConfigFlags = ImGuiConfigFlags_NoMouseCursorChange;

				ImGui_ImplWin32_Init(window);
				ImGui_ImplDX11_Init(pDevice, pContext);

				auto style = &ImGui::GetStyle();

				style->WindowPadding = ImVec2(0, 0);
				style->WindowBorderSize = 0.f;
				style->ItemSpacing = ImVec2(7, 7);
				style->ScrollbarSize = 2.f;

				ImGui::StyleColorsDark();

				g_inited = true;

				ImFontConfig cfg;
				cfg.FontBuilderFlags = ImGuiFreeTypeBuilderFlags_ForceAutoHint | ImGuiFreeTypeBuilderFlags_Bitmap;

				font = io.Fonts->AddFontFromMemoryTTF(museo_700_binary, sizeof(museo_700_binary), 12.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
				arrow = io.Fonts->AddFontFromMemoryTTF(arrow_binary, sizeof(arrow_binary), 10.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());

				D3DX11_IMAGE_LOAD_INFO info; ID3DX11ThreadPump* pump{ nullptr };

				if (general_texture == nullptr)
					D3DX11CreateShaderResourceViewFromMemory(pDevice, general_binary, sizeof(general_binary), &info, pump, &general_texture, 0);
				if (projectile_texture == nullptr)
					D3DX11CreateShaderResourceViewFromMemory(pDevice, projectile_binary, sizeof(projectile_binary), &info, pump, &projectile_texture, 0);
				if (self_texture == nullptr)
					D3DX11CreateShaderResourceViewFromMemory(pDevice, exploits_binary, sizeof(exploits_binary), &info, pump, &self_texture, 0);
				if (world_texture == nullptr)
					D3DX11CreateShaderResourceViewFromMemory(pDevice, world_binary, sizeof(world_binary), &info, pump, &world_texture, 0);
				if (eye_texture == nullptr)
					D3DX11CreateShaderResourceViewFromMemory(pDevice, eye_binary, sizeof(eye_binary), &info, pump, &eye_texture, 0);
				if (movement_texture == nullptr)
					D3DX11CreateShaderResourceViewFromMemory(pDevice, movement_binary, sizeof(movement_binary), &info, pump, &movement_texture, 0);
				if (logo_texture == nullptr)
					D3DX11CreateShaderResourceViewFromMemory(pDevice, logo_binary, sizeof(logo_binary), &info, pump, &logo_texture, 0);



				D3D11_TEXTURE2D_DESC backbuffer_desc;

				pBackBuffer->GetDesc(&backbuffer_desc);

				width = backbuffer_desc.Width;
				height = backbuffer_desc.Height;


				ifd::FileDialog::Instance().CreateTexture = [&](uint8_t* data, int w, int h, char fmt) -> void* {
					D3D11_TEXTURE2D_DESC texDesc;
					ZeroMemory(&texDesc, sizeof(texDesc));
					texDesc.Width = w;
					texDesc.Height = h;
					texDesc.MipLevels = 1;
					texDesc.ArraySize = 1;
					texDesc.Format = fmt == 0 ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
					texDesc.SampleDesc.Count = 1;
					texDesc.Usage = D3D11_USAGE_DEFAULT;
					texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
					texDesc.CPUAccessFlags = 0;
					texDesc.MiscFlags = 0;

					D3D11_SUBRESOURCE_DATA initData;
					ZeroMemory(&initData, sizeof(initData));
					initData.pSysMem = data;
					initData.SysMemPitch = w * (fmt == 0 ? 4 : 3);
					initData.SysMemSlicePitch = 0;

					ID3D11Texture2D* tex = nullptr;
					HRESULT hr = pDevice->CreateTexture2D(&texDesc, &initData, &tex);

					if (FAILED(hr))
						return static_cast<void*>(nullptr);

					ID3D11ShaderResourceView* srv = nullptr;

					hr = pDevice->CreateShaderResourceView(tex, nullptr, &srv);

					if (FAILED(hr)) {
						tex->Release();
						return static_cast<void*>(nullptr);
					}

					tex->Release();

					return static_cast<void*>(srv);
				};

				ifd::FileDialog::Instance().DeleteTexture = [](void* tex) 
				{
					if (tex) 
					{
						ID3D11ShaderResourceView* srv = static_cast<ID3D11ShaderResourceView*>(tex);
						srv->Release();
					}
				};
			}
		}
		else
			return g_original_present(pSwapChain, SyncInterval, Flags);
	}

	if (!thread_inited && should_create_thread)
	{
		// Register tick callback with CfxThread-based threading system
		threading::set_tick_callback(GameTickCallback);
		thread_inited = threading::is_ready();

		if (thread_inited)
			executor::on_load();
	}

	if (resources::reset())
	{
		if (auth::connected(net::get_ip()))
		{
			thread_inited = false;
			should_create_thread = true;

			for (auto runtime : g_runtimes)
				runtime->Stop();

			g_runtimes.clear();
			resources::reset_runtime();
			console::clear();


			console::log((std::string)_("[core]: Connected to server!"), 0, 0, 255);
		}
	}

	std::vector<texture_cache> cache = drawing::get_texture_cache();

	for (auto cached : cache)
		drawing::push_texture(cached.identifier, load_texture(cached.data));

	if (pDevice || pContext)
	{
		ID3D11Texture2D* renderTargetTexture = nullptr;

		if (!mainRenderTargetView)
		{
			if (SUCCEEDED(pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<LPVOID*>(&renderTargetTexture))))
			{
				pDevice->CreateRenderTargetView(renderTargetTexture, nullptr, &mainRenderTargetView);
				renderTargetTexture->Release();

				D3D11_TEXTURE2D_DESC backbuffer_desc;

				renderTargetTexture->GetDesc(&backbuffer_desc);

				width = backbuffer_desc.Width;
				height = backbuffer_desc.Height;
			}
		}
	}

	if (!safe_enabled)
	{
		if (!was_enabled)
		{
			was_enabled = true;
			event_logger::init();
		}
	}
	else
		was_enabled = false;

	invoker::set_hook_enabled(true);

	if (drawing::rebuild_fonts())
	{
		ImGuiIO& io = ImGui::GetIO();

		io.Fonts->Build();

		ImGui_ImplDX11_InvalidateDeviceObjects();
	}

	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	auto lua_API_drawlist = drawing::get_drawlist();

	ImGui::SetNextWindowSize({ (float)width, (float)height });
	ImGui::SetNextWindowPos({ 0,0 });

	ImGui::Begin(_("Overlay"), NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse);

	functions::render(width, height);

	bool draw_cursor = drawing::draw(width, height);

	ImGui::End();

	if(!draw_cursor)
		ImGui::GetIO().MouseDrawCursor = g_show_menu;
	else
		ImGui::GetIO().MouseDrawCursor = true;

	animation_progress = lerp(animation_progress, g_show_menu ? 500 : 0, ImGui::GetIO().DeltaTime * 8.f);

	if (animation_progress > 500)
		animation_progress = 500;

	if (animation_progress > 0)
	{
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, animation_progress / 500);
		ImGui::SetNextWindowSize(ImVec2(673, 405));
		ImGui::Begin("#24151", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse);
		{

			const ImVec2 pos = ImGui::GetWindowPos();
			ImDrawList* draw = ImGui::GetWindowDrawList();
		
			draw->AddRectFilled(pos, ImVec2(pos.x + 673, pos.y + 405), ImGui::GetColorU32(colors::window_background), 8.f);
			draw->AddRectFilled(ImVec2(pos.x + 2, pos.y + 2), ImVec2(pos.x + 160, pos.y + 403), ImGui::GetColorU32(colors::window_left_side), 8.f, ImDrawFlags_RoundCornersLeft);
			draw->AddRectFilled(ImVec2(pos.x + 161, pos.y + 2), ImVec2(pos.x + 671, pos.y + 403), ImGui::GetColorU32(colors::window_right_side), 8.f, ImDrawFlags_RoundCornersRight);
			draw->AddRect(ImVec2(pos.x + 1, pos.y + 1), ImVec2(pos.x + 672, pos.y + 404), ImGui::GetColorU32(colors::window_outline), 8.f);
			draw->AddLine(ImVec2(pos.x + 160, pos.y + 2), ImVec2(pos.x + 160, pos.y + 403), ImGui::GetColorU32(colors::window_outline));
			draw->AddText(ImVec2(pos.x + 15, pos.y + 15), ImGui::GetColorU32(colors::window_group_text), _("Aimbot"));
			draw->AddText(ImVec2(pos.x + 15, pos.y + 126), ImGui::GetColorU32(colors::window_group_text), _("Visuals"));
			draw->AddText(ImVec2(pos.x + 15, pos.y + 276), ImGui::GetColorU32(colors::window_group_text), _("Miscellaneous"));
			draw->AddLine(ImVec2(pos.x + 66, pos.y + 23), ImVec2(pos.x + 150, pos.y + 23), ImGui::GetColorU32(colors::window_outline));
			draw->AddLine(ImVec2(pos.x + 63, pos.y + 134), ImVec2(pos.x + 150, pos.y + 134), ImGui::GetColorU32(colors::window_outline));
			draw->AddLine(ImVec2(pos.x + 103, pos.y + 284), ImVec2(pos.x + 150, pos.y + 284), ImGui::GetColorU32(colors::window_outline));
			ImTextureID logoTextureID = (ImTextureID)logo_texture;

			if (IsMenuOpen()) {
				ImVec2 startPos = ImVec2(22, 359);
				ImVec2 endPos = ImVec2(50, 383);
				ImVec2 pos1 = ImVec2(pos.x + startPos.x, pos.y + startPos.y);
				ImVec2 pos2 = ImVec2(pos.x + endPos.x, pos.y + endPos.y);
				draw->AddImage(logoTextureID, pos1, pos2);
			}

			std::string username = auth::get_username();
			draw->AddText(ImVec2(pos.x + 70, pos.y + 363), ImGui::GetColorU32(colors::window_username), username.c_str());

				/// TAP Creator
			 
			{
				ImGui::SetCursorPos(ImVec2(8, 38));
				ImGui::BeginGroup();
				{
					ImTextureID generalTextureID = (ImTextureID)general_texture;
					ImTextureID projectileTextureID = (ImTextureID)projectile_texture;

					if (ImGui::Tab(_("General"), generalTextureID, 0 == tab_count))
						tab_count = 0;
					if (ImGui::Tab(_("Weapon"), projectileTextureID, 1 == tab_count))
						tab_count = 1;
				}
				ImGui::EndGroup();
				
				ImGui::SetCursorPos(ImVec2(8, 149));
				ImGui::BeginGroup();
				{
					ImTextureID movementTextureID = (ImTextureID)movement_texture;
					ImTextureID worldTextureID = (ImTextureID)world_texture;
					ImTextureID eyeTextureID = (ImTextureID)eye_texture;

					if (ImGui::Tab(_("Players"), movementTextureID, 2 == tab_count))
						tab_count = 2;
					if (ImGui::Tab(_("World"), worldTextureID, 3 == tab_count))
						tab_count = 3;
					if (ImGui::Tab(_("View"), eyeTextureID, 4 == tab_count))
						tab_count = 4;
				}
				ImGui::EndGroup();

				ImGui::SetCursorPos(ImVec2(8, 299));
				ImGui::BeginGroup();
				{
					ImTextureID movementTextureID = (ImTextureID)movement_texture;
					if (ImGui::Tab(_("Misc"), movementTextureID, 5 == tab_count))
						tab_count = 5;
					if (ImGui::Tab(_("Executer"), movementTextureID, 6 == tab_count))
						tab_count = 6;
					if (ImGui::Tab(_("Resource"), movementTextureID, 7 == tab_count))
						tab_count = 7;
					if (ImGui::Tab(_("Resource234234"), movementTextureID, 8 == tab_count))
						tab_count = 8;
				}
				ImGui::EndGroup();
			}

			switch (tab_count)
			{

			case 0:
				ImGui::SetCursorPos(ImVec2(171, 12));
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10, 10));
				ImGui::DefaultBeginChild(_("content"), ImVec2(490, 481), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
				{
					aimbot::draw();
				}
				ImGui::DefaultEndChild();
				ImGui::PopStyleVar();

				break;

			case 1:
				ImGui::SetCursorPos(ImVec2(171, 12));
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10, 10));
				ImGui::DefaultBeginChild(_("content"), ImVec2(490, 481), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
				{
					weapon::draw();
				}
				ImGui::DefaultEndChild();
				ImGui::PopStyleVar();

				break;

			case 2:
				ImGui::SetCursorPos(ImVec2(171, 12));
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10, 10));
				ImGui::DefaultBeginChild(_("content"), ImVec2(490, 481), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
				{
					self::draw();
				}
				ImGui::DefaultEndChild();
				ImGui::PopStyleVar();

				break;

			case 3:
				ImGui::SetCursorPos(ImVec2(171, 12));
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10, 10));
				ImGui::DefaultBeginChild(_("content"), ImVec2(490, 481), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
				{
					online::draw();
				}
				ImGui::DefaultEndChild();
				ImGui::PopStyleVar();

				break;

			case 4:
				ImGui::SetCursorPos(ImVec2(171, 12));
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10, 10));
				ImGui::DefaultBeginChild(_("content"), ImVec2(490, 481), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
				{
					esp::draw();
				}
				ImGui::DefaultEndChild();
				ImGui::PopStyleVar();

				break;

			case 5:
				ImGui::SetCursorPos(ImVec2(171, 12));
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10, 10));
				ImGui::DefaultBeginChild(_("content"), ImVec2(490, 481), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
				{
					ImGui::BeginGroup();
					{
						ImGui::BeginChild(_("Settings"), ImVec2(240, 380));
						{
							ImGui::Text(_("IP: %s"), net::get_ip_with_port().c_str());

							int m;
							ImGui::Spacing();

							ImGui::Keybind(_("Menu Key"), &open_key, &m);
							static float color[4] = { colors::accent.x, colors::accent.y, colors::accent.z, 1.f };
							if (ImGui::ColorEdit4(_("Menu Color"), color, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreview))
							{
								colors::accent.x = color[0];
								colors::accent.y = color[1];
								colors::accent.z = color[2];
							}

							ImGui::Spacing();

							if (ImGui::Button(_("Unload")))
							{
								resources::reset_runtime();
								renderer::unhook();

								g_show_menu = false;
							}

							ImGui::Checkbox(_("Block Input"), &block_input);
							ImGui::Checkbox(_("Net Event Bypass"), &netevent_bypass);
							ImGui::Checkbox(_("Scripthook Bypass"), &shbypass);
							ImGui::Checkbox(_("Safe Mode"), &safe_enabled);

							if (ImGui::Button(_("Bugged Name")))
							{
								std::string name;

								for (int i = 0; i < 1028; i++)
									name += '\n';

								net::set_player_name(name);
							}
						}
						ImGui::EndChild();
					}
					ImGui::EndGroup();

					ImGui::SameLine();

					ImGui::BeginGroup();
					{
						misc::draw();
					}
					ImGui::EndGroup();

				}
				ImGui::DefaultEndChild();
				ImGui::PopStyleVar();

				break;


			case 6:
				ImGui::SetCursorPos(ImVec2(171, 12));
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10, 10));
				ImGui::DefaultBeginChild(_("content"), ImVec2(490, 481), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
				{


					non_isolated::draw();

					/*
					ImGui::BeginGroup();
					{


						

						
						
						ImGui::BeginChild(_("Executer"), ImVec2(430, 380));
						{
							
							g_editor.Render("Code", ImVec2(ImGui::GetWindowSize().x / 1.35, ImGui::GetWindowSize().y - (376 - 272)), false);

							if (ImGui::Button(_("Run"), ImVec2((ImGui::GetWindowWidth() - 32) / 2, 30)))
							{
								auto runtime = new LuaRuntime;

								runtime->Run(g_editor.GetText());

								g_runtimes.push_back(runtime);
							}

							ImGui::SameLine();

							if (ImGui::Button(_("Run File"), ImVec2((ImGui::GetWindowWidth() - 32) / 2, 30)))
								ifd::FileDialog::Instance().Open(
									_("OpenLuaMenu"), // ID des Dateidialogs
									_("Open a Lua File"), // Titel der Dialogbox
									_("Lua file (*.lua){.lua}") // Dateifilter
								);

							if (ifd::FileDialog::Instance().IsDone(_("OpenLuaMenu")))
							{
								if (ifd::FileDialog::Instance().HasResult())
								{
									std::string result = ifd::FileDialog::Instance().GetResult().string();

									auto runtime = new LuaRuntime;

									runtime->RunFile(result);

									g_runtimes.push_back(runtime);
								}

								ifd::FileDialog::Instance().Close();
							}

							if (ImGui::Button(_("Stop"), ImVec2((ImGui::GetWindowWidth() - 32) / 2, 30)))
							{
								GetDevice("asdf", 0);
								resetting = true;
							}

							ImGui::SameLine();

							if (ImGui::Button(_("Fix"), ImVec2((ImGui::GetWindowWidth() - 32) / 2, 30)))
							{
								threading::set_tick_callback(GameTickCallback);
								thread_inited = threading::is_ready();
								if (thread_inited) executor::on_load();
							}
							
						}
						ImGui::EndChild();
						
						
					}
					ImGui::EndGroup();
					*/

				}
				ImGui::DefaultEndChild();
				ImGui::PopStyleVar();

				break;
				//
			case 7:
				ImGui::SetCursorPos(ImVec2(171, 12));
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10, 10));
				ImGui::DefaultBeginChild(_("content"), ImVec2(490, 481), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
				{
					resources_manager::draw();

				}
				ImGui::DefaultEndChild();
				ImGui::PopStyleVar();

				break;

			}
		}
		ImGui::End();
		ImGui::PopStyleVar();
		
	}
	else
		ifd::FileDialog::Instance().Close();

	if (shbypass)
		net::enable_shbypass();

	ImGui::EndFrame();

	pContext->OMSetRenderTargets(1, &mainRenderTargetView, NULL);

	ImGui::Render();

	if (mainRenderTargetView)
	{
		mainRenderTargetView->Release();
		mainRenderTargetView = nullptr;
	}

	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

	return g_original_present(pSwapChain, SyncInterval, Flags);
}

std::uint64_t render_vtable[17];
__int64 address;

bool __declspec(noinline) renderer::hook()
{
	__int64 rage_graphics_five = (__int64)memory::get_module_a(_("rage-graphics-five.dll"));
	
	if (rage_graphics_five)
	{

		std::string pattern_0_str = auth::get_pattern(0);
		std::string mask_0_str = auth::get_mask(3);

		__int64 pattern = (__int64)memory::find_pattern_image((PCHAR)rage_graphics_five, pattern_0_str.data(), mask_0_str.data()); // "\x00\x8B\x05\x00\x00\x00\x00\x48\x8B\x08\x48\x8B\x01\x8B\x00" "?xx????xxxxxx?"

		pattern_0_str.clear();
		mask_0_str.clear();

		memory::delete_function(auth::get_pattern);
		memory::delete_function(auth::get_mask);

		long relative = *(long*)(pattern + 0x3);

		void* absolute_addr = (void*)(pattern + relative + 0x7);

		auto g_dxgiSwapChain = **(IDXGISwapChain***)(absolute_addr);

		uintptr_t* vt = *(uintptr_t**)(g_dxgiSwapChain);

		memory::_memcpy((uint8_t*)&render_vtable, (uint8_t*)vt, 18 * sizeof(uintptr_t));


		g_original_present = (Present)vt[8];
		render_vtable[8] = (uintptr_t)&hk_present;


		*(void**)g_dxgiSwapChain = render_vtable;
		return true;
	}
	else
		return false;
}

bool renderer::unhook()
{	
	render_vtable[8] = (uintptr_t)g_original_present;

	return true;
}