// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene_delta_wire.h"

// MaterialDesc v2: portable allowlist, no SDK/Cycles objects in IPC.
// Structure and absolute socket values have separate fields and generations.
namespace cinecycles::delta::material
{
constexpr unsigned kFeature = 1u << 14, kImageFeature = 1u << 17, kGraphField = 10, kVersion = 2;
constexpr unsigned kHeader = 24, kNode = 8, kLink = 16;
constexpr unsigned kMaxNodes = 64, kMaxLinks = 128, kMaxId = 255;
constexpr unsigned kSocketBase = 256, kSocketStride = 32, kValueHeader = 16;
enum NodeType : unsigned { Principled = 1, Diffuse, Emission, AddClosure, Color, Value, ImageTexture, RgbToBw };
enum ValueType : unsigned { Invalid = 0, Scalar = 1, Color3 = 2, Closure = 3, Utf8 = 4, Word = 5 };
inline unsigned Field(unsigned node, unsigned socket)
{
	return kSocketBase + node * kSocketStride + socket;
}
inline bool IsSocketField(unsigned field)
{
	return field >= Field(1, 1) && field <= Field(kMaxId, kSocketStride - 1) &&
			(field - kSocketBase) % kSocketStride != 0;
}
inline unsigned FieldNode(unsigned field) { return (field - kSocketBase) / kSocketStride; }
inline unsigned FieldSocket(unsigned field) { return (field - kSocketBase) % kSocketStride; }
inline unsigned ParameterCount(unsigned type)
{
	switch (type)
	{
		case Principled: return 9;
		case ImageTexture: return 5; // filename, colorspace, interpolation, extension, alpha mode
		case Diffuse: case Color: case Value: return 1;
		case Emission: return 2;
		default: return 0;
	}
}
inline unsigned ParameterType(unsigned type, unsigned socket)
{
	if (!socket || socket > ParameterCount(type)) return Invalid;
	if (type == ImageTexture) return socket == 1 ? Utf8 : Word;
	return (type == Principled && socket <= 2) || type == Diffuse || type == Color ||
			(type == Emission && socket == 1) ? Color3 : Scalar;
}
// Names are the exact UI socket names of the pinned Cycles version.
inline const char *ParameterName(unsigned type, unsigned socket)
{
	if (!ParameterType(type, socket)) return nullptr;
	if (type == Principled)
	{
		const char *names[] = { "Base Color", "Emission Color", "Roughness", "Metallic", "IOR",
			"Specular IOR Level", "Transmission Weight", "Alpha", "Emission Strength" };
		return names[socket - 1];
	}
	if (type == Color || type == Value) return "Value";
	return socket == 1 ? "Color" : "Strength";
}
inline unsigned InputType(unsigned type, unsigned socket)
{
	// Color/Value have stored parameters, not linkable input sockets.
	if (type == Color || type == Value || type == ImageTexture) return Invalid;
	if (type == RgbToBw) return socket == 1 ? Color3 : Invalid;
	if (type == AddClosure) return socket == 1 || socket == 2 ? Closure : Invalid;
	return ParameterType(type, socket);
}
inline const char *InputName(unsigned type, unsigned socket)
{
	return type == RgbToBw ? "Color" : (type == AddClosure ? (socket == 1 ? "Closure1" : "Closure2") : ParameterName(type, socket));
}
inline unsigned OutputType(unsigned type, unsigned output = 0)
{
	if (type == ImageTexture) return output == 0 ? Color3 : (output == 1 ? Scalar : Invalid);
	if (output) return Invalid;
	if (type == RgbToBw) return Scalar;
	return type == Color ? Color3 : (type == Value ? Scalar :
			(type >= Principled && type <= AddClosure ? Closure : Invalid));
}
inline const char *OutputName(unsigned type, unsigned output = 0)
{
	if (type == ImageTexture) return output == 1 ? "Alpha" : "Color";
	if (type == RgbToBw) return "Val";
	return type == Color ? "Color" : (type == Value ? "Value" :
			(type == Emission ? "Emission" : (type == AddClosure ? "Closure" : "BSDF")));
}
inline unsigned TypeOf(const unsigned char *p, unsigned id)
{
	for (unsigned i = 0; i < R32(p + 4); ++i)
		if (R32(p + kHeader + i * kNode) == id) return R32(p + kHeader + i * kNode + 4);
	return Invalid;
}
inline U64 StructureHash(const unsigned char *p, unsigned n)
{
	return Hash(p + kHeader, n - kHeader, Hash(p, 16));
}
inline bool HasImages(const unsigned char *p)
{
	for (unsigned i = 0; i < R32(p + 4); ++i)
		if (R32(p + kHeader + i * kNode + 4) == ImageTexture) return true;
	return false; // Only call after ValidGraph, or on an accepted graph.
}
inline bool ValidGraph(const unsigned char *p, unsigned n)
{
	if (!p || n < kHeader || R32(p) != kVersion) return false;
	const unsigned nodes = R32(p + 4), links = R32(p + 8), surface = R32(p + 12);
	if (!nodes || nodes > kMaxNodes || links > kMaxLinks || !surface || surface > kMaxId ||
			U64(kHeader) + U64(nodes) * kNode + U64(links) * kLink != n ||
			!R64(p + 16) || R64(p + 16) != StructureHash(p, n)) return false;
	unsigned previous = 0;
	for (unsigned i = 0; i < nodes; ++i)
	{
		const unsigned id = R32(p + kHeader + i * kNode), type = R32(p + kHeader + i * kNode + 4);
		if (id <= previous || id > kMaxId || !OutputType(type)) return false;
		previous = id;
	}
	if (OutputType(TypeOf(p, surface)) != Closure) return false;
	const unsigned firstLink = kHeader + nodes * kNode;
	unsigned previousTarget = 0;
	for (unsigned i = 0; i < links; ++i)
	{
		const auto *link = p + firstLink + i * kLink;
		const unsigned from = R32(link), to = R32(link + 8), socket = R32(link + 12);
		if (!from || !to || from > kMaxId || to > kMaxId || from == to ||
				!socket || socket >= kSocketStride) return false;
		const unsigned input = InputType(TypeOf(p, to), socket), target = Field(to, socket);
		const unsigned output = OutputType(TypeOf(p, from), R32(link + 4));
		const bool numeric = (input == Scalar || input == Color3) && (output == Scalar || output == Color3);
		if (!input || !output || (input != output && !numeric) || target <= previousTarget) return false;
		previousTarget = target; // Canonical order also rejects duplicate connected inputs.
	}
	bool done[kMaxId + 1]{}, reachable[kMaxId + 1]{};
	unsigned completed = 0;
	for (unsigned pass = 0; pass < nodes; ++pass)
	{
		bool progress = false;
		for (unsigned i = 0; i < nodes; ++i)
		{
			const unsigned id = R32(p + kHeader + i * kNode);
			if (done[id]) continue;
			bool ready = true;
			unsigned inputs = 0;
			for (unsigned j = 0; j < links; ++j)
			{
				const auto *link = p + firstLink + j * kLink;
				if (R32(link + 8) == id) { ++inputs; ready = ready && done[R32(link)]; }
			}
			if (TypeOf(p, id) == AddClosure && inputs != 2) return false;
			if (TypeOf(p, id) == RgbToBw && inputs != 1) return false;
			if (ready) { done[id] = true; ++completed; progress = true; }
		}
		if (!progress) break;
	}
	if (completed != nodes) return false;
	reachable[surface] = true;
	for (unsigned pass = 0; pass < nodes; ++pass)
		for (unsigned j = 0; j < links; ++j)
		{
			const auto *link = p + firstLink + j * kLink;
			if (reachable[R32(link + 8)]) reachable[R32(link)] = true;
		}
	for (unsigned i = 0; i < nodes; ++i)
		if (!reachable[R32(p + kHeader + i * kNode)]) return false;
	return true;
}
inline bool ValidValue(const unsigned char *p, unsigned n)
{
	if (!p || n < kValueHeader || !R64(p) || R32(p + 12)) return false;
	const unsigned type = R32(p + 8), size = type == Scalar ? 4 : (type == Color3 ? 12 : 0);
	if (type == Utf8)
	{
		if (n <= kValueHeader || n > kValueHeader + 32768 || p[n - 1]) return false;
		for (unsigned i = kValueHeader; i + 1 < n; ++i) if (!p[i]) return false;
		return true; // Decoder additionally checks UTF-8, including paths from untrusted IPC.
	}
	if (type == Word) return n == kValueHeader + 4;
	if (!size || n != kValueHeader + size) return false;
	for (unsigned i = kValueHeader; i < n; i += 4)
		if (!Finite(RF(p + i))) return false;
	return true;
}
inline bool ValidParameter(unsigned type, unsigned socket, const unsigned char *p, unsigned n, U64 structure)
{
	if (!ValidValue(p, n) || R64(p) != structure || R32(p + 8) != ParameterType(type, socket)) return false;
	if (type == ImageTexture)
	{
		if (socket == 1) return true;
		const unsigned v = R32(p + kValueHeader);
		return socket == 2 ? v <= 3 : v <= (socket == 5 ? 4u : 3u);
	}
	for (unsigned i = kValueHeader; i < n; i += 4)
	{
		const float f = RF(p + i);
		if (type == Value) continue; // Explicit numeric node can hold negative values.
		if (f < 0) return false;
		if (type == Principled)
		{
			if (socket == 5) { if (f < 1 || f > 100) return false; }
			else if (socket != 2 && socket != 9 && f > 1) return false;
		}
		if (type == Diffuse && f > 1) return false;
	}
	return true;
}
// Reuse the validated legacy material meaning. No new BSDF implementation.
// A caller provides 80 bytes; v1 Principled is 32, diffuse+emission+add is 80.
inline unsigned LegacyGraph(unsigned model, unsigned char *p)
{
	const unsigned nodes = model ? 1 : 3, links = model ? 0 : 2;
	const unsigned n = kHeader + nodes * kNode + links * kLink;
	memset(p, 0, n);
	W32(p, kVersion); W32(p + 4, nodes); W32(p + 8, links); W32(p + 12, model ? 1 : 3);
	W32(p + kHeader, 1); W32(p + kHeader + 4, model ? Principled : Diffuse);
	if (!model)
	{
		W32(p + kHeader + 8, 2); W32(p + kHeader + 12, Emission);
		W32(p + kHeader + 16, 3); W32(p + kHeader + 20, AddClosure);
		for (unsigned i = 0; i < 2; ++i)
		{
			auto *link = p + kHeader + 3 * kNode + i * kLink;
			W32(link, i + 1); W32(link + 8, 3); W32(link + 12, i + 1);
		}
	}
	W64(p + 16, StructureHash(p, n));
	return n;
}
// The old 52-byte record already has working-space color and combined emission.
inline unsigned LegacyParameter(const unsigned char *legacy, unsigned node, unsigned socket, unsigned char *p, U64 structure)
{
	const unsigned model = R32(legacy), type = model ? Principled : (node == 1 ? Diffuse : Emission);
	const unsigned valueType = ParameterType(type, socket), bytes = valueType == Color3 ? 12 : 4;
	W64(p, structure); W32(p + 8, valueType); W32(p + 12, 0);
	if ((model && socket == 9) || (!model && node == 2 && socket == 2)) WF(p + kValueHeader, 1);
	else
	{
		const unsigned offset = model ? (socket == 1 ? 4 : (socket == 2 ? 16 : 28 + (socket - 3) * 4)) : (node == 1 ? 4 : 16);
		memcpy(p + kValueHeader, legacy + offset, bytes);
	}
	return kValueHeader + bytes;
}
}
