// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene_delta_wire.h"

namespace cinecycles::delta::binding
{
// Bit 16 was binding v1: old/new pairs reject one another before scene data.
constexpr unsigned kFeature = 1u << 18, kVersion = 3;
// v3: word 20 of a record is the axis space (0 object, 1 world): a world axis is one projection spread
// over every placement of a shared mesh. Same v2 layout otherwise; paired workers now consume its Flat axis and accept signed
// scene-linear RGB just as the pinned Cycles shader kernel does.
constexpr unsigned kNativeShadingFeature = 1u << 26;
constexpr unsigned kMapField = 4, kMetaField = 5, kMapHeader = 24, kMetaHeader = 8;
constexpr unsigned kSlot = 16, kRecord = 152, kMaxSlots = 4096, kNoUv = 0xffffffffu;
// Appended absolute Offset U/V, Tiles U/V. Length is the same native scale.
constexpr unsigned kUvTransformOffset = 136;
enum Status : unsigned { MissingUv = 1, ProjectionPending = 2, ParametersPending = 4, UnresolvedUv = 8, UnresolvedAxis = 16 };
inline const unsigned char *Slot(const unsigned char *map, unsigned slot)
{
	return map + kMapHeader + slot * kSlot;
}
inline unsigned TriangleSlot(const unsigned char *map, unsigned triangle)
{
	return R32(map + kMapHeader + R32(map + 16) * kSlot + triangle * 4);
}
inline const unsigned char *Record(const unsigned char *meta, unsigned slot)
{
	return meta + kMetaHeader + slot * kRecord;
}
inline bool ValidMap(const unsigned char *p, unsigned n)
{
	if (!p || n < kMapHeader || R32(p) != kVersion || !R32(p + 4) || R32(p + 20)) return false;
	const unsigned slots = R32(p + 16), faces = R32(p + 4);
	if (!slots || slots > kMaxSlots || U64(kMapHeader) + U64(slots) * kSlot + U64(faces) * 4 != n) return false;
	U64 seen[kMaxSlots * 2]{};
	for (unsigned s = 0; s < slots; ++s)
	{
		const U64 id = R64(Slot(p, s));
		if (!id || !R64(Slot(p, s) + 8)) return false;
		unsigned bucket = unsigned((id ^ (id >> 32)) * 2654435761u) & (kMaxSlots * 2 - 1);
		while (seen[bucket] && seen[bucket] != id) bucket = (bucket + 1) & (kMaxSlots * 2 - 1);
		if (seen[bucket]) return false;
		seen[bucket] = id;
	}
	for (unsigned face = 0; face < faces; ++face) if (TriangleSlot(p, face) >= slots) return false;
	return true;
}
inline bool ValidMeta(const unsigned char *p, unsigned n)
{
	if (!p || n < kMetaHeader || R32(p) != kVersion || !R32(p + 4) || R32(p + 4) > kMaxSlots ||
			U64(kMetaHeader) + U64(R32(p + 4)) * kRecord != n) return false;
	for (unsigned s = 0; s < R32(p + 4); ++s)
	{
		const auto *r = Record(p, s);
		const unsigned uv = R32(r + 8), projection = R32(r + 12), flags = R32(r + 16);
		if (!R64(r) || (flags & ~31u) || R32(r + 20) > 1 || projection > 65535 ||
				(uv >= kMaxUvMaps && uv != kNoUv) ||
				(uv == kNoUv) != bool(flags & (MissingUv | UnresolvedUv)) ||
				(projection != 6) != bool(flags & ProjectionPending)) return false;
		for (unsigned offset = 24; offset < kRecord; offset += 4)
			if (!Finite(RF(r + offset))) return false;
		if (!(RF(r + 132) > 0)) return false; // Native C4D lengths -> Cycles units.
		const auto *uvTransform = r + kUvTransformOffset;
		const float tilesU = RF(uvTransform + 8), tilesV = RF(uvTransform + 12);
		// Signed values are supported; zero/non-finite/overflow is invalid.
		if (tilesU == 0 || tilesV == 0 || !Finite(-RF(uvTransform) * tilesU) ||
				!Finite(-RF(uvTransform + 4) * tilesV)) return false;
	}
	return true;
}
inline bool Compatible(const unsigned char *map, const unsigned char *meta)
{
	if (R32(map + 16) != R32(meta + 4)) return false;
	for (unsigned s = 0; s < R32(meta + 4); ++s)
		if (R64(Slot(map, s)) != R64(Record(meta, s))) return false;
	return true;
}
inline bool HasUv(const unsigned char *uv, unsigned ordinal)
{
	unsigned cursor = kUvHeader;
	for (unsigned m = 0; m < R32(uv + 16); ++m)
	{
		if (R32(uv + cursor) == ordinal) return true;
		cursor += 8 + R32(uv + cursor + 4) + R32(uv + 4) * 24;
	}
	return false;
}
}
