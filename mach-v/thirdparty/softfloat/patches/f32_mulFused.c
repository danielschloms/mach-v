
/*============================================================================

This C source file is part of the SoftFloat IEEE Floating-Point Arithmetic
Package, Release 3e, by John R. Hauser.

Copyright 2011, 2012, 2013, 2014 The Regents of the University of California.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

 1. Redistributions of source code must retain the above copyright notice,
    this list of conditions, and the following disclaimer.

 2. Redistributions in binary form must reproduce the above copyright notice,
    this list of conditions, and the following disclaimer in the documentation
    and/or other materials provided with the distribution.

 3. Neither the name of the University nor the names of its contributors may
    be used to endorse or promote products derived from this software without
    specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS "AS IS", AND ANY
EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE, ARE
DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE FOR ANY
DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

=============================================================================*/

// clang-format off
// This needs to be included first
#include "platform.h"
// clang-format on
#include "internals.h"
#include "softfloat_patches.h"
#include "softfloat_types.h"
#include <stdint.h>

#define F32_SIGN_BIT (1 << 31)

float32_t f32_mulSub(float32_t a, float32_t b, float32_t c) {
  union ui32_f32 uA;
  uint_fast32_t uiA;
  union ui32_f32 uB;
  uint_fast32_t uiB;
  union ui32_f32 uC;
  uint_fast32_t uiC;

  uA.f = a;
  uiA = uA.ui;
  uB.f = b;
  uiB = uB.ui;
  // Negate c. Not with softfloat_mulAdd_subC: if the product is zero or c is
  // infinite, that returns c itself
  c.v ^= F32_SIGN_BIT;
  uC.f = c;
  uiC = uC.ui;
  return softfloat_mulAddF32(uiA, uiB, uiC, 0);
}

float32_t f32_mulNSub(float32_t a, float32_t b, float32_t c) {
  union ui32_f32 uA;
  uint_fast32_t uiA;
  union ui32_f32 uB;
  uint_fast32_t uiB;
  union ui32_f32 uC;
  uint_fast32_t uiC;

  uA.f = a;
  uiA = uA.ui;
  uB.f = b;
  uiB = uB.ui;
  uC.f = c;
  uiC = uC.ui;
  return softfloat_mulAddF32(uiA, uiB, uiC, softfloat_mulAdd_subProd);
}

float32_t f32_mulNAdd(float32_t a, float32_t b, float32_t c) {
  union ui32_f32 uA;
  uint_fast32_t uiA;
  union ui32_f32 uB;
  uint_fast32_t uiB;
  union ui32_f32 uC;
  uint_fast32_t uiC;

  uA.f = a;
  uiA = uA.ui;
  uB.f = b;
  uiB = uB.ui;
  // Negate c
  c.v ^= F32_SIGN_BIT;
  uC.f = c;
  uiC = uC.ui;
  return softfloat_mulAddF32(uiA, uiB, uiC, softfloat_mulAdd_subProd);
}
