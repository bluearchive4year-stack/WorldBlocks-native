// ต้องไม่ให้คอมไพเลอร์ควบรวม a*b+c เป็น FMA: GDScript คำนวณ double ทีละขั้นตอน
#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "terrain_core.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace wb {

namespace {

const int CAVE_CELL = 4;
const int CHUNK_AREA = 256;

inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int clampi_(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double lerpd(double a, double b, double t) { return a + (b - a) * t; }
inline int64_t wrap_mul(int64_t a, int64_t b) { return (int64_t)((uint64_t)a * (uint64_t)b); }

} // namespace

double hash01(int64_t x, int64_t y, int64_t z) {
	int64_t n = wrap_mul(x, 73856093) ^ wrap_mul(y, 19349663) ^ wrap_mul(z, 83492791);
	n = wrap_mul(n ^ (n >> 13), 1274126177);
	n = (n ^ (n >> 16)) & 0x7FFFFFFF;
	return (double)(n % 10007) / 10007.0;
}

Terrain::Terrain(int64_t seed, const TerrainCfg &cfg) : C(cfg) {
	// seed_value + offset * 7919 → ตัดเหลือ int 32 บิตตอนส่งเข้า FastNoiseLite (เหมือนตอน Godot ตั้งค่า property)
	auto mk = [&](int offset, double freq, int oct) {
		return std::unique_ptr<Noise>(new Noise((int32_t)(seed + (int64_t)offset * 7919), freq, oct));
	};
	_seed = (int32_t)seed;
	continent = mk(1, 0.0012, 4);
	erosion = mk(2, 0.003, 3);
	detail = mk(3, 0.015, 4);
	cheese = mk(4, 0.011, 2);
	tunnel_a = mk(5, 0.017, 1);
	tunnel_b = mk(6, 0.017, 1);
	entrance = mk(7, 0.01, 2);
	biome_temp = mk(20, 0.0022, 2);
	humid = mk(21, 0.0028, 2);
	river = mk(22, 0.0022, 2);
	autumn = mk(23, 0.006, 2);
	_buf.resize((size_t)C.world_height << 8);
}

Terrain::~Terrain() = default;

int Terrain::surface_height(int wx, int wz) const {
	double c = continent->get2((float)wx, (float)wz);
	double e = (double)erosion->get2((float)wx, (float)wz) * 0.5 + 0.5;
	double d = detail->get2((float)wx, (float)wz);
	double sea = (double)C.sea_level;
	double m = clampd((c - 0.22) / 0.5, 0.0, 1.0);
	double h = sea - 1.0 + (c + 0.12) * 28.0 + m * m * (3.0 - 2.0 * m) * 190.0;
	h += d * (3.0 + e * e * 30.0) * (1.0 + m * 1.5);
	if (h > sea + 90.0) {
		h = sea + 90.0 + (h - sea - 90.0) * 0.8;
	}
	double rv = std::fabs((double)river->get2((float)wx, (float)wz));
	if (rv < 0.03 && c > 0.0) {
		double w = 1.0 - rv / 0.03;
		w = w * w * (3.0 - 2.0 * w);
		double land = clampd(1.0 - (h - sea) / 45.0, 0.0, 1.0);
		h = lerpd(h, sea - 4.0, w * land);
	}
	return clampi_((int)h, C.ow_bottom + 30, C.mountain_max);
}

int Terrain::land_biome(int wx, int wz, int h) const {
	double t = biome_temp->get2((float)wx, (float)wz);
	double m = humid->get2((float)wx, (float)wz);
	if (t < -0.18) {
		return m > 0.0 ? TAIGA : SNOWY;
	}
	if (t > 0.2) {
		if (m < -0.12) {
			return t > 0.34 ? BADLANDS : DESERT;
		}
		if (m < 0.12) {
			return SAVANNA;
		}
		return PLAINS;
	}
	if (m > 0.2 && h < C.sea_level + 14) {
		return SWAMP;
	}
	if (m > 0.3) {
		return BIRCH_FOREST;
	}
	if (m > -0.1) {
		return FOREST;
	}
	return PLAINS;
}

void Terrain::generate(int cx, int cz, std::vector<uint16_t> &out, int &max_y) {
	uint16_t *blocks = _buf.data();
	std::memset(blocks, 0, _buf.size() * sizeof(uint16_t));
	int ox = cx * 16;
	int oz = cz * 16;
	int heights[CHUNK_AREA];
	int max_h = 0;
	for (int lz = 0; lz < 16; lz++) {
		for (int lx = 0; lx < 16; lx++) {
			int h = surface_height(ox + lx, oz + lz);
			heights[lz * 16 + lx] = h;
			if (h > max_h) {
				max_h = h;
			}
		}
	}
	fill_columns(blocks, ox, oz, heights);
	carve_caves(blocks, ox, oz, heights, max_h);
	add_trees(blocks, ox, oz, heights);
	add_plants(blocks, ox, oz, heights);
	add_floor_bedrock(blocks, ox, oz);

	max_y = std::max(std::max(max_h + 14, C.sea_level), 0);
	size_t n = (size_t)std::min(max_y + 24, C.world_height) << 8;
	out.assign(blocks, blocks + n);
}

void Terrain::add_floor_bedrock(uint16_t *blocks, int ox, int oz) {
	int floor_y = C.ow_bottom;
	for (int lz = 0; lz < 16; lz++) {
		for (int lx = 0; lx < 16; lx++) {
			int col = lz * 16 + lx;
			blocks[((size_t)(floor_y - 1) << 8) | col] = (uint16_t)C.BEDROCK;
			blocks[((size_t)floor_y << 8) | col] = (uint16_t)C.BEDROCK;
			for (int k = 1; k < 5; k++) {
				if (hash01(ox + lx, floor_y + k, oz + lz) < (double)(5 - k) / 5.5) {
					blocks[((size_t)(floor_y + k) << 8) | col] = (uint16_t)C.BEDROCK;
				}
			}
		}
	}
}

int Terrain::slope(const int *heights, int lx, int lz) const {
	int dx = std::abs(heights[lz * 16 + std::min(lx + 2, 15)] - heights[lz * 16 + std::max(lx - 2, 0)]);
	int dz = std::abs(heights[std::min(lz + 2, 15) * 16 + lx] - heights[std::max(lz - 2, 0) * 16 + lx]);
	return std::max(dx, dz);
}

void Terrain::fill_columns(uint16_t *blocks, int ox, int oz, const int *heights) {
	int sea = C.sea_level;
	for (int lz = 0; lz < 16; lz++) {
		for (int lx = 0; lx < 16; lx++) {
			int wx = ox + lx;
			int wz = oz + lz;
			int col = lz * 16 + lx;
			int h = heights[col];

			int top_id = C.GRASS;
			int sub_id = C.DIRT;
			int sub_depth = 3;
			if (h <= sea + 1) {
				top_id = h >= sea - 14 ? C.SAND : C.GRAVEL;
				sub_id = top_id;
			} else if (h >= sea + 115) {
				top_id = C.STONE;
				sub_depth = 0;
			} else if (h >= sea + 85) {
				top_id = C.SNOW;
				sub_depth = 0;
			} else {
				sub_depth = 3 + (int)(hash01(wx, 0, wz) * 2.0);
				switch (land_biome(wx, wz, h)) {
					case DESERT:
						top_id = C.SAND;
						sub_id = C.SAND;
						sub_depth = 5;
						break;
					case BADLANDS:
						top_id = C.RED_SAND;
						sub_id = C.TERRACOTTA;
						sub_depth = 6;
						break;
					case SAVANNA:
						top_id = C.DRY_GRASS;
						break;
					case SNOWY:
						top_id = C.SNOW;
						break;
					case TAIGA:
						top_id = C.COLD_GRASS;
						break;
					case SWAMP:
						top_id = C.SWAMP_GRASS;
						break;
					default:
						break;
				}
				if (top_id == C.GRASS && slope(heights, lx, lz) >= 6) {
					top_id = C.STONE;
					sub_id = C.STONE;
					sub_depth = 2;
				}
			}

			int deep_top = C.deepslate_max_y;
			int blend = C.deepslate_blend;
			for (int y = C.hell_max_y + 1; y <= h; y++) {
				int id;
				if (y == h) {
					id = top_id;
				} else if (sub_depth > 0 && y >= h - sub_depth) {
					id = sub_id;
				} else if (y < deep_top) {
					id = C.DEEPSLATE;
				} else if (y < deep_top + blend) {
					id = hash01(wx, y, wz) < (double)(deep_top + blend - y) / (double)blend ? C.DEEPSLATE : C.STONE;
				} else {
					id = C.STONE;
				}
				blocks[((size_t)y << 8) | col] = (uint16_t)id;
			}

			bool frozen = false;
			if (h < sea) {
				int lb = land_biome(wx, wz, h);
				frozen = lb == SNOWY || lb == TAIGA;
			}
			for (int y = h + 1; y <= sea; y++) {
				blocks[((size_t)y << 8) | col] = (uint16_t)((frozen && y == sea) ? C.ICE : C.WATER);
			}
		}
	}
}

double Terrain::cave_field(int x, int y, int z) const {
	double cheese_v = cheese->get3((float)x, (float)((double)y * 1.5), (float)z);
	double f_cheese = cheese_v - 0.36;
	double a = tunnel_a->get3((float)x, (float)y, (float)z);
	double b = tunnel_b->get3((float)x, (float)y, (float)z);
	double f_tunnel = 0.14 - std::sqrt(a * a + b * b);
	return std::max(f_cheese, f_tunnel);
}

void Terrain::carve_caves(uint16_t *blocks, int ox, int oz, const int *heights, int max_h) {
	int y0 = C.cave_min_y;
	int top = std::min(max_h, C.world_height - 1);
	if (top <= y0) {
		return;
	}
	int sea = C.sea_level;

	int limit[CHUNK_AREA];
	for (int lz = 0; lz < 16; lz++) {
		for (int lx = 0; lx < 16; lx++) {
			int col = lz * 16 + lx;
			int h = heights[col];
			int lim = h - 8;
			if (h > sea + 1 && (double)entrance->get2((float)(ox + lx), (float)(oz + lz)) > 0.3) {
				lim = h;
			}
			limit[col] = lim;
		}
	}

	int cells_y = (int)std::ceil((double)(top - y0 + 1) / (double)CAVE_CELL);
	int points_y = cells_y + 1;
	std::vector<float> field((size_t)5 * 5 * points_y);
	for (int gy = 0; gy < points_y; gy++) {
		int wy = y0 + gy * CAVE_CELL;
		for (int gz = 0; gz < 5; gz++) {
			for (int gx = 0; gx < 5; gx++) {
				field[(size_t)(gy * 5 + gz) * 5 + gx] = (float)cave_field(ox + gx * CAVE_CELL, wy, oz + gz * CAVE_CELL);
			}
		}
	}

	for (int cy = 0; cy < cells_y; cy++) {
		for (int cz = 0; cz < 4; cz++) {
			for (int cx = 0; cx < 4; cx++) {
				size_t p = (size_t)(cy * 5 + cz) * 5 + cx;
				size_t q = (size_t)((cy + 1) * 5 + cz) * 5 + cx;
				double v000 = field[p], v100 = field[p + 1], v010 = field[p + 5], v110 = field[p + 6];
				double w000 = field[q], w100 = field[q + 1], w010 = field[q + 5], w110 = field[q + 6];
				double peak = std::max(std::max(std::max(v000, v100), std::max(v010, v110)),
						std::max(std::max(w000, w100), std::max(w010, w110)));
				if (peak <= 0.0) {
					continue;
				}
				for (int ly = 0; ly < CAVE_CELL; ly++) {
					int y = y0 + cy * CAVE_CELL + ly;
					if (y > top) {
						break;
					}
					double ty = (double)ly / (double)CAVE_CELL;
					double a00 = lerpd(v000, w000, ty);
					double a10 = lerpd(v100, w100, ty);
					double a01 = lerpd(v010, w010, ty);
					double a11 = lerpd(v110, w110, ty);
					for (int lz = 0; lz < CAVE_CELL; lz++) {
						double tz = (double)lz / (double)CAVE_CELL;
						double b0 = lerpd(a00, a01, tz);
						double b1 = lerpd(a10, a11, tz);
						for (int lx = 0; lx < CAVE_CELL; lx++) {
							double f = lerpd(b0, b1, (double)lx / (double)CAVE_CELL);
							if (f <= 0.0) {
								continue;
							}
							int col = (cz * CAVE_CELL + lz) * 16 + cx * CAVE_CELL + lx;
							if (y > limit[col]) {
								continue;
							}
							size_t idx = ((size_t)y << 8) | col;
							int cur = blocks[idx];
							if (cur != C.AIR && cur != C.BEDROCK && cur != C.WATER && cur != C.LAVA) {
								blocks[idx] = (uint16_t)(y <= C.cave_lava_y ? C.LAVA : C.AIR);
							}
						}
					}
				}
			}
		}
	}
}

// ---------------------------------------------------------------- ต้นไม้ / พืช

void Terrain::put(uint16_t *blocks, int x, int y, int z, int id, bool only_air) const {
	if (x < 0 || x > 15 || z < 0 || z > 15 || y < 0 || y >= C.world_height) {
		return;
	}
	size_t idx = ((size_t)y << 8) | (z << 4) | x;
	if (only_air && blocks[idx] != C.AIR) {
		return;
	}
	blocks[idx] = (uint16_t)id;
}

void Terrain::disc(uint16_t *blocks, int cx, int y, int cz, int r, int id, bool cut, int wx, int wz) const {
	for (int dz = -r; dz <= r; dz++) {
		for (int dx = -r; dx <= r; dx++) {
			if (cut && r >= 2 && std::abs(dx) == r && std::abs(dz) == r && hash01(wx + dx, y, wz + dz) < 0.6) {
				continue;
			}
			put(blocks, cx + dx, y, cz + dz, id);
		}
	}
}

void Terrain::tree_oak(uint16_t *blocks, int lx, int h, int lz, int wx, int wz, int log_id, int leaf_id, int th) const {
	disc(blocks, lx, h + th - 1, lz, 2, leaf_id, true, wx, wz);
	disc(blocks, lx, h + th, lz, 2, leaf_id, true, wx, wz);
	disc(blocks, lx, h + th + 1, lz, 1, leaf_id, false, wx, wz);
	put(blocks, lx, h + th + 2, lz, leaf_id);
	for (int i = 1; i <= th; i++) {
		put(blocks, lx, h + i, lz, log_id, false);
	}
}

int Terrain::forest_leaves(int wx, int wz) const {
	double a = autumn->get2((float)wx, (float)wz);
	if (a < 0.12) {
		return C.OAK_LEAVES;
	}
	double r = hash01(wx >> 3, 31, wz >> 3);
	if (r < 0.4) {
		return C.ORANGE_LEAVES;
	}
	return r < 0.75 ? C.RED_LEAVES : C.YELLOW_LEAVES;
}

void Terrain::tree_acacia(uint16_t *blocks, int lx, int h, int lz, int wx, int wz, int th) const {
	disc(blocks, lx, h + th, lz, 2, C.ACACIA_LEAVES, true, wx, wz);
	disc(blocks, lx, h + th + 1, lz, 1, C.ACACIA_LEAVES, false, wx, wz);
	for (int i = 1; i <= th; i++) {
		put(blocks, lx, h + i, lz, C.ACACIA_LOG, false);
	}
}

void Terrain::tree_spruce(uint16_t *blocks, int lx, int h, int lz, int th) const {
	for (int k = 0; k < th; k++) {
		int y = h + th + 1 - k;
		if (y < h + 3) {
			break;
		}
		disc(blocks, lx, y, lz, std::min(2, (k + 1) / 2), C.SPRUCE_LEAVES, false, 0, 0);
	}
	for (int i = 1; i <= th; i++) {
		put(blocks, lx, h + i, lz, C.SPRUCE_LOG, false);
	}
}

void Terrain::add_trees(uint16_t *blocks, int ox, int oz, const int *heights) {
	int sea = C.sea_level;
	for (int cz = 0; cz < 4; cz++) {
		for (int cx = 0; cx < 4; cx++) {
			int wx0 = ox + cx * 4;
			int wz0 = oz + cz * 4;
			double r1 = hash01(wx0, 11, wz0);
			int lx = 2 + cx * 3 + (int)(hash01(wx0, 12, wz0) * 3.0);
			int lz = 2 + cz * 3 + (int)(hash01(wx0, 13, wz0) * 3.0);
			int col = lz * 16 + lx;
			int h = heights[col];
			if (h <= sea + 1 || h >= sea + 80) {
				continue;
			}
			int wx = ox + lx;
			int wz = oz + lz;
			int ground = blocks[((size_t)h << 8) | col];
			if (ground == C.AIR || blocks[((size_t)(h + 1) << 8) | col] != C.AIR) {
				continue;
			}
			double rv = hash01(wx, 14, wz);
			switch (land_biome(wx, wz, h)) {
				case DESERT:
					if (ground == C.SAND && r1 < 0.1) {
						int n = 1 + (int)(rv * 3.0);
						for (int i = 0; i < n; i++) {
							put(blocks, lx, h + 1 + i, lz, C.CACTUS);
						}
					}
					break;
				case FOREST:
					if (r1 < 0.55 && ground == C.GRASS) {
						if (rv < 0.15) {
							tree_oak(blocks, lx, h, lz, wx, wz, C.BIRCH_LOG, C.BIRCH_LEAVES, 5 + (int)(rv * 10.0) % 2);
						} else {
							tree_oak(blocks, lx, h, lz, wx, wz, C.OAK_LOG, forest_leaves(wx, wz), 4 + (int)(rv * 7.0) % 2);
						}
					}
					break;
				case BIRCH_FOREST:
					if (r1 < 0.55 && ground == C.GRASS) {
						tree_oak(blocks, lx, h, lz, wx, wz, C.BIRCH_LOG, C.BIRCH_LEAVES, 5 + (int)(rv * 10.0) % 2);
					}
					break;
				case PLAINS:
					if (r1 < 0.025 && ground == C.GRASS) {
						tree_oak(blocks, lx, h, lz, wx, wz, C.OAK_LOG, C.OAK_LEAVES, 4 + (int)(rv * 7.0) % 2);
					}
					break;
				case SWAMP:
					if (r1 < 0.22) {
						tree_oak(blocks, lx, h, lz, wx, wz, C.OAK_LOG, C.OAK_LEAVES, 4);
					}
					break;
				case SAVANNA:
					if (r1 < 0.1) {
						tree_acacia(blocks, lx, h, lz, wx, wz, 4 + (int)(rv * 7.0) % 2);
					}
					break;
				case TAIGA:
					if (r1 < 0.45) {
						tree_spruce(blocks, lx, h, lz, 6 + (int)(rv * 10.0) % 3);
					}
					break;
				case SNOWY:
					if (r1 < 0.04) {
						tree_spruce(blocks, lx, h, lz, 6 + (int)(rv * 10.0) % 3);
					}
					break;
				default:
					break;
			}
		}
	}
}

int Terrain::pick_plant(double r, double grass, double flower) const {
	if (r < flower) {
		return r < flower * 0.5 ? C.DANDELION : C.POPPY;
	}
	if (r < flower + grass) {
		return C.TALL_GRASS;
	}
	return 0;
}

void Terrain::add_plants(uint16_t *blocks, int ox, int oz, const int *heights) {
	int sea = C.sea_level;
	for (int lz = 0; lz < 16; lz++) {
		for (int lx = 0; lx < 16; lx++) {
			int col = lz * 16 + lx;
			int h = heights[col];
			if (h <= sea + 1 || h >= sea + 80) {
				continue;
			}
			int wx = ox + lx;
			int wz = oz + lz;
			int ground = blocks[((size_t)h << 8) | col];
			size_t idx = ((size_t)(h + 1) << 8) | col;
			if (blocks[idx] != C.AIR) {
				continue;
			}
			double r = hash01(wx, 21, wz);
			int put_id = 0;
			switch (land_biome(wx, wz, h)) {
				case PLAINS:
					if (ground == C.GRASS) {
						put_id = pick_plant(r, 0.2, 0.025);
					}
					break;
				case FOREST:
				case BIRCH_FOREST:
					if (ground == C.GRASS) {
						put_id = pick_plant(r, 0.1, 0.012);
					}
					break;
				case SAVANNA:
					if (ground == C.DRY_GRASS) {
						put_id = r < 0.28 ? C.TALL_GRASS : 0;
					}
					break;
				case SWAMP:
					if (ground == C.SWAMP_GRASS) {
						put_id = r < 0.15 ? C.TALL_GRASS : 0;
					}
					break;
				case TAIGA:
					if (ground == C.COLD_GRASS) {
						put_id = r < 0.08 ? C.FERN : (r < 0.14 ? C.TALL_GRASS : 0);
					}
					break;
				case DESERT:
					if (ground == C.SAND && r < 0.008) {
						put_id = C.DEAD_BUSH;
					}
					break;
				default:
					break;
			}
			if (put_id != 0) {
				blocks[idx] = (uint16_t)put_id;
			}
		}
	}
}

} // namespace wb
