// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "platform/primitives.h"
#include <string.h>
#include <stdlib.h> // qsort keeps the shared mailbox free of STL/SDK dependencies.
#include "../shared/scene_delta_wire.h"
#include "../shared/gpu_backend.h"
#include "../shared/material_graph_wire.h"
#include "../shared/scene_limits.h"

// Original IPC glue. Immutable refcounted byte values, no SDK objects. C4D only
// publishes fields; the transport computes differences against actual ACKs.
namespace cinecycles::delta
{
struct Blob
{
	volatile platform::Atomic32 refs;
	unsigned size;
	unsigned char data[1];
	static Blob *Make(const void *source, unsigned n)
	{
		auto *b = static_cast<Blob *>(platform::Allocate(sizeof(Blob) + n));
		if (b)
		{
			b->refs = 1;
			b->size = n;
			if (n)
				memcpy(b->data, source, n);
		}
		return b;
	}
	static void Keep(Blob *b)
	{
		if (b)
			platform::Increment(&b->refs);
	}
	static void Drop(Blob *b)
	{
		if (b && platform::Decrement(&b->refs) == 0)
			platform::Deallocate(b);
	}
	static bool Equal(const Blob *a, const Blob *b)
	{
		return a == b || (a && b && a->size == b->size && !memcmp(a->data, b->data, a->size));
	}
};
struct Field
{
	Key key;
	const unsigned char *data;
	unsigned size;
};
struct Quality
{
	unsigned width = 640, height = 360, samples = 32, device = 0, edge = 192, interactiveSamples = 4;
	unsigned fullResolutionDuringInput = 0;
	unsigned automaticEdge = 0; // Choose the navigation size from the measured frame time; edge is not used.
};
struct Buffer
{
	unsigned char *data = nullptr;
	unsigned size = 0, capacity = 0;
	bool overflow = false; // Add refused: scene_limits::kMaxSnapshotBytes reached.
	~Buffer()
	{
		if (data)
			platform::Deallocate(data);
	}
	bool Add(const void *p, unsigned n)
	{
		if (n > scene_limits::kMaxSnapshotBytes - size)
		{
			overflow = true;
			return false;
		}
		if (size + n > capacity)
		{
			unsigned next = capacity ? capacity : 256;
			while (next < size + n)
				next = next > scene_limits::kMaxSnapshotBytes / 2 ? scene_limits::kMaxSnapshotBytes : next * 2;
			void *replacement =
				data ? platform::Reallocate(data, next) : platform::Allocate(next);
			if (!replacement)
				return false;
			data = static_cast<unsigned char *>(replacement);
			capacity = next;
		}
		if (n)
			memcpy(data + size, p, n);
		size += n;
		return true;
	}
	bool Word(unsigned x)
	{
		unsigned char b[4];
		W32(b, x);
		return Add(b, 4);
	}
};
inline bool
MeshPatch(const Blob *from, const Blob *to, Buffer& out)
{
	unsigned points = 0, faces = 0, oldPoints = 0, oldFaces = 0;
	if (!from || !to || !MeshLayout(from->data, from->size, oldPoints, oldFaces) ||
			!MeshLayout(to->data, to->size, points, faces) || points != oldPoints || faces != oldFaces ||
			R64(from->data + 8) != R64(to->data + 8))
		return false;
	unsigned char header[24]{};
	W64(header, R64(to->data + 8));
	W32(header + 8, points);
	W32(header + 12, faces);
	if (!out.Add(header, 24))
		return false;
	unsigned ranges = 0;
	for (unsigned array = 0; array < 2; ++array)
	{
		const unsigned count = array ? faces : points, stride = array ? 48 : 12,
									 offset = array ? 16 + points * 12 + faces * 12 : 16;
		for (unsigned i = 0; i < count;)
		{
			if (!memcmp(from->data + offset + i * stride, to->data + offset + i * stride, stride))
			{
				++i;
				continue;
			}
			const unsigned start = i++;
			while (i < count && memcmp(from->data + offset + i * stride, to->data + offset + i * stride, stride))
				++i;
			if (!out.Word(array) || !out.Word(start) || !out.Word(i - start) ||
					!out.Add(to->data + offset + start * stride, (i - start) * stride))
				return false;
			++ranges;
		}
	}
	W32(out.data + 16, ranges);
	return true;
}

class Mailbox
{
	using Clock = U64 (*)();
	static U64 SystemNow()
	{
		return platform::NowMilliseconds();
	}
	Clock _now = SystemNow;
	struct Slot
	{
		Key key;
		Blob *value;
		Blob *ack;
		unsigned next; // Dirty list: slot index + 1, 0 ends the list.
		bool listed;
	};
	struct Sent
	{
		Key key;
		Blob *value;
		Blob *ack;
		Blob *retired = nullptr; // Release old ACK refs outside _lock, even after a tombstone.
	};
	platform::RwLock _lock;
	Slot *_slots = nullptr;
	unsigned _capacity = 0;
	volatile platform::Atomic32 _count = 0;
	// Every slot whose value may differ from its ACK is listed, so a send does not scan the whole table.
	// Publish adds under _lock; only Next() removes, when nothing is in flight and value equals ACK.
	unsigned _dirtyHead = 0;
	volatile platform::Atomic32 _listed = 0;
	void List(Slot *slot) // Caller holds _lock exclusively.
	{
		if (slot->listed)
			return;
		slot->listed = true;
		slot->next = _dirtyHead;
		_dirtyHead = unsigned(slot - _slots) + 1;
		platform::Exchange(&_listed, _listed + 1);
	}
	Sent *_sent = nullptr;
	unsigned _sentCount = 0;
	Blob *_packet = nullptr;
	Blob *_reference = nullptr;
	U64 _referenceGeneration = 0;
	volatile platform::Atomic32 _validation = 0;
	bool _validating = false;
	platform::Waiter _event;
	// Once the revision in flight has delivered a frame, the next one only waits for a clock tick.
	// Before that first frame it is never replaced (750 ms, or 3 s cold), so navigation cannot starve it.
	static constexpr unsigned kMinSendMs = 10;
	// Full quality starts after this pause. A held button usually means that the drag continues, and
	// restarting out of a full-resolution frame is what makes a drag hesitate. The longer delay is
	// bounded, so a stale held state cannot keep the preview in interactive quality.
	volatile platform::Atomic32 _held = 0;
	U64 SettleMs() const
	{
		return platform::Load(&_held) ? 1500 : 300;
	}
	Quality _quality;
	volatile platform::Atomic64 _generation = 0, _qualityGeneration = 0, _lastInput = 0;
	volatile platform::Atomic64 _publishedAck = 0;
	volatile platform::Atomic64 _ackGeneration = 0;
	U64 _seenGeneration = 0, _seenQuality = 0, _sentGeneration = 0, _sentQuality = 0;
	U64 _epoch = 0, _scene = 0, _render = 0, _sentScene = 0, _lastSend = 0;
	bool _load = true, _awaitAck = false, _interactive = true, _currentCold = true;
	// Chunked load: this revision carried only part of the dirty slots (packet budget).
	// The rest stays un-ACKed and is sent next without waiting for a new generation.
	bool _deferred = false;
	unsigned _samples = 0;
	// Automatic navigation size (transport thread only). Measured from the worker ACK to the first frame of
	// a camera-only revision, so scene transfer and BVH time do not lower the resolution.
	static constexpr unsigned kTargetUs = 30000, kEdgeStep = 64, kMinEdge = 128, kMaxEdge = 1280;
	unsigned _autoEdge = 384, _sentEdge = 0;
	bool _measure = false;
	U64 _ackUs = 0;
	// Host display cost of the last interactive frame (colour transform), ns per pixel. The frame is
	// on screen only after it, so it counts against the same target: a fast GPU must not grow the
	// edge into frames the host cannot present in time.
	volatile platform::Atomic64 _displayNsPerPixel = 0;
	void MeasureNavigation()
	{
		if (!_measure || _samples || !_ackUs)
			return;
		_measure = false;
		const U64 display = U64(platform::Load64(&_displayNsPerPixel)) * _lastWidth * _lastHeight / 1000;
		const U64 elapsed = platform::NowMicroseconds() - _ackUs + display;
		// The dead zone keeps the size stable; one step changes the edge by at most a third.
		if (elapsed > kTargetUs * 3 / 2)
			_autoEdge = _sentEdge * 3 / 4;
		else if (elapsed < kTargetUs * 3 / 5)
			_autoEdge = _sentEdge * 5 / 4 + kEdgeStep / 2;
		else
			return;
		_autoEdge = _autoEdge / kEdgeStep * kEdgeStep;
		if (_autoEdge < kMinEdge) _autoEdge = kMinEdge;
		if (_autoEdge > kMaxEdge) _autoEdge = kMaxEdge;
	}
	unsigned _lastDevice = 0, _lastWidth = 0, _lastHeight = 0, _lastSamples = 0;
	volatile platform::Atomic32 _failed = 0;
	Slot *Find(Key key) const
	{
		if (!_slots)
			return nullptr;
		unsigned index =
			unsigned((key.id * 11400714819323198485ull) ^ (U64(key.kind) << 19) ^ key.field) & (_capacity - 1);
		for (unsigned i = 0; i < _capacity; ++i, index = (index + 1) & (_capacity - 1))
			if (!_slots[index].key.id || _slots[index].key == key)
				return &_slots[index];
		return nullptr;
	}
	bool ActiveMaterialSocket(const Slot& slot) const // Caller holds _lock.
	{
		if (slot.key.kind != Material || !material::IsSocketField(slot.key.field)) return true;
		const Slot *presence = Find({ slot.key.id, Material, 0 });
		const Slot *graph = Find({ slot.key.id, Material, material::kGraphField });
		if (!presence || !presence->value || presence->value->size != 4 || !R32(presence->value->data) ||
				!graph || !graph->value || graph->value->size < material::kHeader) return false;
		const unsigned type = material::TypeOf(graph->value->data, material::FieldNode(slot.key.field));
		return material::ValidParameter(type, material::FieldSocket(slot.key.field), slot.value->data,
				slot.value->size, R64(graph->value->data + 16));
	}
	// Large scenes load in several revisions. Scene-wide entities (camera, settings,
	// materials, lights, world) always go first; geometry follows as whole units
	// (Object+Mesh fields of one id, or one Particle/Curves/Volumes entity), so every revision
	// is a valid scene for SceneModel::Validate: an object is only checked once its
	// presence field arrives together with its mesh. Units that do not fit stay
	// un-ACKed in their slots and are sent by the next revision (_deferred).
	static constexpr U64 kChunkBytes = 256ull * 1024 * 1024;
	static unsigned UnitClass(unsigned kind)
	{
		return kind == Object || kind == Mesh ? 1u : (kind == Particle ? 2u : (kind == Curves ? 3u : (kind == Volumes ? 4u : 0u)));
	}
	void LimitToChunk() // Transport thread, outside _lock; _sent entries own their refs.
	{
		_deferred = false;
		U64 total = 0;
		for (unsigned i = 0; i < _sentCount; ++i) total += U64(_sent[i].value->size) + kOperation;
		if (total <= kChunkBytes) return;
		qsort(_sent, _sentCount, sizeof(Sent), [](const void *left, const void *right) -> int
		{
			const Sent& a = *static_cast<const Sent *>(left);
			const Sent& b = *static_cast<const Sent *>(right);
			const unsigned ca = UnitClass(a.key.kind), cb = UnitClass(b.key.kind);
			if (ca != cb) return ca < cb ? -1 : 1;
			if (a.key.id != b.key.id) return a.key.id < b.key.id ? -1 : 1;
			if (a.key.kind != b.key.kind) return a.key.kind < b.key.kind ? -1 : 1;
			return a.key.field == b.key.field ? 0 : (a.key.field < b.key.field ? -1 : 1);
		});
		U64 used = 0;
		unsigned keep = 0, i = 0;
		bool geometry = false;
		while (i < _sentCount)
		{
			const unsigned unit = UnitClass(_sent[i].key.kind);
			unsigned end = i + 1;
			U64 bytes = U64(_sent[i].value->size) + kOperation;
			while (unit && end < _sentCount && UnitClass(_sent[end].key.kind) == unit && _sent[end].key.id == _sent[i].key.id)
			{
				bytes += U64(_sent[end].value->size) + kOperation;
				++end;
			}
			// Scene-wide fields are never deferred; at least one geometry unit per
			// revision so a single huge object still progresses (packet limit applies).
			if (unit && geometry && used + bytes > kChunkBytes) break;
			geometry = geometry || unit != 0;
			used += bytes;
			for (unsigned j = i; j < end; ++j) _sent[keep++] = _sent[j];
			i = end;
		}
		if (i == _sentCount) return;
		for (unsigned j = i; j < _sentCount; ++j)
		{
			Blob::Drop(_sent[j].value);
			Blob::Drop(_sent[j].ack);
			_sent[j] = Sent{};
		}
		_sentCount = keep;
		_deferred = true;
	}
	bool InactiveMesh(U64 id) const // Caller holds _lock.
	{
		const Slot *presence = Find({ id, Object, 0 });
		return presence && presence->key.id && presence->value && presence->value->size == 4 &&
				!R32(presence->value->data);
	}
    bool InactiveParticle(U64 id,unsigned kind=Particle) const // Caller holds _lock.
    {
        const Slot *presence = Find({id, kind, 0});
        return presence && presence->key.id && presence->value && presence->value->size == 4 &&
            !R32(presence->value->data);
    }
	void ReleaseSent()
	{
		for (unsigned i = 0; i < _sentCount; ++i)
		{
			Blob::Drop(_sent[i].value);
			Blob::Drop(_sent[i].ack);
			Blob::Drop(_sent[i].retired);
		}
		if (_sent)
			platform::Deallocate(_sent);
		_sent = nullptr;
		_sentCount = 0;
	}

public:
	explicit Mailbox(Clock clock = nullptr)
	{
		if (clock)
			_now = clock;
	}
	~Mailbox()
	{
		Clear();
	}
	Mailbox(const Mailbox&) = delete;
	Mailbox& operator=(const Mailbox&) = delete;
	void Clear() // Only after the transport joined.
	{
		ReleaseSent();
		Blob::Drop(_packet);
		_packet = nullptr;
		Blob::Drop(_reference);
		_reference = nullptr;
		_validation = 0;
		_validating = false;
		if (_slots)
		{
			for (unsigned i = 0; i < _capacity; ++i)
			{
				Blob::Drop(_slots[i].value);
				Blob::Drop(_slots[i].ack);
			}
			platform::Deallocate(_slots);
			_slots = nullptr;
		}
		_capacity = 0;
		_count = 0;
		_dirtyHead = 0;
		_listed = 0;
		_generation = 0;
		_qualityGeneration = 0;
		_lastInput = 0;
		_publishedAck = 0;
		_ackGeneration = 0;
		_seenGeneration = _seenQuality = _epoch = _scene = _render = _lastSend = 0;
		_load = true;
		_awaitAck = false;
		_failed = 0;
		_deferred = false;
		_samples = 0;
		_interactive = true;
		_currentCold = true;
	}
	bool Begin(U64 epoch, const Quality& quality)
	{
		Clear();
		_epoch = epoch;
		_quality = quality;
		_lastDevice = quality.device;
		_capacity = 262144;
		_slots = static_cast<Slot *>(platform::Allocate(sizeof(Slot) * _capacity, true));
		return _slots && _event.Valid() && _lock.Valid();
	}
    bool SceneBytesExcludingParticle(U64 id, U64& bytes)
    {
        // The main-thread observer must not wait for transport ownership.
        if (!_lock.TryLockShared()) return false;
        bytes = kHeader;
        for (unsigned i = 0; i < _capacity; ++i)
        {
            const auto& slot = _slots[i];
            if (!slot.value || (slot.key.kind == Particle && slot.key.id == id) ||
                (slot.key.kind == Mesh && InactiveMesh(slot.key.id)) ||
                ((slot.key.kind == Particle || slot.key.kind == Curves || slot.key.kind == Volumes) && slot.key.field && InactiveParticle(slot.key.id,slot.key.kind)) ||
                !ActiveMaterialSocket(slot)) continue;
            bytes += kOperation + slot.value->size;
        }
        _lock.UnlockShared();
        return true;
    }
	// Inputs are privately captured before entering this short lock. A busy lock
	// returns false; observer retains its dirty candidate and retries next service.
	bool Publish(const Field *fields, unsigned count, U64 observedMs)
	{
		if (!count)
			return true;
		if (unsigned(platform::CompareExchange(&_count, 0, 0)) + count > _capacity * 3 / 4)
		{
			unsigned capacity = _capacity;
			while (unsigned(platform::CompareExchange(&_count, 0, 0)) + count > capacity * 3 / 4)
			{
				if (capacity >= 4194304)
					return false;
				capacity *= 2;
			}
			auto *replacement =
				static_cast<Slot *>(platform::Allocate(sizeof(Slot) * capacity, true));
			if (!replacement)
				return false;
			if (!_lock.TryLock())
			{
				platform::Deallocate(replacement);
				return false;
			}
			Slot *retired = _slots;
			const unsigned oldCapacity = _capacity;
			_slots = replacement;
			_capacity = capacity;
			_dirtyHead = 0; // Slot indices changed: rebuild the list.
			platform::Exchange(&_listed, 0);
			for (unsigned i = 0; i < oldCapacity; ++i)
				if (retired[i].key.id)
				{
					Slot *moved = Find(retired[i].key);
					*moved = retired[i];
					moved->listed = false;
					if (retired[i].listed)
						List(moved);
				}
			_lock.Unlock();
			platform::Deallocate(retired);
		}
		unsigned tombstones = 0;
		for (unsigned i = 0; i < count; ++i)
			if ((fields[i].key.kind == Object || fields[i].key.kind == Particle || fields[i].key.kind == Curves || fields[i].key.kind == Volumes) && !fields[i].key.field && fields[i].size == 4 &&
					fields[i].data && !R32(fields[i].data)) ++tombstones;
		auto **retiredMeshes = tombstones ? static_cast<Blob **>(platform::Allocate(
				size_t(tombstones) * 28 * sizeof(Blob *))) : nullptr;
		if (tombstones && !retiredMeshes) return false;
		unsigned retiredCount = 0;
		auto **prepared =
			static_cast<Blob **>(platform::Allocate(sizeof(Blob *) * count, true));
		if (!prepared)
		{
			if (retiredMeshes) platform::Deallocate(retiredMeshes);
			return false;
		}
		bool ok = true;
		for (unsigned i = 0; i < count; ++i)
			if (!(prepared[i] = Blob::Make(fields[i].data, fields[i].size)))
			{
				ok = false;
				break;
			}
		if (ok && !_lock.TryLock())
			ok = false;
		else if (ok)
		{
			bool changed = false;
			if (ok)
				for (unsigned i = 0; i < count; ++i)
				{
					Slot *slot = Find(fields[i].key);
					if (!slot)
					{
						ok = false;
						break;
					}
					if (Blob::Equal(slot->value, prepared[i]))
						continue;
					if (!slot->key.id)
					{
						slot->key = fields[i].key;
						platform::Increment(&_count);
					}
					Blob *retired = slot->value;
					slot->value = prepared[i];
					prepared[i] = retired;
					List(slot);
					changed = true;
				}
			// Keep tombstone/cheap object state, but not superseded vertex, UV or
			// assignment buffers. In-flight Sent owns its independent references.
            if (ok && tombstones)
                for (unsigned i = 0; i < count; ++i)
                    if (!fields[i].key.field && fields[i].size == 4 && fields[i].data && !R32(fields[i].data))
                    {
                        const bool mesh = fields[i].key.kind == Object && InactiveMesh(fields[i].key.id);
                        const bool particle = (fields[i].key.kind == Particle || fields[i].key.kind == Curves || fields[i].key.kind == Volumes) && InactiveParticle(fields[i].key.id,fields[i].key.kind);
                        if (!mesh && !particle) continue;
                        for (unsigned field = 1; field <= (mesh ? 5u : 14u); ++field)
                        {
                            auto *slot = Find({fields[i].key.id, mesh ? Mesh : fields[i].key.kind, field});
                            if (!slot || !slot->key.id) continue;
                            if (slot->value) { retiredMeshes[retiredCount++] = slot->value; slot->value = nullptr; changed = true; }
                            if (slot->ack) { retiredMeshes[retiredCount++] = slot->ack; slot->ack = nullptr; }
                        }
                    }
			if (changed)
			{
				platform::Increment64(&_generation);
				platform::Exchange64(&_lastInput, platform::Atomic64(observedMs));
			}
			_lock.Unlock();
			if (changed)
				_event.Notify();
		}
		for (unsigned i = 0; i < count; ++i)
			Blob::Drop(prepared[i]);
		platform::Deallocate(prepared);
		for (unsigned i = 0; i < retiredCount; ++i) Blob::Drop(retiredMeshes[i]);
		if (retiredMeshes) platform::Deallocate(retiredMeshes);
		return ok;
	}
	bool SetQuality(const Quality& quality)
	{
		if (!quality.width || !quality.height || !quality.samples || quality.device > cinecycles::backend::kMetal || quality.edge < 64 ||
				quality.edge > 2048 || !quality.interactiveSamples || quality.interactiveSamples > 64 ||
				quality.fullResolutionDuringInput > 1 || quality.automaticEdge > 1)
			return false;
		if (!_lock.TryLock())
			return false;
		if (memcmp(&_quality, &quality, sizeof(Quality)))
		{
			_quality = quality;
			platform::Increment64(&_qualityGeneration);
			_event.Notify();
		}
		_lock.Unlock();
		return true;
	}
	void SetHeld(bool held)
	{
		if (platform::Exchange(&_held, held ? 1 : 0) != (held ? 1 : 0))
			_event.Notify();
	}
	void Wait(unsigned ms)
	{
		_event.Wait(ms);
	}
	bool Failed() const
	{
		return platform::CompareExchange(const_cast<volatile platform::Atomic32 *>(&_failed), 0, 0) != 0;
	}
	// 1 allocation, 2 scene packet over kMaxSnapshotBytes, 3 unexpected worker acknowledgement.
	unsigned FailureReason() const
	{
		return unsigned(platform::CompareExchange(const_cast<volatile platform::Atomic32 *>(&_failed), 0, 0));
	}
	bool HasSceneChanges() const
	{
		return platform::CompareExchange64(const_cast<volatile platform::Atomic64 *>(&_generation), 0, 0) !=
					 platform::CompareExchange64(const_cast<volatile platform::Atomic64 *>(&_ackGeneration), 0, 0);
	}
	U64 Generation() const
	{
		return U64(platform::CompareExchange64(const_cast<volatile platform::Atomic64 *>(&_generation), 0, 0));
	}
	bool RequestValidation(const unsigned char *p, unsigned size, U64 generation)
	{
		Blob *next = Blob::Make(p, size);
		if (!next)
			return false;
		if (!_lock.TryLock())
		{
			Blob::Drop(next);
			return false;
		}
		Blob *old = _reference;
		_reference = next;
		_referenceGeneration = generation;
		platform::Exchange(&_validation, 0);
		_lock.Unlock();
		Blob::Drop(old);
		_event.Notify();
		return true;
	}
	int ValidationResult()
	{
		return int(platform::Exchange(&_validation, 0));
	}
	void ValidationFinished(bool match)
	{
		platform::Exchange(&_validation, match ? 1 : -1);
	}
	// Any thread; 0 keeps the GPU-only measurement.
	void DisplayCost(U64 nsPerPixel)
	{
		platform::Exchange64(&_displayNsPerPixel, platform::Atomic64(nsPerPixel));
	}
	void Progress(U64 render, unsigned samples)
	{
		if (render != _render)
			return;
		if (samples)
			MeasureNavigation();
		_samples = samples;
	}
	bool Ready()
	{
		if (Failed())
			return false;
		if (_load)
			return true;
		if (_awaitAck)
			return false;
		if (_deferred)
			return true; // Continue a chunked load immediately after its ACK.
		const U64 now = _now();
		const bool dirty = U64(platform::CompareExchange64(&_generation, 0, 0)) != _seenGeneration ||
											 U64(platform::CompareExchange64(&_qualityGeneration, 0, 0)) != _seenQuality;
		const U64 input = U64(platform::CompareExchange64(&_lastInput, 0, 0));
		const bool settle = _interactive && now - input >= SettleMs();
		bool validation = false;
		_lock.LockShared();
		validation = _reference != nullptr;
		_lock.UnlockShared();
		return (dirty || settle || validation) && 
					 now - _lastSend >= (_samples ? kMinSendMs : (_currentCold ? 3000u : 750u));
	}
	bool Next() // Transport only, including full serialization and geometry range diff.
	{
		if (!Ready())
			return false;
		ReleaseSent();
		const unsigned allocation = unsigned(platform::CompareExchange(&_listed, 0, 0)) + 32;
		_sent = static_cast<Sent *>(platform::Allocate(sizeof(Sent) * allocation, true));
		if (!_sent)
		{
			platform::Exchange(&_failed, 1);
			return false;
		}
		if (!_lock.TryLock())
			return false;
		if (unsigned(_listed) > allocation)
		{
			_lock.Unlock();
			return false;
		}
		Quality quality = _quality;
		_sentGeneration = U64(_generation);
		_sentQuality = U64(_qualityGeneration);
		const U64 input = U64(_lastInput);
		Blob *reference = nullptr;
		if (_reference && !_load && _sentGeneration == _seenGeneration && _sentQuality == _seenQuality)
		{
			reference = _reference;
			_reference = nullptr;
			if (_referenceGeneration != _sentGeneration)
			{
				Blob::Drop(reference);
				reference = nullptr;
				platform::Exchange(&_validation, 2);
			}
		}
		unsigned *link = &_dirtyHead;
		while (*link)
		{
			Slot& slot = _slots[*link - 1];
			if (!slot.value || (!_load && Blob::Equal(slot.value, slot.ack)))
			{
				*link = slot.next; // Delivered or retired.
				slot.next = 0;
				slot.listed = false;
				platform::Exchange(&_listed, _listed - 1);
				continue;
			}
			link = &slot.next;
			// Skipped entries stay listed: they become sendable when their entity or graph does.
			if (!ActiveMaterialSocket(slot) ||
					(slot.key.kind == Mesh && InactiveMesh(slot.key.id)) ||
                    ((slot.key.kind == Particle || slot.key.kind == Curves || slot.key.kind == Volumes) && slot.key.field && InactiveParticle(slot.key.id,slot.key.kind)))
				continue;
			_sent[_sentCount++] = { slot.key, slot.value, slot.ack };
			Blob::Keep(slot.value);
			Blob::Keep(slot.ack);
		}
		_lock.Unlock();
		const U64 now = _now();
		if (reference)
		{
			ReleaseSent();
			Blob::Drop(_packet);
			_packet = reference;
			W64(_packet->data, ++_render);
			W64(_packet->data + 32, _epoch);
			W64(_packet->data + 40, 0);
			W64(_packet->data + 48, _scene);
			W32(_packet->data + 28, kFull | kValidateFlag | (_interactive ? kInteractive : 0));
			W32(_packet->data + 8, _lastWidth);
			W32(_packet->data + 12, _lastHeight);
			W32(_packet->data + 16, _lastSamples);
			W32(_packet->data + 20, _lastDevice);
			_sentScene = _scene;
			_awaitAck = true;
			_validating = true;
			_lastSend = now;
			_samples = 0;
			return true;
		}
		_validating = false;
		LimitToChunk();
		const bool interactive = _load || now - input < SettleMs();
		if (!_load && !_sentCount && _sentQuality == _seenQuality && interactive == _interactive)
		{
			_seenGeneration = _sentGeneration;
			platform::Exchange64(&_ackGeneration, platform::Atomic64(_sentGeneration));
			return false;
		}
		unsigned width = quality.width, height = quality.height, samples = quality.samples;
		if (interactive)
		{
			const unsigned edge = width > height ? width : height;
			const unsigned limit = quality.automaticEdge ? _autoEdge : quality.edge;
			if (!quality.fullResolutionDuringInput && edge > limit)
			{
				width = unsigned((U64(width) * limit + edge / 2) / edge);
				height = unsigned((U64(height) * limit + edge / 2) / edge);
			}
			_sentEdge = width > height ? width : height;
			if (!width)
				width = 1;
			if (!height)
				height = 1;
			if (samples > quality.interactiveSamples)
				samples = quality.interactiveSamples;
		}
		Buffer packet;
		unsigned char header[kHeader]{};
		W64(header, ++_render);
		W32(header + 8, width);
		W32(header + 12, height);
		W32(header + 16, samples);
		W32(header + 20, quality.device);
		W32(header + 24, kMagic);
		W32(header + 28, (_load ? kFull : 0) | (interactive ? kInteractive : 0));
		W64(header + 32, _epoch);
		W64(header + 40, _load ? 0 : _scene);
		_sentScene = _load ? 1 : (_sentCount ? _scene + 1 : _scene);
		W64(header + 48, _sentScene);
		W32(header + 56, _sentCount);
		bool ok = packet.Add(header, kHeader);
		for (unsigned i = 0; ok && i < _sentCount; ++i)
		{
			const Sent& s = _sent[i];
			Buffer patch;
			const bool ranges = s.key.kind == Mesh && s.key.field == 1 && MeshPatch(s.ack, s.value, patch) &&
													patch.size < s.value->size;
			const unsigned char *data = ranges ? patch.data : s.value->data;
			const unsigned size = ranges ? patch.size : s.value->size;
			unsigned char op[kOperation]{};
			W32(op, s.key.kind | ((ranges ? 2 : s.key.field) << 16));
			W32(op + 4, size);
			W64(op + 8, s.key.id);
			ok = packet.Add(op, kOperation) && packet.Add(data, size);
		}
		Blob *next = ok ? Blob::Make(packet.data, packet.size) : nullptr;
		if (!next)
		{
			platform::Exchange(&_failed, packet.overflow ? 2 : 1);
			return false;
		}
		Blob::Drop(_packet);
		_packet = next;
		_measure = interactive && quality.automaticEdge && !quality.fullResolutionDuringInput && !_load && _sentCount != 0;
		for (unsigned i = 0; i < _sentCount; ++i)
			_measure = _measure && _sent[i].key.kind == Camera;
		_ackUs = 0;
		_lastSend = now;
		_samples = 0;
		_interactive = interactive;
		_currentCold = _load || quality.device != _lastDevice;
		_lastDevice = quality.device;
		_lastWidth = width;
		_lastHeight = height;
		_lastSamples = samples;
		_load = false;
		_awaitAck = true;
		return true;
	}
	bool Applied(U64 epoch, U64 scene, U64 render)
	{
		if (!_awaitAck || epoch != _epoch || scene != _sentScene || render != _render)
		{
			platform::Exchange(&_failed, 3);
			return false;
		}
		// No SDK work and no large destruction under the lock. Retired ACK blobs
		// go into Sent and are released by the next transport-owned packet build.
		_lock.Lock();
		for (unsigned i = 0; i < _sentCount; ++i)
		{
			Slot *slot = Find(_sent[i].key);
			// Do not reattach a large old mesh ACK after the main thread has
			// retired its entity. Sent releases those refs on the transport thread.
			if ((_sent[i].key.kind == Mesh && InactiveMesh(_sent[i].key.id)) ||
                ((_sent[i].key.kind == Particle || _sent[i].key.kind == Curves || _sent[i].key.kind == Volumes) && _sent[i].key.field && InactiveParticle(_sent[i].key.id,_sent[i].key.kind))) continue;
			Blob::Keep(_sent[i].value);
			Blob *old = slot->ack;
			slot->ack = _sent[i].value;
			_sent[i].retired = _sent[i].ack;
			_sent[i].ack = old;
		}
		_lock.Unlock();
		_ackUs = platform::NowMicroseconds();
		_scene = scene;
		platform::Exchange64(&_publishedAck, platform::Atomic64(scene));
		if (!_deferred) // A partial revision does not acknowledge the whole generation.
		{
			platform::Exchange64(&_ackGeneration, platform::Atomic64(_sentGeneration));
			_seenGeneration = _sentGeneration;
			_seenQuality = _sentQuality;
		}
		_awaitAck = false;
		_event.Notify();
		return true;
	}
	const Blob *Packet() const
	{
		return _packet;
	}
	U64 Epoch() const
	{
		return _epoch;
	}
	U64 SceneRevision() const
	{
		return U64(platform::CompareExchange64(const_cast<volatile platform::Atomic64 *>(&_publishedAck), 0, 0));
	}
};
}
