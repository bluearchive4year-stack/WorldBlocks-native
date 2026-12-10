// g++ -O2 -std=c++17 -I../src test_terrain.cpp ../src/terrain_core.cpp ../src/wb_noise.cpp -o t_terrain && ./t_terrain
#include "terrain_core.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>

using namespace wb;
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (line %d)\n", msg, __LINE__); fails++; } } while (0)

// ค่าอ้างอิงจากการจำลองเลขคณิต int64 แบบ wrap ใน Python
static const struct { long long x, y, z; double v; } HREF[] = {{0,0,0,0.0},{1,2,3,0.4547816528430099},{100,254,200,0.6755271310082942},{4095,0,4095,0.8921754771659838},{-1,5,-1,0.371839712201459},{1234,931,2345,0.6479464374937544},{4000,131,17,0.736084740681523},{-3,300,4090,0.02428300189867093}};

int main() {
	for (auto &h : HREF) {
		double v = hash01(h.x, h.y, h.z);
		if (std::fabs(v - h.v) > 1e-15) { printf("hash(%lld,%lld,%lld)=%.17g expected %.17g\n", h.x, h.y, h.z, v, h.v); fails++; }
	}
	TerrainCfg cfg;
	Terrain t(12345, cfg);
	Terrain t2(12345, cfg);

	// ความสูงผิวต้องอยู่ในช่วง และคงที่ (deterministic)
	int hmin = 1 << 30, hmax = 0;
	for (int x = 0; x < 4096; x += 37) for (int z = 0; z < 4096; z += 41) {
		int h = t.surface_height(x, z);
		CHECK(h == t2.surface_height(x, z), "deterministic height");
		CHECK(h >= cfg.ow_bottom + 30 && h <= cfg.mountain_max, "height in range");
		hmin = std::min(hmin, h); hmax = std::max(hmax, h);
	}
	printf("surface height range seen: %d..%d (sea %d)\n", hmin, hmax, cfg.sea_level);
	CHECK(hmax - hmin > 40, "terrain has relief");

	// chunk: ขนาด, ก้นโลก, ไม่มี id นอกช่วง, ตรงกันเมื่อสร้างซ้ำ
	std::set<int> ids;
	int land_biomes[9] = {};
	for (int cx = 20; cx < 110; cx += 11) for (int cz = 20; cz < 110; cz += 13) {
		std::vector<uint16_t> a, b; int ma, mb;
		t.generate(cx, cz, a, ma);
		t2.generate(cx, cz, b, mb);
		CHECK(a == b && ma == mb, "chunk deterministic");
		CHECK(a.size() % 256 == 0 && (int)(a.size() >> 8) == std::min(ma + 24, cfg.world_height), "trim size");
		for (int i = 0; i < 256; i++) {
			CHECK(a[((size_t)(cfg.ow_bottom - 1) << 8) | i] == cfg.BEDROCK, "bedrock under");
			CHECK(a[((size_t)cfg.ow_bottom << 8) | i] == cfg.BEDROCK, "bedrock floor");
			CHECK(a[((size_t)(cfg.sea_level + 1 < (int)(a.size() >> 8) ? cfg.sea_level + 1 : 0) << 8) | i] != 65535, "ok");
		}
		for (uint16_t v : a) ids.insert(v);
		land_biomes[t.land_biome(cx * 16, cz * 16, cfg.sea_level + 5)]++;
		// ใต้ y=128 (ก้นโลกถึงนรก) ต้องว่างยกเว้นหินแข็งชั้นล่าง
		for (int y = 0; y < cfg.ow_bottom - 1; y++) for (int i = 0; i < 256; i++) CHECK(a[((size_t)y << 8) | i] == 0, "below floor is air");
	}
	printf("block ids seen:");
	for (int id : ids) printf(" %d", id);
	printf("\nland biome samples:");
	for (int i = 0; i < 9; i++) printf(" %d", land_biomes[i]);
	printf("\n");
	CHECK(ids.count(cfg.STONE) && ids.count(cfg.WATER) && ids.count(cfg.GRASS), "has stone/water/grass");
	CHECK(ids.count(cfg.OAK_LOG) || ids.count(cfg.BIRCH_LOG) || ids.count(cfg.SPRUCE_LOG), "has trees");
	CHECK(ids.count(cfg.TALL_GRASS), "has plants");
	CHECK(ids.count(cfg.AIR), "has caves/air");

	// ความเร็ว (เครื่องนี้ ไม่ใช่มือถือ)
	auto t0 = std::chrono::steady_clock::now();
	std::vector<uint16_t> out; int my;
	for (int i = 0; i < 200; i++) t.generate(40 + i % 20, 40 + i / 20, out, my);
	double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 200.0;
	printf("generate: %.2f ms/chunk (เครื่องนี้)\n", ms);
	printf(fails ? "FAILED %d\n" : "ALL OK\n", fails);
	return fails ? 1 : 0;
}
