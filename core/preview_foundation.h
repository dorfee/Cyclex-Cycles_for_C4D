// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Original adapter glue, independent of C4D/Cycles and of the wire protocol.
// Main-thread owned. Epoch is local until PLAN-15's negotiated delta protocol.
namespace cinecycles::preview
{
enum class State
{
	Stopped,
	Loading,
	DisplayingSnapshot,
	Applying,
	Synchronized,
	ReloadRequired,
	Failed
};

struct Lifecycle
{
	State state = State::Stopped;
	unsigned long long epoch = 0;
	unsigned long long renderRevision = 0;

	void BeginFullLoad()
	{
		++epoch;
		++renderRevision;
		state = State::Loading;
	}
	void SnapshotDisplayed()
	{
		// A stale frame must never clear a pending user edit. This is NOT an ACK.
		if (state == State::Loading)
			state = State::DisplayingSnapshot;
	}
	void Invalidate()
	{
		if (state == State::Loading || state == State::DisplayingSnapshot || state == State::Applying ||
				state == State::Synchronized)
			state = State::ReloadRequired;
	}
	void BeginApply()
	{
		if (state == State::DisplayingSnapshot || state == State::Synchronized)
			state = State::Applying;
	}
	void WorkerApplied()
	{
		if (state == State::Loading || state == State::DisplayingSnapshot || state == State::Applying)
			state = State::Synchronized;
	}
	void Fail()
	{
		state = State::Failed;
	}
	void Stop()
	{
		state = State::Stopped;
	}
};

// Aggregate conversion time across BOTH Draw and Timer. Callers measure the
// entire conversion slice, including bitmap allocation/commit. An indivisible
// SDK operation may overrun; its full cost is charged, never silently forgiven.
struct PresentationBudget
{
	static constexpr unsigned long long kWindowUs = 33000; // About one presented frame.
	unsigned long long windowStart = 0;
	unsigned long long spentUs = 0;
	bool started = false;

	unsigned long long Remaining(unsigned long long nowUs, bool interacting)
	{
		if (!started || nowUs - windowStart >= kWindowUs)
		{
			started = true;
			windowStart = nowUs;
			spentUs = 0;
		}
		const unsigned long long limit = interacting ? 6000 : 8000;
		return spentUs < limit ? limit - spentUs : 0;
	}
	void Charge(unsigned long long elapsedUs)
	{
		spentUs += elapsedUs;
	}
};
}
