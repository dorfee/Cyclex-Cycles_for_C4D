// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// POSIX implementations of the small Win32 subset used by plugin code shared with
// the Windows build: monotonic ticks, Interlocked*, SRW locks, auto/manual events,
// Sleep, process id, environment. Empty on Windows (real <windows.h> is used).
// Include after Maxon/Cinema headers. Not a general Win32 emulation: files, paths,
// pipes and processes stay explicit per platform (#if) in the calling code.
#if !defined(_WIN32)
#include "primitives.h"
#include <new>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>

using LONG = ::cinecycles::platform::Atomic32;
using LONG64 = ::cinecycles::platform::Atomic64;
using ULONGLONG = unsigned long long;
using DWORD = uint32_t;
using UINT_PTR = uintptr_t;
using HANDLE = void*;
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
constexpr DWORD WAIT_OBJECT_0 = 0;
constexpr DWORD WAIT_TIMEOUT = 258;
constexpr DWORD INFINITE = 0xffffffffu;

inline ULONGLONG GetTickCount64() {return ::cinecycles::platform::NowMilliseconds();}
inline void Sleep(DWORD milliseconds) {::cinecycles::platform::SleepMilliseconds(milliseconds);}
inline DWORD GetCurrentProcessId() {return DWORD(getpid());}
inline DWORD GetCurrentThreadId() {return DWORD(::cinecycles::platform::CurrentThreadId());}

inline LONG InterlockedIncrement(volatile LONG* value) {return ::cinecycles::platform::Increment(value);}
inline LONG InterlockedDecrement(volatile LONG* value) {return ::cinecycles::platform::Decrement(value);}
inline LONG InterlockedExchange(volatile LONG* value, LONG next) {return ::cinecycles::platform::Exchange(value, next);}
inline LONG InterlockedCompareExchange(volatile LONG* value, LONG next, LONG expected) {return ::cinecycles::platform::CompareExchange(value, next, expected);}
inline LONG64 InterlockedIncrement64(volatile LONG64* value) {return ::cinecycles::platform::Increment64(value);}
inline LONG64 InterlockedExchange64(volatile LONG64* value, LONG64 next) {return ::cinecycles::platform::Exchange64(value, next);}
inline LONG64 InterlockedCompareExchange64(volatile LONG64* value, LONG64 next, LONG64 expected) {return ::cinecycles::platform::CompareExchange64(value, next, expected);}

// SRWLOCK: statically initialisable pthread rwlock, same non-recursive contract.
using SRWLOCK = pthread_rwlock_t;
#define SRWLOCK_INIT PTHREAD_RWLOCK_INITIALIZER
inline void AcquireSRWLockExclusive(SRWLOCK* lock) {pthread_rwlock_wrlock(lock);}
inline void ReleaseSRWLockExclusive(SRWLOCK* lock) {pthread_rwlock_unlock(lock);}
inline void AcquireSRWLockShared(SRWLOCK* lock) {pthread_rwlock_rdlock(lock);}
inline void ReleaseSRWLockShared(SRWLOCK* lock) {pthread_rwlock_unlock(lock);}
inline bool TryAcquireSRWLockExclusive(SRWLOCK* lock) {return pthread_rwlock_trywrlock(lock) == 0;}

// Events only: HANDLEs from CreateEventW. CloseHandle accepts nothing else here.
inline HANDLE CreateEventW(void*, int manualReset, int initialState, const void*) {
	auto* event = new (std::nothrow) ::cinecycles::platform::Event(manualReset != 0, initialState != 0);
	if (event && !event->Valid()) {delete event;event = nullptr;}
	return event;
}
inline bool SetEvent(HANDLE event) {if (!event) return false;static_cast<::cinecycles::platform::Event*>(event)->Notify();return true;}
inline bool ResetEvent(HANDLE event) {if (!event) return false;static_cast<::cinecycles::platform::Event*>(event)->Reset();return true;}
inline DWORD WaitForSingleObject(HANDLE event, DWORD milliseconds) {
	return event && static_cast<::cinecycles::platform::Event*>(event)->Wait(milliseconds) ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
}
inline bool CloseHandle(HANDLE event) {delete static_cast<::cinecycles::platform::Event*>(event);return true;}

// Same return contract as the Win32 call: length without NUL, required size when
// the buffer is too small, 0 when absent.
inline DWORD GetEnvironmentVariableA(const char* name, char* buffer, DWORD size) {
	const char* value = getenv(name);
	if (!value) return 0;
	const size_t length = strlen(value);
	if (length + 1 > size) return DWORD(length + 1);
	memcpy(buffer, value, length + 1);
	return DWORD(length);
}

// strncpy_s(array, source, _TRUNCATE): bounded copy, always NUL-terminated.
#ifndef _TRUNCATE
#define _TRUNCATE ((size_t)-1)
#endif
template <size_t N>
inline int strncpy_s(char (&destination)[N], const char* source, size_t count) {
	static_assert(N > 0, "empty destination");
	size_t length = source ? strlen(source) : 0;
	if (count != _TRUNCATE && count < length) length = count;
	if (length >= N) length = N - 1;
	if (length) memcpy(destination, source, length);
	destination[length] = 0;
	return 0;
}

namespace cinecycles::client {
// Owned event handle, matching platform/windows/worker_client.h client::Handle.
struct Handle {
	HANDLE h = nullptr;
	~Handle() {if (h) CloseHandle(h);}
	Handle() = default;
	Handle(const Handle&) = delete;
	Handle& operator=(const Handle&) = delete;
};
}
#endif
