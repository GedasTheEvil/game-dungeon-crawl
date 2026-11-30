// Plan recording-playback: the playback's speed steps and the updates each real tick runs, and what Extras >
// Recordings shows of a recording (its head and its checks).
#include "../../external/doctest/doctest.h"
#include "../../src/level/files/recording_info.h"
#include "../../src/level/input/playback_speed.h"
#include <sstream>
#include <string>

namespace {
// The updates of ticks real ticks at the speed.
int updatesOver(PlaybackSpeed& speed, int ticks) {
	int sum = 0;
	for (int i = 0; i < ticks; i++)
		sum += speed.UpdatesDue();
	return sum;
}
} // namespace

TEST_CASE("playback speed: 1x at first, steps held at 0.5x and 5x") {
	PlaybackSpeed speed;
	CHECK(std::string(speed.Label()) == "1x");
	speed.Step(-1);
	CHECK(std::string(speed.Label()) == "0.5x");
	speed.Step(-1);
	CHECK(std::string(speed.Label()) == "0.5x");
	for (int i = 0; i < 10; i++)
		speed.Step(1);
	CHECK(std::string(speed.Label()) == "5x");
	CHECK(speed.Fast());
}

TEST_CASE("playback speed: the updates per real tick follow the speed, none while paused") {
	PlaybackSpeed speed;
	CHECK(updatesOver(speed, 10) == 10);
	speed.Step(-1); // 0.5x: one every second tick
	CHECK(updatesOver(speed, 10) == 5);
	speed.Step(1);
	speed.Step(1); // 1.5x: one and two in turn
	CHECK(speed.UpdatesDue() + speed.UpdatesDue() == 3);
	CHECK(updatesOver(speed, 10) == 15);
	speed.Step(1);
	speed.Step(1);
	speed.Step(1); // 5x
	CHECK(updatesOver(speed, 10) == 50);
	speed.TogglePause();
	CHECK(updatesOver(speed, 10) == 0);
	CHECK(speed.Lead(10) == 0);
	speed.TogglePause();
	CHECK(speed.Lead(10) == 50);
}

TEST_CASE("recording info: the build, the length and how it ended") {
	std::istringstream in(
		"# A played session's recording (plan input-journal), 2026-11-30_09-27-05.\n"
		"resolution 1920 1008\n"
		"recording 1.8.0-7-gabc 12345\n"
		"start 42\n"
		"wait 625\n"
		"input key 100 down\n"
		"# check at tick 625\n"
		"expect level == 3\n"
		"expect alive == 1\n"
		"wait 3125\n"
		"# the end at tick 3750\n"
		"expect level == 4\n"
		"expect x == 12.5000\n"
		"expect alive == 0\n"
		"input mouse 0 down 10 10\n"
	);
	const RecordingInfo info = readRecordingInfo(in);
	CHECK(info.build == "1.8.0-7-gabc");
	REQUIRE(info.endTick.has_value());
	CHECK(*info.endTick == 3750);
	CHECK(info.level == 4);
	CHECK_FALSE(info.alive);
	CHECK(recordingLengthText(info) == "1:00");
	CHECK(recordingEndText(info) == "Level 4, dead");
	CHECK(recordingBuildText(info, "1.8.0-7-gabc").empty());
	CHECK(recordingBuildText(info, "1.9.0") == "other build: may drift");
}

TEST_CASE("recording info: cut short by a crash, still on the menu") {
	std::istringstream in("resolution 640 360\nrecording b 0\nstart 1\nwait 30\ninput key 13 down\n");
	const RecordingInfo info = readRecordingInfo(in);
	CHECK_FALSE(info.endTick.has_value());
	CHECK(recordingLengthText(info) == "cut short");
	CHECK(recordingEndText(info) == "Main menu");
}

TEST_CASE("recording info: the date of the name, the play time") {
	CHECK(recordingDate("2026-11-30_09-27-05") == "2026-11-30 09:27");
	CHECK(recordingDate("session") == "session");
	CHECK(playTimeText(0) == "0:00");
	CHECK(playTimeText(625) == "0:10");
	CHECK(playTimeText(225000) == "1:00:00");
}
