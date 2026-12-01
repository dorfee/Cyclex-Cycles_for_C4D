// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

namespace cinecycles::platform {
using Atomic32 = int32_t;
using Atomic64 = int64_t;
static_assert(sizeof(Atomic32)==4 && sizeof(Atomic64)==8,"Fixed atomic widths are required");
// Sequential consistency preserves the full-fence Windows Interlocked contract.
inline Atomic32 Increment(volatile Atomic32* value) {return __atomic_add_fetch(value,Atomic32(1),__ATOMIC_SEQ_CST);}
inline Atomic32 Decrement(volatile Atomic32* value) {return __atomic_sub_fetch(value,Atomic32(1),__ATOMIC_SEQ_CST);}
inline Atomic32 Exchange(volatile Atomic32* value,Atomic32 next) {return __atomic_exchange_n(value,next,__ATOMIC_SEQ_CST);}
inline Atomic32 CompareExchange(volatile Atomic32* value,Atomic32 next,Atomic32 expected) {
 __atomic_compare_exchange_n(value,&expected,next,false,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST);return expected;
}
inline Atomic64 Increment64(volatile Atomic64* value) {return __atomic_add_fetch(value,Atomic64(1),__ATOMIC_SEQ_CST);}
inline Atomic64 Exchange64(volatile Atomic64* value,Atomic64 next) {return __atomic_exchange_n(value,next,__ATOMIC_SEQ_CST);}
inline Atomic64 CompareExchange64(volatile Atomic64* value,Atomic64 next,Atomic64 expected) {
 __atomic_compare_exchange_n(value,&expected,next,false,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST);return expected;
}
inline Atomic32 Load(const volatile Atomic32* value) {return __atomic_load_n(value,__ATOMIC_SEQ_CST);}
inline Atomic64 Load64(const volatile Atomic64* value) {return __atomic_load_n(value,__ATOMIC_SEQ_CST);}
inline uint64_t NowMilliseconds() {
 timespec time{};
 if(clock_gettime(CLOCK_MONOTONIC,&time)!=0)return 0;
 return uint64_t(time.tv_sec)*1000+uint64_t(time.tv_nsec)/1000000;
}
inline uint64_t NowMicroseconds() {
 timespec time{};
 if(clock_gettime(CLOCK_MONOTONIC,&time)!=0)return 0;
 return uint64_t(time.tv_sec)*1000000+uint64_t(time.tv_nsec)/1000;
}
inline uint64_t CurrentThreadId() {
#if defined(__APPLE__)
 uint64_t id=0;pthread_threadid_np(nullptr,&id);return id;
#else
 return uint64_t(gettid());
#endif
}
inline uint64_t CurrentProcessId() {return uint64_t(getpid());}
inline void SleepMilliseconds(unsigned milliseconds) {
 timespec request{time_t(milliseconds/1000),long(milliseconds%1000)*1000000L},remaining{};
 while(nanosleep(&request,&remaining)!=0 && errno==EINTR)request=remaining;
}
inline void* Allocate(size_t bytes,bool zero=false) {return zero?calloc(1,bytes):malloc(bytes);}
inline void* Reallocate(void* memory,size_t bytes) {return realloc(memory,bytes);}
inline void Deallocate(void* memory) {free(memory);}

class RwLock {
 pthread_rwlock_t value_{};
 bool valid_=false;
public:
 RwLock():valid_(pthread_rwlock_init(&value_,nullptr)==0) {}
 ~RwLock() {if(valid_)pthread_rwlock_destroy(&value_);}
 RwLock(const RwLock&)=delete;
 RwLock& operator=(const RwLock&)=delete;
 bool Valid() const {return valid_;}
 void Lock() {if(valid_)pthread_rwlock_wrlock(&value_);}
 void Unlock() {if(valid_)pthread_rwlock_unlock(&value_);}
 bool TryLock() {return valid_ && pthread_rwlock_trywrlock(&value_)==0;}
 void LockShared() {if(valid_)pthread_rwlock_rdlock(&value_);}
 void UnlockShared() {if(valid_)pthread_rwlock_unlock(&value_);}
 bool TryLockShared() {return valid_ && pthread_rwlock_tryrdlock(&value_)==0;}
};

class Event {
 pthread_mutex_t lock_{};
 pthread_cond_t condition_{};
 bool mutexValid_=false,valid_=false,manual_=false,signaled_=false;
public:
 explicit Event(bool manualReset=false,bool signaled=false):manual_(manualReset),signaled_(signaled) {
  mutexValid_=pthread_mutex_init(&lock_,nullptr)==0;if(!mutexValid_)return;
#if defined(__APPLE__)
  // Darwin's relative wait is monotonic and does not require condattr_setclock.
  valid_=pthread_cond_init(&condition_,nullptr)==0;
#else
  pthread_condattr_t attributes;
  if(pthread_condattr_init(&attributes)!=0)return;
  if(pthread_condattr_setclock(&attributes,CLOCK_MONOTONIC)==0)
   valid_=pthread_cond_init(&condition_,&attributes)==0;
  pthread_condattr_destroy(&attributes);
#endif
 }
 ~Event() {if(valid_)pthread_cond_destroy(&condition_);if(mutexValid_)pthread_mutex_destroy(&lock_);}
 Event(const Event&)=delete;
 Event& operator=(const Event&)=delete;
 bool Valid() const {return valid_;}
 void Notify() {
  if(!valid_)return;
  pthread_mutex_lock(&lock_);signaled_=true;
  if(manual_)pthread_cond_broadcast(&condition_);else pthread_cond_signal(&condition_);
  pthread_mutex_unlock(&lock_);
 }
 void Reset() {
  if(!valid_)return;
  pthread_mutex_lock(&lock_);signaled_=false;pthread_mutex_unlock(&lock_);
 }
 bool Wait(unsigned milliseconds) {
  if(!valid_)return false;
  pthread_mutex_lock(&lock_);
  const bool infinite=milliseconds==0xffffffffu;
  timespec start{};
  if(!infinite && clock_gettime(CLOCK_MONOTONIC,&start)!=0){pthread_mutex_unlock(&lock_);return false;}
  const uint64_t deadline=uint64_t(start.tv_sec)*1000000000+uint64_t(start.tv_nsec)+uint64_t(milliseconds)*1000000;
  while(!signaled_) {
   if(!milliseconds){pthread_mutex_unlock(&lock_);return false;}
   int result;
   if(infinite)result=pthread_cond_wait(&condition_,&lock_);
   else {
    timespec now{};
    if(clock_gettime(CLOCK_MONOTONIC,&now)!=0){pthread_mutex_unlock(&lock_);return false;}
    const uint64_t ns=uint64_t(now.tv_sec)*1000000000+uint64_t(now.tv_nsec);
    if(ns>=deadline){pthread_mutex_unlock(&lock_);return false;}
#if defined(__APPLE__)
    const uint64_t left=deadline-ns;
    const timespec until{time_t(left/1000000000),long(left%1000000000)};
    result=pthread_cond_timedwait_relative_np(&condition_,&lock_,&until);
#else
    const timespec until{time_t(deadline/1000000000),long(deadline%1000000000)};
    result=pthread_cond_timedwait(&condition_,&lock_,&until);
#endif
   }
   if(result && result!=EINTR && result!=ETIMEDOUT){pthread_mutex_unlock(&lock_);return false;}
   // Recheck signaled under the mutex even on timeout: a concurrent Notify wins.
  }
  if(!manual_)signaled_=false;
  pthread_mutex_unlock(&lock_);return true;
 }
};

// Same contract as the Windows Waiter; POSIX timed waits are already precise.
class Waiter {
 Event event_;
public:
 bool Valid() const {return event_.Valid();}
 void Notify() {event_.Notify();}
 bool Wait(unsigned milliseconds) {return event_.Wait(milliseconds);}
};
}
