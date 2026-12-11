#include "camera.h"

#include "../../misc/memory/memory.h"
#include "../../misc/xor/xor.h"

#include "../../dependencies/imgui/imgui.h"

namespace camera
{
	CPlayerAngles* m_angles = nullptr;
	__int64 m_pattern;
}

bool camera::IsOnScreen(vec2 coords)
{
    if (coords.x < 0.1f || coords.y < 0.1 || coords.x > ImGui::GetIO().DisplaySize.x || coords.y > ImGui::GetIO().DisplaySize.y)
    {
        return false;
    }
    else {
        return true;
    }
}

vec3 camera::world_to_screen(vec3 world_pos, int width, int height)
{

    if (camera::ViewPort != 0) {
        uint64_t viewport = *(uint64_t*)(camera::ViewPort);
        D3DXMATRIX matrix = *(D3DXMATRIX*)(viewport + 0x24C);

        D3DXVECTOR3 screen_pos;

        D3DXMatrixTranspose(&matrix, &matrix);
        D3DXVECTOR4 vectorX = D3DXVECTOR4(matrix._21, matrix._22, matrix._23, matrix._24);
        D3DXVECTOR4 vectorY = D3DXVECTOR4(matrix._31, matrix._32, matrix._33, matrix._34);
        D3DXVECTOR4 vectorZ = D3DXVECTOR4(matrix._41, matrix._42, matrix._43, matrix._44);
        screen_pos.x = (vectorX.x * world_pos.x) + (vectorX.y * world_pos.y) + (vectorX.z * world_pos.z) + vectorX.w;
        screen_pos.y = (vectorY.x * world_pos.x) + (vectorY.y * world_pos.y) + (vectorY.z * world_pos.z) + vectorY.w;
        screen_pos.z = (vectorZ.x * world_pos.x) + (vectorZ.y * world_pos.y) + (vectorZ.z * world_pos.z) + vectorZ.w;
        if (screen_pos.z <= 0.01f) {
            return vec3(0, 0, 0);
        }

        screen_pos.z = 1.0f / screen_pos.z;
        screen_pos.x *= screen_pos.z;
        screen_pos.y *= screen_pos.z;

        float xTmp = width / 2;
        float yTmp = height / 2;

        screen_pos.x += xTmp + (0.5f * screen_pos.x * width + 0.5f);
        screen_pos.y = yTmp - (0.5f * screen_pos.y * height + 0.5f);

        return vec3(screen_pos.x, screen_pos.y, screen_pos.z);
    }
    else {
        return vec3(0, 0, 0);
    }
}

CPlayerAngles* camera::get_camera()
{
	m_angles = *(CPlayerAngles**)(m_pattern + *(DWORD*)(m_pattern + 3) + 7);

	return m_angles;
}

static uint64_t imgbase() {
	return *(uint64_t*)(__readgsqword(0x60) + 0x10);
}

bool camera::init()
{
	__int64 base = (__int64)memory::get_process_base();
	m_pattern = memory::pattern_scan(base, _("48 8B 05 ? ? ? ? 48 8B 98 ? ? ? ? EB"));

	return true;
}