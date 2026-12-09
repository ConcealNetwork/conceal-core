// Copyright (c) 2011-2017 The Cryptonote developers
// Copyright (c) 2018 The Circle Foundation
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "Context.h"

#if defined(__aarch64__)
_Static_assert(offsetof(struct mcontext, mc_x0) == 0, "mc_x0 offset mismatch");
_Static_assert(offsetof(struct mcontext, mc_x19_x28) == 8, "mc_x19_x28 offset mismatch");
_Static_assert(offsetof(struct mcontext, mc_fp) == 88, "mc_fp offset mismatch");
_Static_assert(offsetof(struct mcontext, mc_lr) == 96, "mc_lr offset mismatch");
_Static_assert(offsetof(struct mcontext, mc_sp) == 104, "mc_sp offset mismatch");
_Static_assert(offsetof(struct mcontext, mc_pc) == 112, "mc_pc offset mismatch");
_Static_assert(offsetof(struct mcontext, mc_d8_d15) == 120, "mc_d8_d15 offset mismatch");
#endif

void
makecontext(uctx *ucp, void (*func)(void), intptr_t arg)
{
  memset(&ucp->uc_mcontext, 0, sizeof ucp->uc_mcontext);
#if defined(__aarch64__)
  uintptr_t top = ((uintptr_t)ucp->uc_stack.ss_sp + ucp->uc_stack.ss_size) & ~(uintptr_t)15;
  /* Reserve a zeroed 16-byte sentinel frame record at the stack top (AAPCS64). */
  top -= 16;
  ((long *)top)[0] = 0;
  ((long *)top)[1] = 0;
  ucp->uc_mcontext.mc_x0 = (long)arg;
  ucp->uc_mcontext.mc_sp = (long)top;
  ucp->uc_mcontext.mc_pc = (long)func;
#else
  long *sp;
  ucp->uc_mcontext.mc_rdi = (long)arg;
  sp = (long*)ucp->uc_stack.ss_sp+ucp->uc_stack.ss_size/sizeof(long);
  sp -= 1;
  sp = (void*)((uintptr_t)sp - (uintptr_t)sp%16);	/* 16-align for OS X */
  *--sp = 0;	/* return address */
  ucp->uc_mcontext.mc_rip = (long)func;
  ucp->uc_mcontext.mc_rsp = (long)sp;
#endif
}

int
swapcontext(uctx *oucp, const uctx *ucp)
{
  if(getcontext(oucp) == 0)
    setcontext(ucp);
  return 0;
}
