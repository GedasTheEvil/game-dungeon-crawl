// The window icon (plan game-icon): Window::open sets media/textures/ui/icon.png, a square 128 px RGBA PNG with
// transparent corners (tools/textures/game_icon.py).
#include "../../external/doctest/doctest.h"
#include "../../src/core/paths.h"
#include "../../external/stb/stb_image.h"

TEST_CASE("the game icon is a 128 px RGBA PNG with transparent corners") {
	int width = 0;
	int height = 0;
	int channels = 0;
	stbi_set_flip_vertically_on_load_thread(0);
	unsigned char* pixels = stbi_load(MEDIA_DIR "textures/ui/icon.png", &width, &height, &channels, 4);
	REQUIRE(pixels != nullptr);
	CHECK(width == 128);
	CHECK(height == 128);
	CHECK(channels == 4);
	CHECK(pixels[3] == 0); // the top left corner, outside the rounded tile
	CHECK(pixels[(64 * width + 64) * 4 + 3] == 255); // the centre
	stbi_image_free(pixels);
}
