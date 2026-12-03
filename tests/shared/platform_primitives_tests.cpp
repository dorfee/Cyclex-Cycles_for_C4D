// SPDX-License-Identifier: GPL-3.0-or-later
// Source-prepared tests; running this executable needs explicit user permission.
#include "core/platform/primitives.h"
#include <cstdlib>
#include <iostream>
#include <thread>
#include <vector>

namespace p=cinecycles::platform;
static unsigned checks=0;
static void Require(bool condition,const char* message) {
 ++checks;if(!condition){std::cerr<<"FAIL "<<checks<<": "<<message<<'\n';std::exit(1);}
}
int main() {
 static_assert(sizeof(p::Atomic32)==4 && sizeof(p::Atomic64)==8);
 volatile p::Atomic32 count=0;
 volatile p::Atomic64 large=0;
 std::vector<std::thread> threads;
 for(unsigned t=0;t<4;++t)threads.emplace_back([&]{for(unsigned i=0;i<10000;++i){p::Increment(&count);p::Increment64(&large);}});
 for(auto& thread:threads)thread.join();
 Require(p::Load(&count)==40000,"concurrent increments retain every update");
 Require(p::Load64(&large)==40000,"64-bit concurrent increments retain every update");
 Require(p::CompareExchange(&count,7,40000)==40000 && p::Load(&count)==7,"CAS returns previous value on success");
 Require(p::CompareExchange(&count,8,40000)==7 && p::Load(&count)==7,"CAS failure leaves value unchanged");
 Require(p::Decrement(&count)==6 && p::Exchange(&count,0)==6,"decrement/exchange match Interlocked return semantics");
 const p::Atomic64 wide=0x123456789abcdefll;
 Require(p::Exchange64(&large,wide)==40000 && p::Load64(&large)==wide,"64-bit exchange preserves high bits");
 Require(p::CompareExchange64(&large,9,wide)==wide && p::Load64(&large)==9,"64-bit CAS returns previous value");

 auto* bytes=static_cast<unsigned char*>(p::Allocate(64,true));
 Require(bytes!=nullptr,"allocate owned bytes");
 bool zero=true;for(unsigned i=0;i<64;++i){zero=zero&&bytes[i]==0;bytes[i]=static_cast<unsigned char>(i);}
 Require(zero,"zero-initialized allocation");
 auto* grown=static_cast<unsigned char*>(p::Reallocate(bytes,128));
 Require(grown!=nullptr,"grow owned bytes");
 bool retained=true;for(unsigned i=0;i<64;++i)retained=retained&&grown[i]==i;
 Require(retained,"reallocation retains prior content");p::Deallocate(grown);p::Deallocate(nullptr);

 p::Event automatic(false,true);
 Require(automatic.Valid(),"auto-reset event initialization");
 Require(automatic.Wait(0) && !automatic.Wait(0),"initial signal consumed once");
 automatic.Notify();automatic.Notify();
 Require(automatic.Wait(0) && !automatic.Wait(0),"multiple notifications coalesce while signaled");
 p::Event manual(true,false);
 Require(manual.Valid(),"manual-reset event initialization");
 manual.Notify();Require(manual.Wait(0) && manual.Wait(0),"manual event remains signaled");
 manual.Reset();Require(!manual.Wait(0),"manual reset clears the signal");
 p::Event ready,gate;bool woke=false;
 Require(ready.Valid() && gate.Valid(),"cross-thread event initialization");
 std::thread waiter([&]{ready.Notify();woke=gate.Wait(2000);});
 const bool waiting=ready.Wait(2000);gate.Notify();waiter.join();
 Require(waiting && woke,"notification wakes a waiting or about-to-wait thread");
 const uint64_t before=p::NowMilliseconds();
 Require(!gate.Wait(15),"unsignaled wait has a finite timeout");
 Require(p::NowMilliseconds()>=before,"clock is monotonic");

 p::RwLock lock;Require(lock.Valid(),"reader/writer lock initialization");
 lock.LockShared();const bool exclusive=lock.TryLock();if(exclusive)lock.Unlock();lock.UnlockShared();
 Require(!exclusive,"writer cannot take a held shared lock");
 Require(lock.TryLock(),"writer can acquire an unheld lock");lock.Unlock();
 int guarded=0;threads.clear();
 for(unsigned t=0;t<3;++t)threads.emplace_back([&]{for(unsigned i=0;i<2000;++i){lock.Lock();++guarded;lock.Unlock();}});
 for(auto& thread:threads)thread.join();
 lock.LockShared();const int total=guarded;lock.UnlockShared();
 Require(total==6000,"exclusive lock protects concurrent writers");
 std::cout<<"platform_primitives: "<<checks<<" checks passed\n";
}
