// fastcars - the one split lwarx/stwcx. section of the game: a lock-free pool's free list.
//
// sub_83829CC0 (interrupts off, ldarx of a list head) and sub_83829CD8 (stdcx., interrupts back on)
// are called by the pop (sub_83570218) and the push (sub_835702C0) of a pool whose head is
// {first node, depth}. The pop reads the first node's link between the two calls, and the depth is
// not a sequence number. On the console the store fails when another thread popped and pushed in
// between (the reservation is lost); the recompiled stdcx. is a compare-and-swap against the value
// ldarx read, which accepts the same head value with a stale link (ABA) and hands out one node
// twice. With skip_msr (codegen_fast.toml) nothing brackets the pair at all.
//
// Every path from sub_83829CC0 reaches sub_83829CD8 (the pop's empty-list exit stores to a stack
// dummy), so the pair holds a lock of its own: pool operations exclude each other as the
// reservation made them. Nothing between the two calls takes another lock.

#include <rex/hook.h>
#include <rex/ppc.h>

#include <mutex>

namespace {
std::mutex g_pool_mutex;
thread_local int32_t t_pool_locked = 0;
}  // namespace

// (r3 list head, r4 where to keep the MSR) -> r3 the head.
REX_EXTERN(__imp__sub_83829CC0);
REX_HOOK_RAW(sub_83829CC0) {
  if (t_pool_locked == 0) {
    // The section is a handful of instructions: spin a little before blocking in the kernel.
    bool locked = false;
    for (int i = 0; i < 64 && !(locked = g_pool_mutex.try_lock()); i++) {
    }
    if (!locked) g_pool_mutex.lock();
  }
  t_pool_locked++;
  __imp__sub_83829CC0(ctx, base);
}

// (r3 list head, r4 new head, r5 the kept MSR) -> r3 1 stored / 0 try again.
REX_EXTERN(__imp__sub_83829CD8);
REX_HOOK_RAW(sub_83829CD8) {
  __imp__sub_83829CD8(ctx, base);
  if (t_pool_locked > 0 && --t_pool_locked == 0) g_pool_mutex.unlock();
}
