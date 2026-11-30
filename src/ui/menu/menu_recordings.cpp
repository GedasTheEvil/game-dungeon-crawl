#include "menu.h"
#include <string>
#include "../../game/playback.h"
#include "../../input/recording.h"
#include "menu_internal.h"

// Extras > Recordings (plan recording-playback): the played sessions' recordings (plan input-journal), newest first;
// Enter or a click plays one (src/game/playback.h).

namespace menu_internal {
namespace {
constexpr float ROWS_TOP = RECORDINGS_PANEL.y + RECORDINGS_PANEL.h - 4.f; // the header line's top
constexpr float HEADER_H = 4.f;
constexpr float DATE_X = 3.f; // the columns, from the row's left edge
constexpr float LENGTH_X = 36.f;
constexpr float END_X = 56.f;
constexpr float BUILD_X = 86.f;
} // namespace

Rect recordingRow(int row) {
	const float x = RECORDINGS_PANEL.x + 5.f;
	const float top = ROWS_TOP - HEADER_H - static_cast<float>(row) * RECORDING_ROW_STEP;
	return {x, top - RECORDING_ROW_H, RECORDINGS_PANEL.w - 10.f, RECORDING_ROW_H};
}
} // namespace menu_internal
using namespace menu_internal;

void MainMenu::DrawRecordings() {
	const float left = RECORDINGS_PANEL.x + 5.f;
	beginText();
	if (recordings.empty()) {
		textCentered(body, CENTRE, RECORDINGS_PANEL.cy(), "No recordings yet", LABEL);
		textCentered(
			small,
			CENTRE,
			RECORDINGS_PANEL.cy() - 5.f,
			"Options > Display > Record sessions records each session from the next start",
			LABEL_DIM
		);
		beginShapes();
		return;
	}
	const float headerY = ROWS_TOP - HEADER_H + 0.8f;
	text(small, left + DATE_X, headerY, "Date", LABEL_DIM);
	text(small, left + LENGTH_X, headerY, "Length", LABEL_DIM);
	text(small, left + END_X, headerY, "Ended on", LABEL_DIM);
	beginShapes();
	for (int row = 0; row < static_cast<int>(recordings.size()); row++) {
		const RecordingInfo& info = recordings[static_cast<size_t>(row)];
		const int target = RECORDING_BASE + row;
		const bool hovered = pointer.hovered == target;
		const Rect r = tile(recordingRow(row), TileStyle::Stone, hovered, pointer.Held(target));
		beginText();
		const Color c = hovered ? TEXT_HOVER : LABEL;
		textMiddle(body, r.x + DATE_X, r.cy(), info.date.c_str(), c);
		textMiddle(body, r.x + LENGTH_X, r.cy(), recordingLengthText(info).c_str(), info.endTick ? c : LABEL_DIM);
		textMiddle(body, r.x + END_X, r.cy(), recordingEndText(info).c_str(), c);
		textMiddle(small, r.x + BUILD_X, r.cy(), recordingBuildText(info, Recording::build()).c_str(), LABEL_DIM);
		beginShapes();
	}
}

void MainMenu::PlayRecording(int row) {
	if (row < 0 || row >= static_cast<int>(recordings.size()))
		return;
	if (Playback::active()) { // a recording that reached this screen does not start another one
		ShowToast("Already playing a recording");
		return;
	}
	std::string error;
	if (!Playback::start(recordings[static_cast<size_t>(row)].path, error))
		ShowToast(error);
}
