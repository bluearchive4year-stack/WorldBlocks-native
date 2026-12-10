#pragma once
#include <memory>

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>

namespace wb {
class Terrain;
}

// ตัวห่อ Godot ของ wb::Terrain — แทน TerrainGenerator.generate() (โลกบนล้วน: ไม่มีนรก/สวรรค์)
// สร้างต่อ 1 thread (เหมือน TerrainGenerator เดิม)
class NativeTerrain : public godot::RefCounted {
	GDCLASS(NativeTerrain, godot::RefCounted)

protected:
	static void _bind_methods();

public:
	NativeTerrain();
	~NativeTerrain();
	// cfg: ค่า WorldConfig + id ของ Blocks (ดู _init_native_terrain ใน world.gd)
	void setup(int64_t seed, const godot::Dictionary &cfg);
	// คืน {"blocks": PackedByteArray (ตัดอากาศบนแล้ว), "max_y": int}
	godot::Dictionary generate(int cx, int cz);
	int surface_height(int wx, int wz) const;
	int block_bytes() const { return 2; }

private:
	std::unique_ptr<wb::Terrain> _t;
};
