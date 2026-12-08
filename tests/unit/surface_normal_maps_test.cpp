// Surface normal maps (plans wall-normal-maps, surface-normal-maps): `<name>_n.png` beside a dungeon texture,
// optional in the game. Every wall, floor and ceiling has one (the rock face has its relief baked in), of its texture's
// size, flat on average (blue up); every map belongs to a surface.
#include "../../external/doctest/doctest.h"
#include "../../src/core/paths.h"
#include "../../src/level/decor.h"
#include "../../external/stb/stb_image.h"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>

namespace {
const std::string DIR = MEDIA_DIR "textures/dungeon/";

std::vector<std::string> surfaces() {
	std::vector<std::string> names(std::begin(WALL_STYLE_NAMES), std::end(WALL_STYLE_NAMES));
	names.insert(names.end(), std::begin(FLOOR_STYLE_NAMES), std::end(FLOOR_STYLE_NAMES));
	names.insert(names.end(), std::begin(CEILING_STYLE_NAMES), std::end(CEILING_STYLE_NAMES));
	return names;
}
} // namespace

TEST_CASE("surface normal maps: every surface has one, of its texture's size, facing out") {
	for (const std::string& name : surfaces()) {
		CAPTURE(name);
		int w = 0, h = 0, c = 0, nw = 0, nh = 0, nc = 0;
		REQUIRE(stbi_info((DIR + name + ".png").c_str(), &w, &h, &c) == 1);
		unsigned char* n = stbi_load((DIR + name + "_n.png").c_str(), &nw, &nh, &nc, 3);
		REQUIRE(n != nullptr);
		CHECK(nw == w);
		CHECK(nh == h);
		double r = 0, g = 0, b = 0;
		for (int i = 0; i < nw * nh; i++) {
			r += n[i * 3];
			g += n[i * 3 + 1];
			b += n[i * 3 + 2];
		}
		stbi_image_free(n);
		const double pixels = static_cast<double>(nw) * nh;
		CHECK(r / pixels == doctest::Approx(127.5).epsilon(0.03)); // tilts both ways, the wall faces out
		CHECK(g / pixels == doctest::Approx(127.5).epsilon(0.03));
		CHECK(b / pixels > 200.0);
	}
}

TEST_CASE("surface normal maps: every map belongs to a surface") {
	const std::vector<std::string> names = surfaces();
	for (const auto& entry : std::filesystem::directory_iterator(DIR)) {
		const std::string file = entry.path().filename().string();
		if (!file.ends_with("_n.png"))
			continue;
		CAPTURE(file);
		CHECK(std::ranges::find(names, file.substr(0, file.size() - 6)) != names.end());
	}
}

// Plan decal-normal-maps: the decal atlas's own relief, decals_n.png, in the atlas's layout. The painted Duat scenes
// are flat (the wall's relief alone shows through the paint), the cracks and the carved glyphs are not.
TEST_CASE("decal normal map: the atlas's size, flat paint, relief in the cracks and carvings") {
	const std::string dir = MEDIA_DIR "textures/decorations/";
	int w = 0, h = 0, c = 0, nw = 0, nh = 0, nc = 0;
	REQUIRE(stbi_info((dir + "decals.png").c_str(), &w, &h, &c) == 1);
	unsigned char* n = stbi_load((dir + "decals_n.png").c_str(), &nw, &nh, &nc, 3);
	REQUIRE(n != nullptr);
	CHECK(nw == w);
	CHECK(nh == h);
	const int cell = nw / DECAL_ATLAS_GRID;
	// The pixels of decal d whose normal leans more than a little.
	auto tilted = [&](int d) {
		int count = 0;
		for (int y = 0; y < cell; y++)
			for (int x = 0; x < cell; x++) {
				const unsigned char* p = n + (((d / DECAL_ATLAS_GRID) * cell + y) * nw + (d % DECAL_ATLAS_GRID) * cell +
											  x) *
												 3;
				count += std::abs(p[0] - 128) > 12 || std::abs(p[1] - 128) > 12 ? 1 : 0;
			}
		return count;
	};
	for (int d = DECAL_SCENE_FIRST; d < DECAL_COUNT; d++) {
		CAPTURE(DECAL_DEFS[d].name);
		CHECK(tilted(d) == 0);
	}
	for (const int d : {0, 1, 2, DECAL_CARTOUCHE}) { // the cracks, the cartouche
		CAPTURE(DECAL_DEFS[d].name);
		CHECK(tilted(d) > 200);
	}
	stbi_image_free(n);
}

// Plan floor-ceiling-decals: the floor and ceiling decal atlas and its relief, of the same size, FLAT_DECAL_ATLAS_GRID
// cells a side with room for every decal.
TEST_CASE("floor decal atlas: its normal map of its size, a cell for every decal") {
	const std::string dir = MEDIA_DIR "textures/decorations/";
	int w = 0, h = 0, c = 0, nw = 0, nh = 0, nc = 0;
	REQUIRE(stbi_info((dir + "floor_decals.png").c_str(), &w, &h, &c) == 1);
	REQUIRE(stbi_info((dir + "floor_decals_n.png").c_str(), &nw, &nh, &nc) == 1);
	CHECK(c == 4);
	CHECK(nw == w);
	CHECK(nh == h);
	CHECK(w == h);
	CHECK(FLAT_DECAL_COUNT <= FLAT_DECAL_ATLAS_GRID * FLAT_DECAL_ATLAS_GRID);
}
