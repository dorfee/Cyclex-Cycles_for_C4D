// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/preview_foundation.h"
#include <cstdlib>
#include <iostream>

namespace
{
void Require(bool ok, const char* reason)
{
	if (!ok)
	{
		std::cerr << reason << '\n';
		std::exit(1);
	}
}
}

int main()
{
	using namespace cinecycles::preview;
	Lifecycle session;
	session.BeginFullLoad();
	Require(session.epoch == 1 && session.renderRevision == 1, "first explicit load");
	session.Invalidate();
	for (int i = 0; i < 10000; ++i)
	{
		session.Invalidate();
		session.SnapshotDisplayed();
	}
	Require(session.state == State::ReloadRequired, "stale frame clears desync");
	Require(session.epoch == 1 && session.renderRevision == 1, "observations trigger full loads");
	session.BeginFullLoad();
	session.SnapshotDisplayed();
	Require(session.epoch == 2 && session.renderRevision == 2 &&
		session.state == State::DisplayingSnapshot, "manual reload creates next local epoch");
	session.Stop();
	session.Invalidate();
	session.SnapshotDisplayed();
	Require(session.state == State::Stopped, "late observations revive stopped session");
	// Document switch is a stop, not another full load. Retired acknowledgements
	// and queued presentation notifications cannot revive its state.
	const auto stoppedEpoch = session.epoch;
	session.WorkerApplied();
	session.BeginApply();
	Require(session.state == State::Stopped && session.epoch == stoppedEpoch,
		"retired document ACK revives stopped session or changes epoch");
	session.BeginFullLoad();
	session.WorkerApplied();
	Require(session.epoch == stoppedEpoch + 1 && session.state == State::Synchronized,
		"explicit start after document switch does not establish a new session");
	session.BeginFullLoad();
	session.Fail();
	session.SnapshotDisplayed();
	Require(session.state == State::Failed, "late frame masks failure");

	PresentationBudget budget;
	Require(budget.Remaining(0, true) == 6000, "interactive allowance");
	budget.Charge(6000);
	for (unsigned long long tick = 1; tick < 33000; ++tick)
		Require(budget.Remaining(tick, true) == 0, "Draw/Timer duplicate refills budget");
	Require(budget.Remaining(33000, true) == 6000, "next window");
	budget.Charge(7000); // A single non-preemptible SDK operation overruns.
	Require(budget.Remaining(33001, true) == 0, "overrun is charged");
	Require(budget.Remaining(33002, false) == 1000, "idle shares existing spent budget");
	budget.Charge(1000);
	Require(budget.Remaining(33003, true) == 0 && budget.Remaining(33004, false) == 0,
		"mode switch resets accounting");
	Require(budget.Remaining(200000, false) == 8000, "idle allowance");
	budget.Charge(7000);
	Require(budget.Remaining(200001, true) == 0, "interaction cannot spend idle allowance again");
	Require(budget.Remaining(9000000, true) == 6000, "hidden viewport resumes without accumulated credit");
	std::cout << "preview foundation checks passed\n";
}
