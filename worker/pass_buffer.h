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
// Worker-only pixel storage. No Cinema SDK objects or IPC layout in this type.
#pragma once
#include <cstddef>
#include <mutex>
#include <span>
#include <vector>

namespace cinecycles::worker
{
struct PassSnapshot
{
	std::size_t width = 0;
	std::size_t height = 0;
	std::size_t channels = 0;
	std::vector<float> pixels;
};

// Adapted from CCyclesPassOutput and CCyclesOutputDriver's tiled-copy branch.
// Linear float samples are copied unchanged; there is no display transform here.
class PassBuffer final
{
public:
	static constexpr std::size_t kMaxBytes = 256u * 1024u * 1024u;
	bool Reset(std::size_t width, std::size_t height, std::size_t channels);
	bool Update(std::size_t x, std::size_t y, std::size_t width, std::size_t height,
		std::span<const float> tile);
	[[nodiscard]] PassSnapshot Snapshot() const;

private:
	mutable std::mutex mutex_;
	PassSnapshot pass_;
};
}

