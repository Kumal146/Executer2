#ifndef CAMERA_H
#define CAMERA_H

#include <cmath>
#include <cstdint>

#include <d3d9.h>
#include <d3dx9.h>
#pragma comment(lib, "d3d9.lib")
// d3dx9 lib linked via NuGet Microsoft.DXSDK.D3DX targets

#define M_PI 3.14159265358979323846

struct vec3
{
	float x, y, z;

	vec3() : x(0.f), y(0.f), z(0.f)
	{
	}

	vec3(float x, float y, float z) : x(x), y(y), z(z)
	{
	}

	inline float operator[](int i) const
	{
		return ((float*)this)[i];
	}

	inline vec3 operator*(float v) const
	{
		return vec3(x * v, y * v, z * v);
	}

	inline vec3 operator/(float v) const
	{
		return vec3(x / v, y / v, z / v);
	}

	inline vec3& operator+=(const vec3& v)
	{
		x += v.x; y += v.y; z += v.z;

		return *this;
	}

	inline vec3& operator-=(const vec3& v)
	{
		x -= v.x; y -= v.y; z -= v.z;

		return *this;
	}

	inline vec3 operator-(const vec3& v) const
	{
		return vec3(x - v.x, y - v.y, z - v.z);
	}

	inline vec3 operator+(const vec3& v) const
	{
		return vec3(x + v.x, y + v.y, z + v.z);
	}

	inline float length()
	{
		return sqrtf(x * x + y * y + z * z);
	}

	inline float distance(vec3 v)
	{
		return sqrt(((x - v.x) * (x - v.x)) + ((y - v.y) * (y - v.y)) + ((z - v.z) * (z - v.z)));
	}

	float magnitude()
	{
		return sqrt(this->x * this->x + this->y * this->y + this->z * this->z);
	}

	vec3 normalize()
	{
		float num = this->magnitude();

		if (num > 9.99999974737875E-06)
			return { this->x / num, this->y / num, this->z / num };

		return vec3();
	}

	float yaw() const
	{
		return std::atan2(y, x) * (180.0f / M_PI);
	}

	float roll() const
	{
		return std::atan2(-z, std::sqrt(x * x + y * y)) * (180.0f / M_PI);
	}

	float pitch() const
	{
		return std::atan2(y, std::sqrt(x * x + z * z)) * (180.0f / M_PI);
	}

	void get_angles(const vec3& other, float& yawAngle, float& rollAngle, float& pitchAngle) const
	{
		vec3 direction = other - *this;
		yawAngle = direction.yaw();
		rollAngle = direction.roll();
		pitchAngle = direction.pitch();
	}

	float lerp(float a, float b, float t) const
	{
		return a + t * (b - a);
	}

	vec3 smooth(const vec3& target, float smoothingFactor) const
	{
		return vec3(
			lerp(x, target.x, smoothingFactor),
			lerp(y, target.y, smoothingFactor),
			lerp(z, target.z, smoothingFactor)
		);
	}
};

class CPlayerCameraData {
public:
	char _0x0000[48];
	float Fov_Zoom; //0x0030 
	char _0x0034[36];
	__int32 m_ZoomState; //0x0058 1 = Normal, 0 = Zoom, 10000+ = FPS

};

struct CPlayerAngles {
	char pad_0000[16]; //0x0000
	CPlayerCameraData* m_cam_data; //0x0010
	char pad_0018[40]; //0x0018
	vec3 m_fps_angles; //0x0040
	char pad_004C[20]; //0x004C
	vec3 m_cam_pos; //0x0060 // for fps and tps
	char pad_006C[212]; //0x006C
	vec3 m_cam_pos2; //0x0140
	char pad_014C[644]; //0x014C
	vec3 m_tps_angles; //0x03D0
	char pad_03DC[20]; //0x03DC
	vec3 m_fps_cam_pos; //0x03F0
	char pad_03FC[88]; //0x03FC
};

struct Matrix
{
	float m[4][4];

	Matrix() {}

	Matrix(float _11, float _12, float _13, float _14,
		float _21, float _22, float _23, float _24,
		float _31, float _32, float _33, float _34,
		float _41, float _42, float _43, float _44)
	{
		m[0][0] = _11; m[0][1] = _12; m[0][2] = _13; m[0][3] = _14;
		m[1][0] = _21; m[1][1] = _22; m[1][2] = _23; m[1][3] = _24;
		m[2][0] = _31; m[2][1] = _32; m[2][2] = _33; m[2][3] = _34;
		m[3][0] = _41; m[3][1] = _42; m[3][2] = _43; m[3][3] = _44;
	}
};

struct vec2
{
	float x, y;
};

namespace camera
{
	bool IsOnScreen(vec2 coords);
	inline uint64_t ViewPort = 0;
	vec3 world_to_screen(vec3 world_pos, int width, int height);
	CPlayerAngles* get_camera();
	bool init();
}

#endif