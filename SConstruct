#!/usr/bin/env python
env = SConscript("godot-cpp/SConstruct")

env.Append(CPPPATH=["."])
sources = ["register_types.cpp", "wb_native.cpp", "native_chunk_mesher.cpp", "mesher_core.cpp", "wb_noise.cpp", "terrain_core.cpp", "native_terrain.cpp"]

suffix = env["suffix"].replace(".dev", "").replace(".universal", "")
target = "bin/libworldblocks{}{}".format(suffix, env["SHLIBSUFFIX"])
library = env.SharedLibrary(target=target, source=sources)
Default(library)
