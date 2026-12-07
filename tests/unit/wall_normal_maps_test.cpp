// Wall normal maps (plan wall-normal-maps): `<wall>_n.png` beside a wall's texture, optional. The stone and sandstone
// walls have one, of their texture's size, flat on average (blue up); every map belongs to a wall style.
#include "../../external/doctest/doctest.h"
#include "../../src/core/paths.h"
#include "../../src/level/decor.h"
#include "../../external/stb/stb_image.h"
#include <filesystem>
#include <string>

namespace {
const std::string DIR = MEDIA_DIR "textures/dungeon/";

bool isWallStyle(const std::string& name) {
	for (const char* wall : WALL_STYLE_NAMES)
		if (name == wall)
			return true;
	return false;
}
} // namespace

TEST_CASE("wall normal maps: the stone and sandstone walls have one, of their texture's size, facing out") {
	for (const int style : {WALL_STONE, WALL_STONE_CRACKED, WALL_STONE_SAND, WALL_SANDSTONE, WALL_SANDSTONE_WORN}) {
		const std::string name = WALL_STYLE_NAMES[style];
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

TEST_CASE("wall normal maps: every map belongs to a wall style") {
	for (const auto& entry : std::filesystem::directory_iterator(DIR)) {
		const std::string file = entry.path().filename().string();
		if (!file.ends_with("_n.png"))
			continue;
		CAPTURE(file);
		CHECK(isWallStyle(file.substr(0, file.size() - 6)));
	}
}
