// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stddef.h>
#include <stdint.h>

namespace cinecycles::platform {
using Atomic32 = LONG;
using Atomic64 = LONG64;
static_assert(sizeof(Atomic32)==4 && sizeof(Atomic64)==8,"Fixed atomic widths are required");
inline Atomic32 Increment(volatile Atomic32* value) {return InterlockedIncrement(value);}
inline Atomic32 Decrement(volatile Atomic32* value) {return InterlockedDecrement(value);}
inline Atomic32 Exchange(volatile Atomic32* value,Atomic32 next) {return InterlockedExchange(value,next);}
inline Atomic32 CompareExchange(volatile Atomic32* value,Atomic32 next,Atomic32 expected) {return InterlockedCompareExchange(value,next,expected);}
inline Atomic64 Increment64(volatile Atomic64* value) {return InterlockedIncrement64(value);}
inline Atomic64 Exchange64(volatile Atomic64* value,Atomic64 next) {return InterlockedExchange64(value,next);}
inline Atomic64 CompareExchange64(volatile Atomic64* value,Atomic64 next,Atomic64 expected) {return InterlockedCompareExchange64(value,next,expected);}
inline Atomic32 Load(const volatile Atomic32* value) {return CompareExchange(const_cast<volatile Atomic32*>(value),0,0);}
inline Atomic64 Load64(const volatile Atomic64* value) {return CompareExchange64(const_cast<volatile Atomic64*>(value),0,0);}
inline uint64_t NowMilliseconds() {return GetTickCount64();}
inline uint64_t NowMicroseconds() {
 LARGE_INTEGER counter,frequency;
 if(!QueryPerformanceCounter(&counter)||!QueryPerformanceFrequency(&frequency)||frequency.QuadPart<=0)return 0;
 return uint64_t(counter.QuadPart/frequency.QuadPart)*1000000ull+
  uint64_t(counter.QuadPart%frequency.QuadPart)*1000000ull/uint64_t(frequency.QuadPart);
}
inline void SleepMilliseconds(unsigned milliseconds) {Sleep(milliseconds);}
inline uint64_t CurrentThreadId() {return GetCurrentThreadId();}
inline uint64_t CurrentProcessId() {return GetCurrentProcessId();}
inline void* Allocate(size_t bytes,bool zero=false) {return HeapAlloc(GetProcessHeap(),zero?HEAP_ZERO_MEMORY:0,bytes);}
inline void* Reallocate(void* memory,size_t bytes) {return memory?HeapReAlloc(GetProcessHeap(),0,memory,bytes):Allocate(bytes);}
inline void Deallocate(void* memory) {if(memory)HeapFree(GetProcessHeap(),0,memory);}

class RwLock {
 SRWLOCK value_=SRWLOCK_INIT;
public:
 RwLock()=default;
 RwLock(const RwLock&)=delete;
 RwLock& operator=(const RwLock&)=delete;
 bool Valid() const {return true;}
 void Lock() {AcquireSRWLockExclusive(&value_);}
 void Unlock() {ReleaseSRWLockExclusive(&value_);}
 bool TryLock() {return TryAcquireSRWLockExclusive(&value_)!=FALSE;}
 void LockShared() {AcquireSRWLockShared(&value_);}
 void UnlockShared() {ReleaseSRWLockShared(&value_);}
 bool TryLockShared() {return TryAcquireSRWLockShared(&value_)!=FALSE;}
};

class Event {
 HANDLE value_=nullptr;
public:
 // The mailbox previously used an auto-reset, initially unsignaled event.
 explicit Event(bool manualReset=false,bool signaled=false)
  :value_(CreateEventW(nullptr,manualReset?TRUE:FALSE,signaled?TRUE:FALSE,nullptr)) {}
 ~Event() {if(value_)CloseHandle(value_);}
 Event(const Event&)=delete;
 Event& operator=(const Event&)=delete;
 bool Valid() const {return value_!=nullptr;}
 void Notify() {if(value_)SetEvent(value_);}
 void Reset() {if(value_)ResetEvent(value_);}
 bool Wait(unsigned milliseconds) {return value_ && WaitForSingleObject(value_,milliseconds)==WAIT_OBJECT_0;}
};

// Auto-reset event with a millisecond timeout. Plain waits and Sleep() round up to the system
// tick (15.6 ms); a high-resolution timer does not change the tick of the process or the system.
// One waiting thread per Waiter; Notify from any thread.
class Waiter {
 HANDLE event_=nullptr,timer_=nullptr;
public:
 Waiter() {
  event_=CreateEventW(nullptr,FALSE,FALSE,nullptr);
  timer_=CreateWaitableTimerExW(nullptr,nullptr,0x00000002,TIMER_MODIFY_STATE|SYNCHRONIZE); // HIGH_RESOLUTION, Windows 10 1803+
 }
 ~Waiter() {if(timer_)CloseHandle(timer_);if(event_)CloseHandle(event_);}
 Waiter(const Waiter&)=delete;
 Waiter& operator=(const Waiter&)=delete;
 bool Valid() const {return event_!=nullptr;}
 void Notify() {if(event_)SetEvent(event_);}
 bool Wait(unsigned milliseconds) {
  if(!event_){Sleep(milliseconds);return false;}
  LARGE_INTEGER due;due.QuadPart=-10000ll*milliseconds;
  if(!milliseconds || milliseconds==INFINITE || !timer_ || !SetWaitableTimer(timer_,&due,0,nullptr,nullptr,FALSE))
   return WaitForSingleObject(event_,milliseconds)==WAIT_OBJECT_0;
  const HANDLE handles[2]={event_,timer_};
  return WaitForMultipleObjects(2,handles,FALSE,INFINITE)==WAIT_OBJECT_0;
 }
};
}
