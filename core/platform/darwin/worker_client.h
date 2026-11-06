// SPDX-License-Identifier: GPL-3.0-or-later
// Darwin transport for the shared client protocol (core/worker_protocol.h).
// posix_spawn + AF_UNIX socket + shm mappings from ipc.h/process.h. UTF-8 paths.
// Transport thread only. No STL, Cinema SDK objects or renderer pointers.
#pragma once
#include "process.h"
#include "../../worker_protocol.h"

namespace cinecycles::client
{
namespace darwin_transport
{
namespace dw = ::cinecycles::platform::darwin;

inline Result FromStatus(dw::Status state, const Options& o)
{
	switch (state)
	{
		case dw::Status::Ok: return Result::Ok;
		case dw::Status::Cancelled: return Result::Cancelled;
		case dw::Status::Timeout: return Cancel(o) ? Result::Cancelled : Result::Timeout;
		case dw::Status::LaunchFailed:
		case dw::Status::Invalid: return Result::LaunchFailed;
		default: return Result::TransportFailed;
	}
}

class Transport
{
	dw::WorkerSession _session;
	dw::Mapping _scene, _frame;
	const Options& _initial;
	unsigned long long _startedRevision = 0;
	bool _started = false, _finished = false;
	dw::Wait WaitFor(const Options& o, uint64_t deadline) const {return dw::Wait{ deadline, o.cancelled, o.context };}
public:
	explicit Transport(const Options& o) : _initial(o) {}
	Transport(const Transport&) = delete;
	Transport& operator=(const Transport&) = delete;
	~Transport()
	{
		_frame.Close();
		if (!_finished && _started && _session.Channel().Valid())
		{
			// Same graceful Stop as the Windows cleanup: 200 ms, cancellation ignored.
			Options graceful = _initial;
			graceful.cancelled = nullptr;
			unsigned char cancel[8];
			Put64(cancel, _startedRevision);
			Send(7, 3, cancel, 8, graceful, platform::NowMilliseconds() + 200);
		}
		_scene.Close();
		_session.Close(); // socket -> child stop/kill/reap -> listener -> namespace
	}
	Result Launch(const Options& o)
	{
		return FromStatus(_session.Start(o.executable, o.resources, WaitFor(o, platform::NowMilliseconds() + o.timeout_ms)), o);
	}
	bool Send(unsigned type, unsigned request, const void *data, unsigned size, const Options& o, uint64_t deadline)
	{
		unsigned char header[24] = { 'C', 'C', 'Y', '1', 1, 0, 0, 0 };
		header[6] = static_cast<unsigned char>(type);
		Put32(header + 8, size);
		Put64(header + 12, 1);
		Put32(header + 20, request);
		const dw::Wait wait = WaitFor(o, deadline);
		return _session.Channel().Transfer(header, 24, true, wait) == dw::Status::Ok &&
			(!size || _session.Channel().Transfer(const_cast<void *>(data), size, true, wait) == dw::Status::Ok);
	}
	bool Read(void *data, unsigned size, const Options& o, uint64_t deadline)
	{
		return !size || _session.Channel().Transfer(data, size, false, WaitFor(o, deadline)) == dw::Status::Ok;
	}
	int Available()
	{
		bool readable = false;
		const dw::Status state = _session.Channel().Available(readable);
		if (state != dw::Status::Ok) return -1; // PeerClosed/IoError: same as a broken pipe.
		return readable ? 1 : 0;
	}
	bool Exited()
	{
		const dw::Status state = _session.Child().WaitExit(dw::Wait{ platform::NowMilliseconds() });
		return state == dw::Status::Ok || state == dw::Status::IoError || _session.Child().Reaped();
	}
	void Started() {_started = true;_startedRevision = _initial.revision;}
	Result UploadScene(const unsigned char *bytes, unsigned size, const Options& o, uint64_t deadline, char (&name)[128], unsigned& name_size)
	{
		_scene.Close();
		if (_scene.Create(_session.Space(), size, false) != dw::Status::Ok) return Result::TransportFailed;
		auto *target = static_cast<unsigned char *>(_scene.WritableData());
		if (!target) return Result::TransportFailed;
		for (unsigned offset = 0; offset < size;)
		{
			if (Cancel(o)) return Result::Cancelled;
			if (platform::NowMilliseconds() >= deadline) return Result::Timeout;
			const unsigned count = size - offset < 4u * 1024u * 1024u ? size - offset : 4u * 1024u * 1024u;
			memcpy(target + offset, bytes + offset, count);
			offset += count;
		}
		if (!_scene.Freeze()) return Result::TransportFailed; // Worker maps read-only; producer view too.
		name_size = 0;
		for (const char *p = _scene.Name(); *p && name_size < sizeof(name) - 1; ++p) name[name_size++] = *p;
		name[name_size] = 0;
		return Result::Ok;
	}
	void ReleaseScene() {_scene.Close();}
	bool AcceptFrameName(const char *name) {return _session.Space().AcceptsName(name);}
	const void *OpenFrame(const char *name, unsigned long long bytes)
	{
		_frame.Close();
		if (bytes > 0x7fffffffull || _frame.OpenRead(_session.Space(), name, size_t(bytes)) != dw::Status::Ok) return nullptr;
		return _frame.Data();
	}
	void CloseFrame() {_frame.Close();}
	bool FinishStop()
	{
		_session.Channel().Close(); // EOF after Stop; worker exits its loop.
		return _session.Child().WaitExit(dw::Wait{ platform::NowMilliseconds() + 5000 }) == dw::Status::Ok &&
			_session.Child().Success();
	}
	void Finished() {_finished = true;}
};
}

inline Result Run(const Options& initial)
{
	if (!ValidOptions(initial))
		return Result::ProtocolFailed;
	darwin_transport::Transport transport(initial);
	const Result launched = transport.Launch(initial);
	if (launched != Result::Ok)
		return launched;
	return RunProtocol(initial, transport);
}
}
