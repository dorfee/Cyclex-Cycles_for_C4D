/**
Copyright 2014-2017 Robert McNeel and Associates

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
**/

// Modified for Cinecycles: bounded storage, validated tiles, RAII and snapshots.
#include "pass_buffer.h"
#include <cstring>
#include <new>
#include <utility>

namespace cinecycles::worker
{
bool PassBuffer::Reset(std::size_t width, std::size_t height, std::size_t channels)
{
	// Bound the products before multiplication and keep an existing frame on failure.
	constexpr auto maxElements = kMaxBytes / sizeof(float);
	if (!width || !height || !channels || channels > 16 ||
		width > maxElements / channels || height > maxElements / (width * channels))
		return false;
	PassSnapshot replacement;
	replacement.width = width;
	replacement.height = height;
	replacement.channels = channels;
	try
	{
		replacement.pixels.resize(width * height * channels, 0.0f);
	}
	catch (const std::bad_alloc&)
	{
		return false;
	}
	const std::lock_guard lock(mutex_);
	pass_ = std::move(replacement);
	return true;
}

bool PassBuffer::Update(std::size_t x, std::size_t y, std::size_t width, std::size_t height,
	std::span<const float> tile)
{
	const std::lock_guard lock(mutex_);
	if (!width || !height || !pass_.channels || x > pass_.width || y > pass_.height ||
		width > pass_.width - x || height > pass_.height - y ||
		tile.size() != width * height * pass_.channels)
		return false;

	// CCSycles ccsession.cpp: tile_stride, full_stride, offset and per-row memcpy.
	// Use size_t, validated extents, a writable destination and an RAII lock.
	const auto pixel_stride = pass_.channels;
	const auto tile_stride = width * pixel_stride;
	const auto full_stride = pass_.width * pixel_stride;
	const float* tile_buffer = tile.data();
	float* full_buffer = pass_.pixels.data() + y * full_stride + x * pixel_stride;
	for (std::size_t row = 0; row < height; ++row)
	{
		std::memcpy(full_buffer + row * full_stride,
			tile_buffer + row * tile_stride, tile_stride * sizeof(float));
	}
	return true;
}

PassSnapshot PassBuffer::Snapshot() const
{
	const std::lock_guard lock(mutex_);
	return pass_;
}
}

