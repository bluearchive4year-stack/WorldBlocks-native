#include "wb_noise.h"

#include "FastNoiseLite.h"

namespace wb {

struct Noise::Impl {
	fastnoiselite::FastNoiseLite n;
};

Noise::Noise(int32_t seed, double freq, int octaves) : p(new Impl) {
	using FN = fastnoiselite::FastNoiseLite;
	FN &n = p->n;
	// ค่าเริ่มต้นเดียวกับ constructor ของ FastNoiseLite (Godot)
	n.SetNoiseType(FN::NoiseType_OpenSimplex2S);
	n.SetSeed(0);
	n.SetFrequency(0.01f);
	n.SetFractalType(FN::FractalType_FBm);
	n.SetFractalOctaves(5);
	n.SetFractalLacunarity(2.0f);
	n.SetFractalGain(0.5f);
	n.SetFractalWeightedStrength(0.0f);
	n.SetFractalPingPongStrength(2.0f);
	// แล้วตั้งตาม _make_noise()
	n.SetSeed(seed);
	n.SetNoiseType(FN::NoiseType_OpenSimplex2S);
	n.SetFrequency((float)freq);
	if (octaves > 1) {
		n.SetFractalType(FN::FractalType_FBm);
		n.SetFractalOctaves(octaves);
	} else {
		n.SetFractalType(FN::FractalType_None);
	}
}

Noise::~Noise() = default;

float Noise::get2(float x, float y) const {
	return p->n.GetNoise<float>(x, y);
}

float Noise::get3(float x, float y, float z) const {
	return p->n.GetNoise<float>(x, y, z);
}

} // namespace wb
