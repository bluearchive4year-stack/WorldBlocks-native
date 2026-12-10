#pragma once
// ตัวห่อ FastNoiseLite (ซอร์สเดียวกับที่ Godot 4.7.2 ใช้: FastNoiseLite.h, MIT) ให้ผล noise ตรงกับ
// FastNoiseLite ของ Godot — ตั้งค่าเหมือน _make_noise() ใน terrain_generator.gd
#include <cstdint>
#include <memory>

namespace wb {

class Noise {
public:
	Noise(int32_t seed, double freq, int octaves);
	~Noise();
	Noise(const Noise &) = delete;
	Noise &operator=(const Noise &) = delete;
	float get2(float x, float y) const;
	float get3(float x, float y, float z) const;

private:
	struct Impl;
	std::unique_ptr<Impl> p;
};

} // namespace wb
