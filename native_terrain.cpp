#include "native_terrain.h"
#include "terrain_core.h"

#include <cstring>

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>

using namespace godot;

NativeTerrain::NativeTerrain() {}
NativeTerrain::~NativeTerrain() {}

void NativeTerrain::_bind_methods() {
	ClassDB::bind_method(D_METHOD("setup", "seed", "cfg"), &NativeTerrain::setup);
	ClassDB::bind_method(D_METHOD("generate", "cx", "cz"), &NativeTerrain::generate);
	ClassDB::bind_method(D_METHOD("surface_height", "wx", "wz"), &NativeTerrain::surface_height);
	ClassDB::bind_method(D_METHOD("block_bytes"), &NativeTerrain::block_bytes);
}

static int geti(const Dictionary &d, const char *key, int fallback) {
	StringName k(key);
	return d.has(k) ? (int)(int64_t)d[k] : fallback;
}

void NativeTerrain::setup(int64_t seed, const Dictionary &cfg) {
	wb::TerrainCfg c;
#define WB_GET(field, key) c.field = geti(cfg, key, c.field)
	WB_GET(world_height, "world_height");
	WB_GET(ow_bottom, "ow_bottom");
	WB_GET(mountain_max, "mountain_max");
	WB_GET(sea_level, "sea_level");
	WB_GET(hell_max_y, "hell_max_y");
	WB_GET(deepslate_max_y, "deepslate_max_y");
	WB_GET(deepslate_blend, "deepslate_blend");
	WB_GET(cave_min_y, "cave_min_y");
	WB_GET(cave_lava_y, "cave_lava_y");
	WB_GET(AIR, "AIR");
	WB_GET(BEDROCK, "BEDROCK");
	WB_GET(STONE, "STONE");
	WB_GET(DEEPSLATE, "DEEPSLATE");
	WB_GET(DIRT, "DIRT");
	WB_GET(GRASS, "GRASS");
	WB_GET(SAND, "SAND");
	WB_GET(GRAVEL, "GRAVEL");
	WB_GET(SNOW, "SNOW");
	WB_GET(WATER, "WATER");
	WB_GET(LAVA, "LAVA");
	WB_GET(DRY_GRASS, "DRY_GRASS");
	WB_GET(COLD_GRASS, "COLD_GRASS");
	WB_GET(TERRACOTTA, "TERRACOTTA");
	WB_GET(SWAMP_GRASS, "SWAMP_GRASS");
	WB_GET(ACACIA_LOG, "ACACIA_LOG");
	WB_GET(BIRCH_LOG, "BIRCH_LOG");
	WB_GET(RED_SAND, "RED_SAND");
	WB_GET(SPRUCE_LOG, "SPRUCE_LOG");
	WB_GET(OAK_LOG, "OAK_LOG");
	WB_GET(OAK_LEAVES, "OAK_LEAVES");
	WB_GET(BIRCH_LEAVES, "BIRCH_LEAVES");
	WB_GET(SPRUCE_LEAVES, "SPRUCE_LEAVES");
	WB_GET(ACACIA_LEAVES, "ACACIA_LEAVES");
	WB_GET(CACTUS, "CACTUS");
	WB_GET(ICE, "ICE");
	WB_GET(TALL_GRASS, "TALL_GRASS");
	WB_GET(DANDELION, "DANDELION");
	WB_GET(POPPY, "POPPY");
	WB_GET(FERN, "FERN");
	WB_GET(DEAD_BUSH, "DEAD_BUSH");
	WB_GET(ORANGE_LEAVES, "ORANGE_LEAVES");
	WB_GET(RED_LEAVES, "RED_LEAVES");
	WB_GET(YELLOW_LEAVES, "YELLOW_LEAVES");
#undef WB_GET
	_t.reset(new wb::Terrain(seed, c));
}

Dictionary NativeTerrain::generate(int cx, int cz) {
	Dictionary out;
	if (!_t) {
		return out;
	}
	std::vector<uint16_t> buf;
	int max_y = 0;
	_t->generate(cx, cz, buf, max_y);
	PackedByteArray arr;
	arr.resize((int64_t)buf.size() * 2); // 2 ไบต์/บล็อก
	std::memcpy(arr.ptrw(), buf.data(), buf.size() * 2);
	out["blocks"] = arr;
	out["max_y"] = max_y;
	return out;
}

int NativeTerrain::surface_height(int wx, int wz) const {
	return _t ? _t->surface_height(wx, wz) : 0;
}
