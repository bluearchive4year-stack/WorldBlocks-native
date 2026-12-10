#pragma once
// พอร์ตจาก scripts/world/terrain_generator.gd (เฉพาะโลกบน: ไม่มีนรก/สวรรค์) — C++ ล้วน
#include <cstdint>
#include <memory>
#include <vector>

#include "wb_noise.h"

namespace wb {

struct TerrainCfg {
	// ค่าคงที่ของโลก (WorldConfig)
	int world_height = 960, ow_bottom = 128, mountain_max = 504, sea_level = 254, hell_max_y = 127;
	int deepslate_max_y = 192, deepslate_blend = 8, cave_min_y = 128, cave_lava_y = 138;
	// id บล็อก (Blocks)
	int AIR = 0, BEDROCK = 1, STONE = 2, DEEPSLATE = 3, DIRT = 4, GRASS = 5, SAND = 6, GRAVEL = 7, SNOW = 8;
	int WATER = 9, LAVA = 10, DRY_GRASS = 35, COLD_GRASS = 36, TERRACOTTA = 37, SWAMP_GRASS = 38;
	int ACACIA_LOG = 39, BIRCH_LOG = 44, RED_SAND = 206, SPRUCE_LOG = 220, OAK_LOG = 243;
	int OAK_LEAVES = 244, BIRCH_LEAVES = 245, SPRUCE_LEAVES = 246, ACACIA_LEAVES = 247, CACTUS = 248, ICE = 249;
	int TALL_GRASS = 250, DANDELION = 251, POPPY = 252, FERN = 253, DEAD_BUSH = 254;
	int ORANGE_LEAVES = 162, RED_LEAVES = 204, YELLOW_LEAVES = 240;
};

enum Land { PLAINS, DESERT, BADLANDS, SAVANNA, SNOWY, TAIGA, SWAMP, FOREST, BIRCH_FOREST };

// เหมือน TerrainGenerator._hash01 (int 64 บิต วนรอบเหมือน GDScript)
double hash01(int64_t x, int64_t y, int64_t z);

class Terrain {
public:
	Terrain(int64_t seed, const TerrainCfg &cfg);
	~Terrain();

	int surface_height(int wx, int wz) const;
	int land_biome(int wx, int wz, int h) const;
	// out = ข้อมูล chunk ที่ตัดอากาศส่วนบนแล้ว (index = (y<<8)|(z<<4)|x), max_y = ค่าเหมือน ChunkData.max_y
	void generate(int cx, int cz, std::vector<uint16_t> &out, int &max_y);

private:
	TerrainCfg C;
	int32_t _seed;
	std::unique_ptr<Noise> continent, erosion, detail, cheese, tunnel_a, tunnel_b, entrance, river, biome_temp, humid, autumn;
	std::vector<uint16_t> _buf;

	void fill_columns(uint16_t *blocks, int ox, int oz, const int *heights);
	void add_floor_bedrock(uint16_t *blocks, int ox, int oz);
	void carve_caves(uint16_t *blocks, int ox, int oz, const int *heights, int max_h);
	void add_trees(uint16_t *blocks, int ox, int oz, const int *heights);
	void add_plants(uint16_t *blocks, int ox, int oz, const int *heights);
	int slope(const int *heights, int lx, int lz) const;
	double cave_field(int x, int y, int z) const;
	void put(uint16_t *blocks, int x, int y, int z, int id, bool only_air = true) const;
	void disc(uint16_t *blocks, int cx, int y, int cz, int r, int id, bool cut, int wx, int wz) const;
	void tree_oak(uint16_t *blocks, int lx, int h, int lz, int wx, int wz, int log_id, int leaf_id, int th) const;
	void tree_acacia(uint16_t *blocks, int lx, int h, int lz, int wx, int wz, int th) const;
	void tree_spruce(uint16_t *blocks, int lx, int h, int lz, int th) const;
	int forest_leaves(int wx, int wz) const;
	int pick_plant(double r, double grass, double flower) const;
};

} // namespace wb
