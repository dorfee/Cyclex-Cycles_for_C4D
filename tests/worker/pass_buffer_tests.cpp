// SPDX-License-Identifier: GPL-3.0-or-later
#include "worker/pass_buffer.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <limits>
#include <thread>
#include <vector>

namespace
{
int checks = 0;
int failures = 0;
#define CHECK(expression) do { ++checks; if (!(expression)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #expression); } } while (false)
}

int main()
{
	using cinecycles::worker::PassBuffer;
	PassBuffer buffer;
	const std::array<float, 2> tile{2.0f, 3.0f};
	CHECK(!buffer.Update(0, 0, 1, 2, tile));
	CHECK(buffer.Reset(3, 2, 1));
	CHECK(buffer.Snapshot().pixels == std::vector<float>(6, 0.0f));
	CHECK(buffer.Update(1, 0, 1, 2, tile));
	CHECK(buffer.Snapshot().pixels == std::vector<float>({0, 2, 0, 0, 3, 0}));
	const auto saved = buffer.Snapshot();
	CHECK(!buffer.Update(3, 0, 1, 2, tile));
	CHECK(!buffer.Update(0, 2, 1, 2, tile));
	CHECK(!buffer.Update(0, 0, 2, 2, tile));
	CHECK(!buffer.Update(0, 0, 0, 2, {}));
	CHECK(!buffer.Update(std::numeric_limits<std::size_t>::max(), 0, 1, 2, tile));
	CHECK(!buffer.Reset(0, 2, 1));
	CHECK(!buffer.Reset(3, 0, 1));
	CHECK(!buffer.Reset(3, 2, 0));
	CHECK(!buffer.Reset(3, 2, 17));
	CHECK(!buffer.Reset(std::numeric_limits<std::size_t>::max(), 2, 4));
	CHECK(!buffer.Reset(PassBuffer::kMaxBytes / sizeof(float), 2, 1));
	CHECK(buffer.Snapshot().pixels == saved.pixels);
	CHECK(buffer.Reset(2, 2, 4));
	const std::array<float, 8> rgba{-1, 2, 5, 0.5f, 7, 8, 9, 1};
	CHECK(buffer.Update(1, 0, 1, 2, rgba));
	CHECK(buffer.Snapshot().pixels == std::vector<float>({0, 0, 0, 0, -1, 2, 5, 0.5f, 0, 0, 0, 0, 7, 8, 9, 1}));
	// The snapshot owns its pixels, surviving a reset of the live frame.
	CHECK(saved.width == 3 && saved.height == 2 && saved.channels == 1);
	CHECK(saved.pixels == std::vector<float>({0, 2, 0, 0, 3, 0}));
	CHECK(buffer.Reset(3, 2, 1));
	// Readers must never see a partly copied frame while callbacks publish tiles.
	std::thread writer([&buffer] {
		for (int index = 1; index <= 1000; ++index)
		{
			const std::vector<float> frame(6, static_cast<float>(index));
			(void)buffer.Update(0, 0, 3, 2, frame);
		}
	});
	for (int index = 0; index < 1000; ++index)
	{
		const auto snapshot = buffer.Snapshot();
		CHECK(snapshot.pixels.size() == 6);
		CHECK(std::all_of(snapshot.pixels.begin(), snapshot.pixels.end(),
			[&snapshot](float value) { return value == snapshot.pixels.front(); }));
	}
	writer.join();
	CHECK(buffer.Snapshot().pixels == std::vector<float>(6, 1000.0f));
	std::printf("Pass buffer: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
